#include "ble/iphonemanager.h"

#include <QBluetoothAddress>
#include <QDateTime>
#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QDebug>
#include <QLowEnergyDescriptor>
#include <QMap>
#include <QRegularExpression>

namespace LinuxIPhone {

namespace {

constexpr int BLUEZ_CALL_TIMEOUT_MS = 3000;

using BluezInterfaces = QMap<QString, QVariantMap>;
using BluezObjects = QMap<QDBusObjectPath, BluezInterfaces>;

BluezObjects bluezObjects() {
    static const bool registered = [] {
        qDBusRegisterMetaType<BluezInterfaces>();
        qDBusRegisterMetaType<BluezObjects>();
        return true;
    }();
    Q_UNUSED(registered);
    QDBusInterface manager("org.bluez", "/", "org.freedesktop.DBus.ObjectManager",
                           QDBusConnection::systemBus());
    manager.setTimeout(BLUEZ_CALL_TIMEOUT_MS);
    QDBusReply<BluezObjects> reply = manager.call("GetManagedObjects");
    if (!reply.isValid()) {
        qWarning() << "[iPhone] Could not enumerate BlueZ devices:" << reply.error().message();
        return {};
    }
    return reply.value();
}

QString nowString() {
    return QDateTime::currentDateTime().toString("dd.MM.yyyy HH:mm:ss");
}

QVariantMap unpackVariantMap(const QVariant &value) {
    if (value.canConvert<QVariantMap>()) {
        return value.toMap();
    }

    if (value.metaType().id() == qMetaTypeId<QDBusArgument>()) {
        return qdbus_cast<QVariantMap>(value.value<QDBusArgument>());
    }

    return {};
}

QVariantMap deviceProperties(const QString &path) {
    QDBusInterface properties("org.bluez", path, "org.freedesktop.DBus.Properties",
                              QDBusConnection::systemBus());
    properties.setTimeout(BLUEZ_CALL_TIMEOUT_MS);
    const QDBusMessage reply = properties.call("GetAll", "org.bluez.Device1");
    return reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty()
        ? unpackVariantMap(reply.arguments().constFirst()) : QVariantMap{};
}

QString bleErrorText(QLowEnergyController::Error error) {
    switch (error) {
    case QLowEnergyController::NoError:
        return {};
    case QLowEnergyController::UnknownRemoteDeviceError:
        return "BLE: удалённое устройство недоступно";
    case QLowEnergyController::NetworkError:
        return "BLE: сбой транспортного канала";
    case QLowEnergyController::InvalidBluetoothAdapterError:
        return "BLE: Bluetooth-адаптер недоступен";
    case QLowEnergyController::ConnectionError:
        return "BLE: не удалось подключиться к GATT-сервисам iPhone";
    case QLowEnergyController::AdvertisingError:
        return "BLE: ошибка advertising";
    case QLowEnergyController::RemoteHostClosedError:
        return "BLE: iPhone закрыл GATT-сессию";
    case QLowEnergyController::AuthorizationError:
        return "BLE: недостаточно прав для доступа к сервисам iPhone";
    case QLowEnergyController::MissingPermissionsError:
        return "BLE: не хватает системных разрешений";
    case QLowEnergyController::RssiReadError:
        return "BLE: не удалось прочитать RSSI";
    case QLowEnergyController::UnknownError:
        return "BLE: расширенный канал iPhone сейчас недоступен";
    }

    return "BLE: неизвестная ошибка";
}

} // namespace

const QBluetoothUuid IPhoneManager::BATTERY_SERVICE_UUID(static_cast<uint16_t>(0x180F));
const QBluetoothUuid IPhoneManager::BATTERY_LEVEL_UUID(static_cast<uint16_t>(0x2A19));

IPhoneManager::IPhoneManager(QObject *parent)
    : QObject(parent)
    , m_ancsManager(new AncsManager(this))
{
    connect(m_ancsManager, &AncsManager::statusChanged,
            this, &IPhoneManager::stateChanged);

    m_pollTimer.setInterval(5000);
    connect(&m_pollTimer, &QTimer::timeout, this, &IPhoneManager::pollDeviceState);

    m_discoveryStopTimer.setInterval(6000);
    m_discoveryStopTimer.setSingleShot(true);
    connect(&m_discoveryStopTimer, &QTimer::timeout,
            this, &IPhoneManager::stopDiscoveryBurst);

    // GATT connection/service discovery timeout (15s)
    m_gattTimeoutTimer.setInterval(15000);
    m_gattTimeoutTimer.setSingleShot(true);
    connect(&m_gattTimeoutTimer, &QTimer::timeout, this, [this]() {
        qWarning() << "[iPhone] GATT service discovery timed out";
        if (m_bleController) {
            if (m_state.bleConnected) {
                m_bleController->disconnectFromDevice();
            } else {
                disconnect(m_bleController, nullptr, this, nullptr);
                m_bleController->disconnectFromDevice();
                m_bleController->deleteLater();
                m_bleController = nullptr;
                m_ancsManager->markBleUnavailable(QStringLiteral("BLE-подключение не ответило"));
                scheduleBleRetry();
            }
        }
    });

    // BLE reconnect timer (independent from classic BT media connection)
    // Uses exponential backoff: 15s, 30s, 60s, then stops
    m_bleReconnectTimer.setSingleShot(true);
    connect(&m_bleReconnectTimer, &QTimer::timeout, this, [this]() {
        if (m_bleRequested && m_state.paired && !m_devicePath.isEmpty() && !m_state.bleConnected
            && m_bleReconnectAttempts < MAX_BLE_RECONNECT_ATTEMPTS) {
            m_bleReconnectAttempts++;
            qInfo() << "[iPhone] Retrying BLE GATT (" << m_bleReconnectAttempts
                    << "/" << MAX_BLE_RECONNECT_ATTEMPTS << ")...";
            tryBleConnection();
        } else if (m_bleReconnectAttempts >= MAX_BLE_RECONNECT_ATTEMPTS) {
            qInfo() << "[iPhone] BLE GATT reconnect limit reached; waiting for explicit retry or classic reconnect";
        }
    });

    // Continuity staleness timer — clears latched booleans after 90s of no advertisements
    m_continuityStaleTimer.setInterval(90000);
    m_continuityStaleTimer.setSingleShot(true);
    connect(&m_continuityStaleTimer, &QTimer::timeout, this, [this]() {
        m_state.airDropActive = false;
        m_state.iphoneClipboardActive = false;
        m_state.findMyBeaconSeen = false;
        m_state.iphoneActivity.clear();
        m_state.iphoneWifiEnabled = false;
        m_state.iphoneAirpodsConnected = false;
        m_state.tetherBattery = -1;
        m_state.tetherSignal = -1;
        m_state.tetherNetwork.clear();
        refreshPresenceState();
        emit stateChanged();
    });

    // BLE passive scanner for Apple Continuity advertisements
    m_bleScanner = new QBluetoothDeviceDiscoveryAgent(this);
    m_bleScanner->setLowEnergyDiscoveryTimeout(6000);
    connect(m_bleScanner, &QBluetoothDeviceDiscoveryAgent::deviceDiscovered,
            this, &IPhoneManager::onBleAdvertisement);
    connect(m_bleScanner, &QBluetoothDeviceDiscoveryAgent::errorOccurred,
            this, [this](QBluetoothDeviceDiscoveryAgent::Error error) {
        qWarning() << "[Continuity] BLE scanner error:" << error;
    });
}

IPhoneManager::~IPhoneManager() {
    if (m_bleScanner) {
        m_bleScanner->stop();
    }
    disconnectDevice();
}

void IPhoneManager::onBleAdvertisement(const QBluetoothDeviceInfo &info) {
    // Apple uses rotating BLE addresses. We cannot infer that every Apple
    // advertisement nearby comes from the paired iPhone. Show only packets
    // whose address actually matches the selected device; otherwise leave
    // per-device Continuity fields unknown rather than misattribute them.
    if (m_state.bluetoothAddress.isEmpty()
        || info.address().toString().compare(m_state.bluetoothAddress, Qt::CaseInsensitive) != 0) {
        return;
    }
    if (!info.manufacturerData().contains(APPLE_COMPANY_ID)) return;
    m_bleCandidate = info;

    QByteArray data = info.manufacturerData().value(APPLE_COMPANY_ID);
    if (data.isEmpty()) return;

    uint8_t msgType = static_cast<uint8_t>(data[0]);
    bool changed = false;

    switch (msgType) {
    case Continuity::NearbyInfo: {
        Continuity::NearbyInfoData ni;
        if (Continuity::parseNearbyInfo(data, ni)) {
            QString activity = ni.activityString();
            if (m_state.iphoneActivity != activity) {
                m_state.iphoneActivity = activity;
                changed = true;
            }
            if (m_state.iphoneWifiEnabled != ni.wifiEnabled) {
                m_state.iphoneWifiEnabled = ni.wifiEnabled;
                changed = true;
            }
            if (m_state.iphoneAirpodsConnected != ni.airpodsConnected) {
                m_state.iphoneAirpodsConnected = ni.airpodsConnected;
                changed = true;
            }
            if (!m_state.nearby) {
                m_state.nearby = true;
                changed = true;
            }
            touchSeen();
            m_continuityStaleTimer.start();
        }
        break;
    }
    case Continuity::TetheringSource: {
        Continuity::TetheringSourceData ts;
        if (Continuity::parseTetheringSource(data, ts)) {
            if (ts.batteryLevel > 100) break;
            int batt = static_cast<int>(ts.batteryLevel);
            QString net = ts.networkString();
            int sig = static_cast<int>(ts.signalBars);
            if (m_state.tetherBattery != batt || m_state.tetherNetwork != net || m_state.tetherSignal != sig) {
                m_state.tetherBattery = batt;
                m_state.tetherNetwork = net;
                m_state.tetherSignal = sig;
                changed = true;
            }
            touchSeen();
            m_continuityStaleTimer.start();
        }
        break;
    }
    case Continuity::Handoff: {
        Continuity::HandoffData hd;
        if (Continuity::parseHandoff(data, hd)) {
            m_continuityStaleTimer.start();
            if (m_state.iphoneClipboardActive != hd.clipboardActive) {
                m_state.iphoneClipboardActive = hd.clipboardActive;
                changed = true;
            }
        }
        break;
    }
    case Continuity::AirDrop: {
        Continuity::AirDropData ad;
        if (Continuity::parseAirDrop(data, ad)) {
            m_continuityStaleTimer.start();
            if (!m_state.airDropActive) {
                m_state.airDropActive = true;
                changed = true;
                qInfo() << "[Continuity] AirDrop detected nearby";
            }
        }
        break;
    }
    case Continuity::FindMy: {
        Continuity::FindMyData fm;
        if (Continuity::parseFindMy(data, fm)) {
            m_continuityStaleTimer.start();
            if (!m_state.findMyBeaconSeen || m_state.findMyBattery != fm.batteryState) {
                m_state.findMyBeaconSeen = true;
                m_state.findMyBattery = fm.batteryState;
                changed = true;
            }
        }
        break;
    }
    default:
        break;
    }

    if (changed) {
        emit stateChanged();
    }
}

void IPhoneManager::startMonitoring() {
    qInfo() << "[iPhone] Starting BlueZ monitoring...";
    scanPairedDevices();
    startDiscoveryBurst();
    m_pollTimer.start();
}

void IPhoneManager::scanAllPairedDevices() {
    m_targetAddress.clear();
    m_lastDiscoveryAttempt.invalidate();
    if (!m_state.bleConnected) {
        m_bleReconnectAttempts = 0;
        m_bleReconnectTimer.stop();
        if (m_bleController && m_bleController->state() == QLowEnergyController::UnconnectedState) {
            m_ancsManager->setController(nullptr);
            m_bleController->deleteLater();
            m_bleController = nullptr;
        }
    }
    startMonitoring();
}

bool IPhoneManager::connectBle() {
    if (m_devicePath.isEmpty()) scanPairedDevices();
    if (m_devicePath.isEmpty() || !m_state.paired) {
        setError(QStringLiteral("Для BLE сначала сопрягите iPhone по Bluetooth"));
        return false;
    }
    m_bleRequested = true;
    m_bleReconnectTimer.stop();
    m_bleReconnectAttempts = 0;
    if (!m_state.bleConnected) tryBleConnection();
    return true;
}

bool IPhoneManager::connectToAddress(const QString &address) {
    static const QRegularExpression macPattern(
        QStringLiteral("^([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}$"));
    if (!macPattern.match(address).hasMatch()) {
        setError(QStringLiteral("Некорректный Bluetooth-адрес"));
        return false;
    }
    m_targetAddress = address.toUpper();
    scanPairedDevices();
    startDiscoveryBurst();
    m_pollTimer.start();
    return true;
}

void IPhoneManager::disconnectDevice() {
    m_bleRequested = false;
    m_pollTimer.stop();
    m_continuityStaleTimer.stop();
    stopDiscoveryBurst();
    setWatchedPlayerPath(QString());
    setWatchedDevicePath(QString());
    clearMediaState();
    stopBleSession(QStringLiteral("BLE-сессия для уведомлений остановлена"));

    m_devicePath.clear();
    m_playerPath.clear();
    m_bleCandidate = {};
    m_wasConnected = false;
    m_lastSeenTimer.invalidate();
    m_lastConnectAttempt.invalidate();
    m_lastDiscoveryAttempt.invalidate();
    m_bleReconnectAttempts = 0;
    m_state.reset();
    emit stateChanged();
}

void IPhoneManager::disconnectBluetooth() {
    const QString path = m_devicePath;
    disconnectDevice();
    if (!path.isEmpty())
        requestBluezMethod(path, QStringLiteral("org.bluez.Device1"),
                           QStringLiteral("Disconnect"));
}

bool IPhoneManager::reconnectNow() {
    const QString address = m_state.bluetoothAddress.isEmpty()
        ? m_targetAddress : m_state.bluetoothAddress;
    if (address.isEmpty()) {
        setError("Адрес iPhone неизвестен");
        return false;
    }

    disconnectDevice();
    if (!connectToAddress(address)) return false;
    // A full classic connection may activate A2DP and move audio away from
    // AirPods. Only do this for an explicit user request, never from polling.
    requestBluezConnect();
    return true;
}

bool IPhoneManager::playPauseMedia() {
    const bool wasPlaying = m_state.mediaStatus == QStringLiteral("playing");
    if (!sendPlayerCommand(wasPlaying ? QStringLiteral("Pause") : QStringLiteral("Play")))
        return false;
    // BlueZ can report an old Status from GetAll immediately after a command.
    // Keep the user's intended state until the next AVRCP change arrives.
    m_state.mediaStatus = wasPlaying ? QStringLiteral("paused") : QStringLiteral("playing");
    emit stateChanged();
    return true;
}

bool IPhoneManager::nextTrack() {
    return sendPlayerCommand("Next");
}

bool IPhoneManager::previousTrack() {
    return sendPlayerCommand("Previous");
}

bool IPhoneManager::connectAudioProfile() {
    return connectProfile(QString::fromLatin1(A2DP_SOURCE_UUID),
                          "Аудиопрофиль iPhone");
}

bool IPhoneManager::connectTetheringProfile() {
    return connectProfile(QString::fromLatin1(NAP_UUID),
                          "Bluetooth-тетеринг");
}

QString IPhoneManager::macToPath(const QString &mac) {
    QString addr = mac;
    addr.replace(":", "_");
    // The adapter path varies between systems (hci0, hci1, ...).
    for (const auto &path : availableDevicePaths()) {
        if (path.endsWith("/dev_" + addr, Qt::CaseInsensitive)) return path;
    }
    return {};
}

QString IPhoneManager::playerPath() const {
    if (m_devicePath.isEmpty()) return {};
    const auto objects = bluezObjects();
    for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
        const QString path = it.key().path();
        if (path.startsWith(m_devicePath + "/") && it.value().contains("org.bluez.MediaPlayer1"))
            return path;
    }
    return {};
}

QStringList IPhoneManager::availableDevicePaths() const {
    QStringList paths;
    const auto objects = bluezObjects();
    for (auto it = objects.cbegin(); it != objects.cend(); ++it)
        if (it.value().contains("org.bluez.Device1")) paths.append(it.key().path());
    return paths;
}

void IPhoneManager::scanPairedDevices() {
    const QStringList paths = availableDevicePaths();
    QString selectedPath;

    if (!m_targetAddress.isEmpty()) {
        const QString targetPath = macToPath(m_targetAddress);
        if (!targetPath.isEmpty() && isAppleDevice(targetPath)) {
            selectedPath = targetPath;
        } else {
            qDebug() << "[iPhone] Waiting for paired target:" << m_targetAddress;
        }
    }

    if (selectedPath.isEmpty() && m_targetAddress.isEmpty()) {
        for (const QString &path : paths) {
            if (isAppleDevice(path)) {
                selectedPath = path;
                break;
            }
        }
    }

    if (selectedPath.isEmpty()) {
        const bool wasConnected = m_wasConnected;
        const bool hadDevice = !m_devicePath.isEmpty() || !m_state.deviceName.isEmpty();
        if (hadDevice) {
            m_bleRequested = false;
            stopBleSession(QStringLiteral("Bluetooth-пара недоступна"));
        }
        setWatchedPlayerPath(QString());
        setWatchedDevicePath(QString());
        m_devicePath.clear();
        m_bleCandidate = {};
        clearMediaState();
        m_wasConnected = false;
        m_lastSeenTimer.invalidate();
        m_continuityStaleTimer.stop();
        m_state.reset();
        if (hadDevice) {
            if (wasConnected) emit deviceDisconnected();
            emit stateChanged();
        }
        return;
    }

    if (selectedPath != m_devicePath) {
        if (!m_devicePath.isEmpty()) {
            const bool wasConnected = m_wasConnected;
            m_bleRequested = false;
            stopBleSession(QStringLiteral("Выбрано другое устройство"));
            m_wasConnected = false;
            m_state.reset();
            m_bleCandidate = {};
            if (wasConnected) emit deviceDisconnected();
        }
        qInfo() << "[iPhone] Monitoring device path:" << selectedPath;
        m_devicePath = selectedPath;
        m_lastSeenTimer.invalidate();
        m_continuityStaleTimer.stop();
        setWatchedDevicePath(selectedPath);
    }

    readDeviceProperties(m_devicePath);
    if (m_state.connected) {
        readBattery(m_devicePath);
        readMediaPlayer(playerPath());
    } else {
        m_state.batteryAvailable = m_state.bleConnected && m_state.batteryAvailable;
        clearMediaState();
    }

    if (m_state.connected && !m_wasConnected) {
        m_wasConnected = true;
        m_targetAddress = m_state.bluetoothAddress;
        touchSeen();
        qInfo() << "[iPhone] Device connected:" << m_state.deviceName;
        emit deviceConnected();
        if (m_bleRequested) tryBleConnection();
    } else if (!m_state.connected) {
        if (m_wasConnected) {
            m_wasConnected = false;
            emit deviceDisconnected();
        }
        startDiscoveryBurst();
    }
    // ANCS is a separate BLE service; a classic A2DP/HFP connection is not
    // required for notifications on a paired iPhone.
    if (m_bleRequested && m_state.paired && !m_state.bleConnected && !m_bleController
        && (m_state.connected || !m_lastConnectAttempt.isValid()
            || m_lastConnectAttempt.elapsed() >= 5000)
        && !m_bleReconnectTimer.isActive() && m_bleReconnectAttempts == 0)
        tryBleConnection();
}

bool IPhoneManager::isAppleDevice(const QString &devicePath) {
    const auto props = deviceProperties(devicePath);
    if (!props.value("Paired").toBool()) return false;
    const QString icon = props.value("Icon").toString();
    if (!icon.isEmpty() && icon != "phone") return false;
    return props.value("Modalias").toString().contains("v004C", Qt::CaseInsensitive)
        || props.value("Name").toString().contains("iPhone", Qt::CaseInsensitive);
}

void IPhoneManager::touchSeen() {
    m_lastSeenTimer.start();
    m_state.lastSeenAt = nowString();
    m_state.nearby = true;
}

void IPhoneManager::refreshPresenceState() {
    const bool recentlySeen = m_lastSeenTimer.isValid() && m_lastSeenTimer.elapsed() < 120000;
    m_state.nearby = m_state.connected || m_state.bleConnected || recentlySeen;
    updateConnectionState();
}

void IPhoneManager::updateConnectionState() {
    if (m_state.connected && m_state.bleConnected) {
        m_state.connectionState = "Bluetooth + BLE";
    } else if (m_state.connected) {
        m_state.connectionState = "Подключен по Bluetooth";
    } else if (m_state.bleConnected) {
        m_state.connectionState = "Подключен по BLE";
    } else if (m_state.nearby) {
        m_state.connectionState = "Рядом";
    } else if (m_state.paired) {
        m_state.connectionState = "Не подключен";
    } else {
        m_state.connectionState = "Не найден";
    }
}

void IPhoneManager::setError(const QString &error) {
    if (error.isEmpty()) {
        return;
    }
    qWarning() << "[iPhone]" << error;
    emit errorOccurred(error);
}

void IPhoneManager::clearMediaState() {
    m_state.mediaAvailable = false;
    m_state.mediaPlayerName.clear();
    m_state.mediaStatus.clear();
    m_state.mediaTitle.clear();
    m_state.mediaArtist.clear();
    m_state.mediaAlbum.clear();
    m_state.mediaPosition = 0;
    m_state.mediaDuration = 0;
    m_playerPath.clear();
}

void IPhoneManager::readDeviceProperties(const QString &devicePath) {
    const auto props = deviceProperties(devicePath);
    if (props.isEmpty()) return;
    auto get = [&props](const QString &prop) -> QVariant { return props.value(prop); };

    const QString alias = get("Alias").toString();
    m_state.deviceName = alias.isEmpty() ? get("Name").toString() : alias;
    m_state.bluetoothAlias = alias;
    m_state.bluetoothAddress = get("Address").toString();
    m_state.connected = get("Connected").toBool();
    m_state.paired = get("Paired").toBool();
    m_state.trusted = get("Trusted").toBool();
    m_state.servicesResolved = get("ServicesResolved").toBool();

    const QVariant rssiVar = get("RSSI");
    m_state.rssi = rssiVar.isValid() ? rssiVar.toInt() : -100;

    m_state.manufacturerName = QStringLiteral("Apple");
    m_state.modelNumber = QStringLiteral("iPhone");
    // BlueZ Modalias contains a USB-style product ID, not a hardware
    // revision. Do not present it as if it identified an exact iPhone model.

    const QVariant uuidsVar = get("UUIDs");
    if (uuidsVar.isValid()) {
        m_state.availableProfiles = uuidsVar.toStringList();
    }

    if (m_state.connected) {
        touchSeen();
    }

    refreshPresenceState();
    emit stateChanged();
}

void IPhoneManager::applyBatteryValue(uint8_t level, bool exact) {
    if (level > 100) return;
    m_state.batteryLevel = level;
    m_state.batteryAvailable = true;
    m_state.batteryApproximate = !exact;
    m_state.batterySource = exact ? "BLE" : "BlueZ";
    m_state.batteryUpdatedAt = nowString();
    m_hasExactBatteryLevel = exact;
    touchSeen();
    emit stateChanged();
}

void IPhoneManager::readBattery(const QString &devicePath) {
    if (m_hasExactBatteryLevel || !m_state.connected) {
        return;
    }

    QDBusInterface props("org.bluez", devicePath,
                         "org.freedesktop.DBus.Properties",
                         QDBusConnection::systemBus());
    props.setTimeout(BLUEZ_CALL_TIMEOUT_MS);

    QDBusReply<QVariant> battReply = props.call("Get", "org.bluez.Battery1", "Percentage");
    if (battReply.isValid()) {
        const uint value = battReply.value().toUInt();
        if (value <= 100) applyBatteryValue(static_cast<uint8_t>(value), false);
        qDebug() << "[iPhone] Battery (BlueZ fallback):" << m_state.batteryLevel << "%";
    } else if (!m_state.batteryAvailable) {
        // Only clear if there's no cached value (from a previous BLE reading)
        emit stateChanged();
    }
}

void IPhoneManager::readMediaPlayer(const QString &path) {
    if (path.isEmpty()) {
        clearMediaState();
        emit stateChanged();
        return;
    }

    QDBusInterface props("org.bluez", path,
                         "org.freedesktop.DBus.Properties",
                         QDBusConnection::systemBus());
    props.setTimeout(BLUEZ_CALL_TIMEOUT_MS);
    QDBusMessage reply = props.call("GetAll", "org.bluez.MediaPlayer1");
    if (reply.type() == QDBusMessage::ErrorMessage || reply.arguments().isEmpty()) {
        if (m_state.mediaAvailable) {
            clearMediaState();
            emit stateChanged();
        }
        setWatchedPlayerPath(QString());
        return;
    }

    QVariantMap playerProps;
    const QVariant firstArg = reply.arguments().constFirst();
    if (firstArg.canConvert<QVariantMap>()) {
        playerProps = firstArg.toMap();
    } else if (firstArg.metaType().id() == qMetaTypeId<QDBusArgument>()) {
        playerProps = qdbus_cast<QVariantMap>(firstArg.value<QDBusArgument>());
    }

    if (playerProps.isEmpty()) {
        clearMediaState();
        setWatchedPlayerPath(QString());
        emit stateChanged();
        return;
    }

    m_playerPath = path;
    setWatchedPlayerPath(path);

    m_state.mediaAvailable = true;
    m_state.mediaPlayerName = playerProps.value("Name").toString();
    m_state.mediaStatus = playerProps.value("Status").toString();
    m_state.mediaPosition = playerProps.value("Position").toUInt();

    const QVariantMap track = unpackVariantMap(playerProps.value("Track"));
    m_state.mediaTitle = track.value("Title").toString();
    m_state.mediaArtist = track.value("Artist").toString();
    m_state.mediaAlbum = track.value("Album").toString();
    m_state.mediaDuration = track.value("Duration").toUInt();

    if (m_state.mediaAvailable) {
        touchSeen();
    }

    emit stateChanged();
}

void IPhoneManager::setWatchedDevicePath(const QString &devicePath) {
    auto bus = QDBusConnection::systemBus();

    if (!m_watchedDevicePath.isEmpty()) {
        bus.disconnect("org.bluez", m_watchedDevicePath,
                       "org.freedesktop.DBus.Properties", "PropertiesChanged",
                       this, SLOT(onBluezPropertiesChanged(QString,QVariantMap,QStringList)));
    }

    m_watchedDevicePath = devicePath;
    if (m_watchedDevicePath.isEmpty()) {
        return;
    }

    if (!bus.connect("org.bluez", m_watchedDevicePath,
                     "org.freedesktop.DBus.Properties",
                     "PropertiesChanged", this,
                     SLOT(onBluezPropertiesChanged(QString,QVariantMap,QStringList)))) {
        setError("Не удалось подписаться на свойства устройства BlueZ");
    }
}

void IPhoneManager::setWatchedPlayerPath(const QString &playerPath) {
    auto bus = QDBusConnection::systemBus();

    if (!m_watchedPlayerPath.isEmpty()) {
        bus.disconnect("org.bluez", m_watchedPlayerPath,
                       "org.freedesktop.DBus.Properties", "PropertiesChanged",
                       this, SLOT(onPlayerPropertiesChanged(QString,QVariantMap,QStringList)));
    }

    m_watchedPlayerPath = playerPath;
    if (m_watchedPlayerPath.isEmpty()) {
        return;
    }

    if (!bus.connect("org.bluez", m_watchedPlayerPath,
                     "org.freedesktop.DBus.Properties",
                     "PropertiesChanged", this,
                     SLOT(onPlayerPropertiesChanged(QString,QVariantMap,QStringList)))) {
        setError("Не удалось подписаться на свойства медиаплеера");
    }
}

void IPhoneManager::resetGattBattery() {
    m_hasExactBatteryLevel = false;
    if (m_batteryService) {
        m_batteryService->deleteLater();
        m_batteryService = nullptr;
    }
    // Note: we intentionally do NOT clear m_state.batteryLevel/batteryAvailable here.
    // The caller should handle transitioning to approximate or clearing as needed.
}

void IPhoneManager::stopBleSession(const QString &reason) {
    m_bleReconnectTimer.stop();
    m_gattTimeoutTimer.stop();
    m_ancsManager->setController(nullptr);
    m_ancsManager->markBleUnavailable(reason);
    if (m_bleController) {
        disconnect(m_bleController, nullptr, this, nullptr);
        m_bleController->disconnectFromDevice();
        m_bleController->deleteLater();
        m_bleController = nullptr;
    }
    resetGattBattery();
    m_state.bleConnected = false;
}

bool IPhoneManager::requestBluezMethod(const QString &objectPath,
                                       const QString &interface,
                                       const QString &method,
                                       const QVariantList &args) {
    if (objectPath.isEmpty()) {
        setError("Объект BlueZ не найден");
        return false;
    }

    auto *iface = new QDBusInterface("org.bluez", objectPath, interface,
                                     QDBusConnection::systemBus(), this);
    auto *watcher = new QDBusPendingCallWatcher(iface->asyncCallWithArgumentList(method, args), this);

    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, iface, watcher, method](QDBusPendingCallWatcher *call) {
        QDBusPendingReply<> reply = *call;
        if (reply.isError()) {
            setError(QString("BlueZ %1: %2").arg(method, reply.error().message()));
        }
        call->deleteLater();
        iface->deleteLater();
    });

    return true;
}

bool IPhoneManager::connectProfile(const QString &uuid, const QString &label) {
    if (m_devicePath.isEmpty()) {
        setError(label + ": устройство не найдено");
        return false;
    }
    return requestBluezMethod(m_devicePath, "org.bluez.Device1",
                              "ConnectProfile", {uuid});
}

bool IPhoneManager::sendPlayerCommand(const QString &method) {
    if (m_playerPath.isEmpty()) readMediaPlayer(playerPath());
    if (m_playerPath.isEmpty()) {
        setError("Источник звука iPhone не найден");
        return false;
    }
    return requestBluezMethod(m_playerPath, "org.bluez.MediaPlayer1", method);
}

void IPhoneManager::requestBluezConnect() {
    if (m_devicePath.isEmpty() || m_state.connected) {
        return;
    }

    if (m_lastConnectAttempt.isValid() && m_lastConnectAttempt.elapsed() < 15000) {
        return;
    }
    m_lastConnectAttempt.start();

    qInfo() << "[iPhone] Requesting BlueZ connection...";
    requestBluezMethod(m_devicePath, "org.bluez.Device1", "Connect");
}

void IPhoneManager::startDiscoveryBurst() {
    if (m_lastDiscoveryAttempt.isValid() && m_lastDiscoveryAttempt.elapsed() < 30000) {
        return;
    }
    m_lastDiscoveryAttempt.start();

    if (m_bleScanner && !m_bleScanner->isActive())
        m_bleScanner->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);

    const auto objects = bluezObjects();
    QString adapterPath;
    for (auto it = objects.cbegin(); it != objects.cend(); ++it)
        if (it.value().contains("org.bluez.Adapter1")) {
            adapterPath = it.key().path();
            if (m_devicePath.startsWith(adapterPath + "/")) break;
        }
    if (adapterPath.isEmpty()) return;
    QDBusInterface adapter("org.bluez", adapterPath,
                           "org.bluez.Adapter1",
                           QDBusConnection::systemBus());
    adapter.setTimeout(BLUEZ_CALL_TIMEOUT_MS);
    QDBusReply<void> reply = adapter.call("StartDiscovery");
    if (reply.isValid()) {
        m_discoveryAdapterPath = adapterPath;
        qInfo() << "[iPhone] Discovery burst started";
        m_discoveryStopTimer.start();
    }
}

void IPhoneManager::stopDiscoveryBurst() {
    m_discoveryStopTimer.stop();
    if (m_bleScanner && m_bleScanner->isActive()) m_bleScanner->stop();
    if (m_discoveryAdapterPath.isEmpty()) return;
    QDBusInterface adapter("org.bluez", m_discoveryAdapterPath,
                           "org.bluez.Adapter1",
                           QDBusConnection::systemBus());
    adapter.setTimeout(BLUEZ_CALL_TIMEOUT_MS);
    adapter.call("StopDiscovery");
    m_discoveryAdapterPath.clear();
}

void IPhoneManager::onBluezPropertiesChanged(const QString &interface,
                                              const QVariantMap &changed,
                                              const QStringList &invalidated) {
    if (m_devicePath.isEmpty()) {
        return;
    }

    if (interface == "org.bluez.Device1") {
        if (changed.contains("Connected")) {
            const bool conn = changed.value("Connected").toBool();
            m_state.connected = conn;

            if (conn && !m_wasConnected) {
                m_wasConnected = true;
                m_bleReconnectAttempts = 0; // Reset BLE reconnect counter on fresh connect
                readDeviceProperties(m_devicePath);
                m_targetAddress = m_state.bluetoothAddress;
                readBattery(m_devicePath);
                readMediaPlayer(playerPath());
                qInfo() << "[iPhone] Connected:" << m_state.deviceName;
                emit deviceConnected();
                if (m_bleRequested) tryBleConnection();
            } else if (!conn && m_wasConnected) {
                m_wasConnected = false;
                if (!m_state.bleConnected) m_state.batteryAvailable = false;
                clearMediaState();
                refreshPresenceState();
                qInfo() << "[iPhone] Disconnected";
                emit deviceDisconnected();
                startDiscoveryBurst();
            }
            updateConnectionState();
            emit stateChanged();
        }

        if (changed.contains("RSSI")) {
            m_state.rssi = changed.value("RSSI").toInt();
            touchSeen();
            refreshPresenceState();
            emit stateChanged();
        } else if (invalidated.contains(QStringLiteral("RSSI"))) {
            m_state.rssi = -100;
            refreshPresenceState();
            emit stateChanged();
        }

        if (changed.contains("ServicesResolved")) {
            m_state.servicesResolved = changed.value("ServicesResolved").toBool();
            updateConnectionState();
            emit stateChanged();
        }
    }

    if (interface == "org.bluez.Battery1" && !m_hasExactBatteryLevel
        && changed.contains("Percentage")) {
        const uint value = changed.value("Percentage").toUInt();
        if (value <= 100) applyBatteryValue(static_cast<uint8_t>(value), false);
        qDebug() << "[iPhone] Battery updated (BlueZ fallback):" << m_state.batteryLevel << "%";
    } else if (interface == "org.bluez.Battery1" && !m_hasExactBatteryLevel
               && invalidated.contains(QStringLiteral("Percentage"))) {
        m_state.batteryAvailable = false;
        emit stateChanged();
    }
}

void IPhoneManager::onPlayerPropertiesChanged(const QString &interface,
                                              const QVariantMap &changed,
                                              const QStringList &) {
    if (interface != "org.bluez.MediaPlayer1") {
        return;
    }

    m_state.mediaAvailable = true;

    if (changed.contains("Name")) {
        m_state.mediaPlayerName = changed.value("Name").toString();
    }
    if (changed.contains("Status")) {
        m_state.mediaStatus = changed.value("Status").toString();
    }
    if (changed.contains("Position")) {
        m_state.mediaPosition = changed.value("Position").toUInt();
    }
    if (changed.contains("Track")) {
        const QVariantMap track = unpackVariantMap(changed.value("Track"));
        m_state.mediaTitle = track.value("Title").toString();
        m_state.mediaArtist = track.value("Artist").toString();
        m_state.mediaAlbum = track.value("Album").toString();
        m_state.mediaDuration = track.value("Duration").toUInt();
    }

    touchSeen();
    emit stateChanged();
}

void IPhoneManager::pollDeviceState() {
    if (m_devicePath.isEmpty()) {
        scanPairedDevices();
        return;
    }

    if (!isAppleDevice(m_devicePath)) {
        m_devicePath.clear();
        setWatchedPlayerPath(QString());
        setWatchedDevicePath(QString());
        scanPairedDevices();
        return;
    }

    readDeviceProperties(m_devicePath);
    if (m_state.connected) {
        readBattery(m_devicePath);
        readMediaPlayer(playerPath());
    } else {
        if (m_wasConnected) {
            m_wasConnected = false;
            emit deviceDisconnected();
        }
        m_state.batteryAvailable = m_state.bleConnected && m_state.batteryAvailable;
        clearMediaState();
    }
    // Start ANCS even without classic audio/media connection. While a retry
    // is scheduled, don't replace an in-flight or connected controller.
    if (m_bleRequested && m_autoReconnect && m_state.paired && !m_state.bleConnected
        && !m_bleReconnectTimer.isActive()
        && m_bleReconnectAttempts == 0
        && (m_state.connected || !m_lastConnectAttempt.isValid()
            || m_lastConnectAttempt.elapsed() >= 5000)
        && (!m_bleController || m_bleController->state() == QLowEnergyController::UnconnectedState)) {
        tryBleConnection();
    }

    if (!m_state.connected) {
        startDiscoveryBurst();
    } else {
        refreshPresenceState();
        emit stateChanged();
    }
}

void IPhoneManager::tryBleConnection() {
    if (m_state.bluetoothAddress.isEmpty()) {
        return;
    }
    if (m_bleController && m_bleController->state() != QLowEnergyController::UnconnectedState)
        return;

    qInfo() << "[iPhone] Attempting BLE GATT connection for ANCS...";

    QBluetoothAddress addr(m_state.bluetoothAddress);
    QBluetoothDeviceInfo deviceInfo = m_bleCandidate.isValid()
        ? m_bleCandidate : QBluetoothDeviceInfo(addr, m_state.deviceName, 0);
    deviceInfo.setCoreConfigurations(QBluetoothDeviceInfo::LowEnergyCoreConfiguration);

    if (m_bleController) {
        m_ancsManager->setController(nullptr);
        // Sever all signals from old controller to prevent stale callbacks
        disconnect(m_bleController, nullptr, this, nullptr);
        m_bleController->disconnectFromDevice();
        m_bleController->deleteLater();
        m_bleController = nullptr;
    }
    m_gattTimeoutTimer.stop();
    m_bleReconnectTimer.stop();
    resetGattBattery();

    m_bleController = QLowEnergyController::createCentral(deviceInfo, this);

    connect(m_bleController, &QLowEnergyController::connected, this, [this]() {
        qInfo() << "[iPhone] BLE GATT connected, discovering services...";
        m_bleReconnectAttempts = 0;
        m_state.bleConnected = true;
        touchSeen();
        updateConnectionState();
        m_ancsManager->setController(m_bleController);
        m_gattTimeoutTimer.start(); // Start timeout for service discovery
        m_ancsManager->discoverAncs();
        emit stateChanged();
    });

    connect(m_bleController, &QLowEnergyController::disconnected, this, [this]() {
        qInfo() << "[iPhone] BLE GATT disconnected";
        m_gattTimeoutTimer.stop();
        m_state.bleConnected = false;
        m_ancsManager->setController(nullptr);
        m_ancsManager->markBleUnavailable(QStringLiteral("BLE-сессия с iPhone разорвана"));

        // Keep the last known battery value as approximate instead of clearing it
        if (m_hasExactBatteryLevel && m_state.batteryAvailable) {
            m_state.batteryApproximate = true;
            m_state.batterySource = QStringLiteral("BLE (cached)");
        }
        resetGattBattery();

        // Try BlueZ fallback
        if (!m_devicePath.isEmpty()) {
            readBattery(m_devicePath);
        }

        updateConnectionState();
        emit stateChanged();

        // Schedule BLE reconnect with exponential backoff
        scheduleBleRetry();
    });

    connect(m_bleController, &QLowEnergyController::errorOccurred, this,
            [this](QLowEnergyController::Error error) {
        const QString message = bleErrorText(error);
        m_ancsManager->markBleUnavailable(message.isEmpty()
            ? QStringLiteral("BLE-сессия для уведомлений недоступна")
            : message);
        if (!message.isEmpty()) {
            setError(message);
        }
        if (m_bleController && m_bleController->state() == QLowEnergyController::UnconnectedState)
            scheduleBleRetry();
    });

    connect(m_bleController, &QLowEnergyController::discoveryFinished, this, [this]() {
        m_gattTimeoutTimer.stop();
    });

    connect(m_bleController, &QLowEnergyController::serviceDiscovered, this,
            [](const QBluetoothUuid &uuid) {
        qInfo() << "[iPhone] BLE service found:" << uuid.toString();
    });
    connect(m_bleController, &QLowEnergyController::serviceDiscovered,
            this, &IPhoneManager::onServiceDiscovered);

    m_gattTimeoutTimer.start();
    m_bleController->connectToDevice();
}

void IPhoneManager::scheduleBleRetry() {
    if (!m_bleRequested || !m_autoReconnect || !m_state.paired || m_devicePath.isEmpty()
        || m_bleReconnectTimer.isActive()
        || m_bleReconnectAttempts >= MAX_BLE_RECONNECT_ATTEMPTS) return;
    const int delay = 15000 * (1 << m_bleReconnectAttempts); // 15s, 30s, 60s
    m_bleReconnectTimer.start(delay);
    qInfo() << "[iPhone] BLE reconnect scheduled in" << delay / 1000 << "s";
}

void IPhoneManager::onServiceDiscovered(const QBluetoothUuid &uuid) {
    if (uuid != BATTERY_SERVICE_UUID || !m_bleController) {
        return;
    }

    if (m_batteryService) {
        return;
    }

    m_batteryService = m_bleController->createServiceObject(BATTERY_SERVICE_UUID, this);
    if (!m_batteryService) {
        setError("Не удалось создать объект BLE Battery Service");
        return;
    }

    connect(m_batteryService, &QLowEnergyService::stateChanged,
            this, &IPhoneManager::onBatteryServiceStateChanged);
    connect(m_batteryService, &QLowEnergyService::characteristicChanged,
            this, &IPhoneManager::onBatteryCharacteristicChanged);
    connect(m_batteryService, &QLowEnergyService::characteristicRead,
            this, &IPhoneManager::onBatteryCharacteristicChanged);

    qInfo() << "[iPhone] Discovering BLE Battery Service details...";
    m_batteryService->discoverDetails();
}

void IPhoneManager::onBatteryServiceStateChanged(QLowEnergyService::ServiceState state) {
    if (state != QLowEnergyService::RemoteServiceDiscovered || !m_batteryService) {
        return;
    }

    const auto batteryChar = m_batteryService->characteristic(BATTERY_LEVEL_UUID);
    if (!batteryChar.isValid()) {
        setError("BLE Battery Level characteristic not found");
        return;
    }

    const auto cccd = batteryChar.descriptor(
        QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration);
    if (cccd.isValid()) {
        m_batteryService->writeDescriptor(cccd, QLowEnergyCharacteristic::CCCDEnableNotification);
    }

    qInfo() << "[iPhone] Reading BLE Battery Level characteristic...";
    m_batteryService->readCharacteristic(batteryChar);
}

void IPhoneManager::onBatteryCharacteristicChanged(const QLowEnergyCharacteristic &ch,
                                                   const QByteArray &value) {
    if (ch.uuid() != BATTERY_LEVEL_UUID || value.isEmpty()) {
        return;
    }

    const auto level = static_cast<uint8_t>(value[0]);
    applyBatteryValue(level, true);
    qInfo() << "[iPhone] Battery (BLE exact):" << level << "%";
}

} // namespace LinuxIPhone
