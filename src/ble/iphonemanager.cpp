#include "ble/iphonemanager.h"

#include <QBluetoothAddress>
#include <QDateTime>
#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QDebug>
#include <QLowEnergyDescriptor>
#include <QRegularExpression>

namespace LinuxIPhone {

namespace {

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

QString mediaStatusText(const QString &status) {
    if (status == "playing") return "Воспроизведение";
    if (status == "paused") return "Пауза";
    if (status == "stopped") return "Остановлено";
    if (status == "forward-seek") return "Перемотка вперёд";
    if (status == "reverse-seek") return "Перемотка назад";
    return status;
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

    // GATT service discovery timeout (15s)
    m_gattTimeoutTimer.setInterval(15000);
    m_gattTimeoutTimer.setSingleShot(true);
    connect(&m_gattTimeoutTimer, &QTimer::timeout, this, [this]() {
        qWarning() << "[iPhone] GATT service discovery timed out";
        if (m_bleController) {
            m_bleController->disconnectFromDevice();
        }
    });

    // BLE reconnect timer (retry GATT after disconnect if classic BT still up)
    // Uses exponential backoff: 15s, 30s, 60s, then stops
    m_bleReconnectTimer.setSingleShot(true);
    connect(&m_bleReconnectTimer, &QTimer::timeout, this, [this]() {
        if (m_state.connected && !m_state.bleConnected
            && m_bleReconnectAttempts < MAX_BLE_RECONNECT_ATTEMPTS) {
            m_bleReconnectAttempts++;
            qInfo() << "[iPhone] Retrying BLE GATT (" << m_bleReconnectAttempts
                    << "/" << MAX_BLE_RECONNECT_ATTEMPTS << ")...";
            tryBleConnection();
        } else if (m_bleReconnectAttempts >= MAX_BLE_RECONNECT_ATTEMPTS) {
            qInfo() << "[iPhone] BLE GATT reconnect limit reached, giving up until next classic BT reconnect";
        }
    });

    // Continuity staleness timer — clears latched booleans after 90s of no advertisements
    m_continuityStaleTimer.setInterval(90000);
    m_continuityStaleTimer.setSingleShot(true);
    connect(&m_continuityStaleTimer, &QTimer::timeout, this, [this]() {
        bool changed = false;
        if (m_state.airDropActive) { m_state.airDropActive = false; changed = true; }
        if (m_state.iphoneClipboardActive) { m_state.iphoneClipboardActive = false; changed = true; }
        if (m_state.findMyBeaconSeen) { m_state.findMyBeaconSeen = false; changed = true; }
        if (m_state.iphoneActivity.length() > 0) { m_state.iphoneActivity.clear(); changed = true; }
        if (changed) emit stateChanged();
    });

    // BLE passive scanner for Apple Continuity advertisements
    m_bleScanner = new QBluetoothDeviceDiscoveryAgent(this);
    m_bleScanner->setLowEnergyDiscoveryTimeout(0); // continuous
    connect(m_bleScanner, &QBluetoothDeviceDiscoveryAgent::deviceDiscovered,
            this, &IPhoneManager::onBleAdvertisement);
    connect(m_bleScanner, &QBluetoothDeviceDiscoveryAgent::finished,
            this, [this]() {
        if (m_bleScanner)
            m_bleScanner->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);
    });
    connect(m_bleScanner, &QBluetoothDeviceDiscoveryAgent::errorOccurred,
            this, [this](QBluetoothDeviceDiscoveryAgent::Error error) {
        qWarning() << "[Continuity] BLE scanner error:" << error;
    });
    m_bleScanner->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);
}

IPhoneManager::~IPhoneManager() {
    if (m_bleScanner) {
        m_bleScanner->stop();
    }
    disconnectDevice();
}

void IPhoneManager::onBleAdvertisement(const QBluetoothDeviceInfo &info) {
    if (!info.manufacturerData().contains(APPLE_COMPANY_ID)) return;

    QByteArray data = info.manufacturerData().value(APPLE_COMPANY_ID);
    if (data.isEmpty()) return;

    // Reset Continuity staleness timer on any Apple BLE advertisement
    m_continuityStaleTimer.start();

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
        }
        break;
    }
    case Continuity::TetheringSource: {
        Continuity::TetheringSourceData ts;
        if (Continuity::parseTetheringSource(data, ts)) {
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
        }
        break;
    }
    case Continuity::Handoff: {
        Continuity::HandoffData hd;
        if (Continuity::parseHandoff(data, hd)) {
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

void IPhoneManager::connectToAddress(const QString &address) {
    m_targetAddress = address.toUpper();
    scanPairedDevices();
    startDiscoveryBurst();
    m_pollTimer.start();
}

void IPhoneManager::disconnectDevice() {
    m_pollTimer.stop();
    stopDiscoveryBurst();
    setWatchedPlayerPath(QString());
    setWatchedDevicePath(QString());
    resetGattBattery();
    clearMediaState();

    if (m_bleController) {
        m_bleController->disconnectFromDevice();
        m_bleController->deleteLater();
        m_bleController = nullptr;
    }

    m_ancsManager->markBleUnavailable(QStringLiteral("BLE-сессия для уведомлений остановлена"));

    m_devicePath.clear();
    m_playerPath.clear();
    m_state.reset();
    emit stateChanged();
}

bool IPhoneManager::reconnectNow() {
    const QString address = m_state.bluetoothAddress;
    if (address.isEmpty()) {
        setError("Адрес iPhone неизвестен");
        return false;
    }

    disconnectDevice();
    connectToAddress(address);
    return true;
}

bool IPhoneManager::playPauseMedia() {
    if (m_state.mediaStatus == "playing") {
        return sendPlayerCommand("Pause");
    }
    return sendPlayerCommand("Play");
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
    return "/org/bluez/hci0/dev_" + addr;
}

QString IPhoneManager::playerPath() const {
    if (m_devicePath.isEmpty()) {
        return {};
    }
    return m_devicePath + "/avrcp/player0";
}

QStringList IPhoneManager::availableDevicePaths() const {
    QStringList paths;

    QDBusInterface adapter("org.bluez", "/org/bluez/hci0",
                           "org.freedesktop.DBus.Introspectable",
                           QDBusConnection::systemBus());
    QDBusReply<QString> introReply = adapter.call("Introspect");
    if (!introReply.isValid()) {
        qWarning() << "[iPhone] Failed to introspect adapter:" << introReply.error().message();
        return paths;
    }

    const QString xml = introReply.value();
    QRegularExpression re("name=\"(dev_[^\"]+)\"");
    auto it = re.globalMatch(xml);
    while (it.hasNext()) {
        const auto match = it.next();
        paths << "/org/bluez/hci0/" + match.captured(1);
    }

    return paths;
}

void IPhoneManager::scanPairedDevices() {
    const QStringList paths = availableDevicePaths();
    if (paths.isEmpty()) {
        return;
    }

    QString selectedPath;

    if (!m_targetAddress.isEmpty()) {
        const QString targetPath = macToPath(m_targetAddress);
        if (paths.contains(targetPath) && isAppleDevice(targetPath)) {
            selectedPath = targetPath;
        } else {
            qWarning() << "[iPhone] Saved target is not a paired iPhone, falling back to discovery:"
                       << m_targetAddress;
        }
    }

    if (selectedPath.isEmpty()) {
        for (const QString &path : paths) {
            if (isAppleDevice(path)) {
                selectedPath = path;
                break;
            }
        }
    }

    if (selectedPath.isEmpty()) {
        setWatchedPlayerPath(QString());
        setWatchedDevicePath(QString());
        m_devicePath.clear();
        clearMediaState();
        refreshPresenceState();
        if (!m_state.deviceName.isEmpty() || !m_state.bluetoothAddress.isEmpty() || m_wasConnected) {
            m_wasConnected = false;
            m_state.reset();
            emit deviceDisconnected();
            emit stateChanged();
        }
        return;
    }

    if (selectedPath != m_devicePath) {
        qInfo() << "[iPhone] Monitoring device path:" << selectedPath;
        m_devicePath = selectedPath;
        setWatchedDevicePath(selectedPath);
    }

    readDeviceProperties(m_devicePath);
    readBattery(m_devicePath);
    readMediaPlayer(playerPath());

    if (m_state.connected && !m_wasConnected) {
        m_wasConnected = true;
        touchSeen();
        qInfo() << "[iPhone] Device connected:" << m_state.deviceName;
        emit deviceConnected();
        tryBleConnection();
    } else if (!m_state.connected) {
        requestBluezConnect();
        startDiscoveryBurst();
    }
}

bool IPhoneManager::isAppleDevice(const QString &devicePath) {
    QDBusInterface device("org.bluez", devicePath,
                          "org.freedesktop.DBus.Properties",
                          QDBusConnection::systemBus());

    QDBusReply<QVariant> pairedReply = device.call("Get", "org.bluez.Device1", "Paired");
    if (!pairedReply.isValid() || !pairedReply.value().toBool()) {
        return false;
    }

    QDBusReply<QVariant> iconReply = device.call("Get", "org.bluez.Device1", "Icon");
    if (!iconReply.isValid() || iconReply.value().toString() != "phone") {
        return false;
    }

    QDBusReply<QVariant> modaliasReply = device.call("Get", "org.bluez.Device1", "Modalias");
    if (modaliasReply.isValid()) {
        const QString modalias = modaliasReply.value().toString();
        if (modalias.contains("v004C", Qt::CaseInsensitive)) {
            return true;
        }
    }

    QDBusReply<QVariant> nameReply = device.call("Get", "org.bluez.Device1", "Name");
    return nameReply.isValid()
        && nameReply.value().toString().contains("iPhone", Qt::CaseInsensitive);
}

void IPhoneManager::touchSeen() {
    m_lastSeenMs = QDateTime::currentMSecsSinceEpoch();
    m_state.lastSeenAt = nowString();
    m_state.nearby = true;
}

void IPhoneManager::refreshPresenceState() {
    const auto nowMs = QDateTime::currentMSecsSinceEpoch();
    const bool recentlySeen = m_lastSeenMs > 0 && (nowMs - m_lastSeenMs) < 120000;
    m_state.nearby = m_state.connected || m_state.bleConnected || recentlySeen || m_state.rssi > -95;
    updateConnectionState();
}

void IPhoneManager::updateConnectionState() {
    if (m_state.connected && m_state.bleConnected) {
        m_state.connectionState = "Bluetooth + BLE";
    } else if (m_state.connected) {
        m_state.connectionState = "Подключен по Bluetooth";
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
    QDBusInterface props("org.bluez", devicePath,
                         "org.freedesktop.DBus.Properties",
                         QDBusConnection::systemBus());

    auto get = [&](const QString &prop) -> QVariant {
        QDBusReply<QVariant> reply = props.call("Get", "org.bluez.Device1", prop);
        return reply.isValid() ? reply.value() : QVariant();
    };

    const QString alias = get("Alias").toString();
    m_state.deviceName = alias.isEmpty() ? get("Name").toString() : alias;
    m_state.bluetoothAlias = alias;
    m_state.bluetoothAddress = get("Address").toString();
    m_state.connected = get("Connected").toBool();
    m_state.paired = get("Paired").toBool();
    m_state.trusted = get("Trusted").toBool();
    m_state.servicesResolved = get("ServicesResolved").toBool();

    const QVariant rssiVar = get("RSSI");
    if (rssiVar.isValid()) {
        m_state.rssi = rssiVar.toInt();
        touchSeen();
    }

    const QString modalias = get("Modalias").toString();
    if (!modalias.isEmpty()) {
        m_state.manufacturerName = "Apple";
        m_state.modelNumber = "iPhone";

        QRegularExpression re("p([0-9A-Fa-f]+)d");
        const auto match = re.match(modalias);
        if (match.hasMatch()) {
            m_state.hardwareRevision = "0x" + match.captured(1);
        }
    }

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
    if (m_hasExactBatteryLevel) {
        return;
    }

    QDBusInterface props("org.bluez", devicePath,
                         "org.freedesktop.DBus.Properties",
                         QDBusConnection::systemBus());

    QDBusReply<QVariant> battReply = props.call("Get", "org.bluez.Battery1", "Percentage");
    if (battReply.isValid()) {
        applyBatteryValue(static_cast<uint8_t>(battReply.value().toUInt()), false);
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
    readMediaPlayer(playerPath());
    if (m_playerPath.isEmpty()) {
        setError("Источник звука iPhone не найден");
        return false;
    }
    return requestBluezMethod(m_playerPath, "org.bluez.MediaPlayer1", method);
}

void IPhoneManager::requestBluezConnect() {
    if (!m_autoReconnect || m_devicePath.isEmpty() || m_state.connected) {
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

    QDBusInterface adapter("org.bluez", "/org/bluez/hci0",
                           "org.bluez.Adapter1",
                           QDBusConnection::systemBus());
    QDBusReply<void> reply = adapter.call("StartDiscovery");
    if (reply.isValid()) {
        qInfo() << "[iPhone] Discovery burst started";
        m_discoveryStopTimer.start();
    }
}

void IPhoneManager::stopDiscoveryBurst() {
    QDBusInterface adapter("org.bluez", "/org/bluez/hci0",
                           "org.bluez.Adapter1",
                           QDBusConnection::systemBus());
    adapter.call("StopDiscovery");
}

void IPhoneManager::onBluezPropertiesChanged(const QString &interface,
                                             const QVariantMap &changed,
                                             const QStringList &) {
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
                readBattery(m_devicePath);
                readMediaPlayer(playerPath());
                qInfo() << "[iPhone] Connected:" << m_state.deviceName;
                emit deviceConnected();
                tryBleConnection();
            } else if (!conn && m_wasConnected) {
                m_wasConnected = false;
                m_state.batteryAvailable = false;
                m_state.bleConnected = false;
                resetGattBattery();
                clearMediaState();
                refreshPresenceState();
                qInfo() << "[iPhone] Disconnected";
                emit deviceDisconnected();
                requestBluezConnect();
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
        }

        if (changed.contains("ServicesResolved")) {
            m_state.servicesResolved = changed.value("ServicesResolved").toBool();
            updateConnectionState();
            emit stateChanged();
        }
    }

    if (interface == "org.bluez.Battery1" && !m_hasExactBatteryLevel
        && changed.contains("Percentage")) {
        applyBatteryValue(static_cast<uint8_t>(changed.value("Percentage").toUInt()), false);
        qDebug() << "[iPhone] Battery updated (BlueZ fallback):" << m_state.batteryLevel << "%";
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
    readBattery(m_devicePath);
    readMediaPlayer(playerPath());
    requestBluezConnect();

    // If connected but no battery data, try BLE GATT reconnect (once)
    if (m_state.connected && !m_state.batteryAvailable && !m_state.bleConnected
        && m_bleReconnectAttempts == 0) {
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

    qInfo() << "[iPhone] Attempting BLE GATT connection for ANCS...";

    QBluetoothAddress addr(m_state.bluetoothAddress);
    QBluetoothDeviceInfo deviceInfo(addr, m_state.deviceName, 0);
    deviceInfo.setCoreConfigurations(QBluetoothDeviceInfo::LowEnergyCoreConfiguration);

    if (m_bleController) {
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
        if (m_state.connected && m_bleReconnectAttempts < MAX_BLE_RECONNECT_ATTEMPTS) {
            int delay = 15000 * (1 << m_bleReconnectAttempts); // 15s, 30s, 60s
            m_bleReconnectTimer.setInterval(delay);
            m_bleReconnectTimer.start();
            qInfo() << "[iPhone] BLE reconnect scheduled in" << delay / 1000 << "s";
        }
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

    m_bleController->connectToDevice();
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
