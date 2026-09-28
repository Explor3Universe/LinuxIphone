#include "service/linuxiphoneservice.h"
#include "dbus/linuxiphonedbusadaptor.h"
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QProcess>
#include <QStandardPaths>
#include <QDebug>
#include <algorithm>

namespace LinuxIPhone {

LinuxIPhoneService::LinuxIPhoneService(QObject *parent)
    : QObject(parent)
    , m_iphoneManager(new IPhoneManager(this))
    , m_usbManager(new UsbDeviceManager(this))
    , m_settings("LinuxIPhone", "LinuxIPhone")
{
    loadSettings();
    m_iphoneManager->setAutoReconnect(m_autoReconnect);

    connect(m_iphoneManager, &IPhoneManager::deviceConnected,
            this, &LinuxIPhoneService::onDeviceConnected);
    connect(m_iphoneManager, &IPhoneManager::deviceDisconnected,
            this, &LinuxIPhoneService::onDeviceDisconnected);
    connect(m_iphoneManager, &IPhoneManager::stateChanged,
            this, &LinuxIPhoneService::onStateChanged);
    connect(m_iphoneManager, &IPhoneManager::errorOccurred,
            this, &LinuxIPhoneService::onManagerError);
    connect(m_usbManager, &UsbDeviceManager::stateChanged,
            this, &LinuxIPhoneService::propertiesChanged);

    connect(m_iphoneManager->ancsManager(), &AncsManager::notificationReceived,
            this, &LinuxIPhoneService::onNotification);
    connect(m_iphoneManager->ancsManager(), &AncsManager::notificationRemoved,
            this, &LinuxIPhoneService::onNotificationRemoved);
    connect(m_iphoneManager->ancsManager(), &AncsManager::statusChanged,
            this, &LinuxIPhoneService::onAncsStatusChanged);
    connect(m_iphoneManager->ancsManager(), &AncsManager::sessionEnded,
            this, &LinuxIPhoneService::onAncsSessionEnded);
    QDBusConnection::sessionBus().connect(
        QStringLiteral("org.freedesktop.Notifications"),
        QStringLiteral("/org/freedesktop/Notifications"),
        QStringLiteral("org.freedesktop.Notifications"),
        QStringLiteral("ActionInvoked"), this,
        SLOT(onDesktopActionInvoked(uint,QString)));
    connect(m_iphoneManager->ancsManager(), &AncsManager::ancsReady,
            this, [this]() {
        qInfo() << "[ANCS] Ready";
    });
    connect(m_iphoneManager->ancsManager(), &AncsManager::ancsError,
            this, [this](const QString &error) {
        qWarning() << "[ANCS]" << error;
    });

    onAncsStatusChanged();
}

LinuxIPhoneService::~LinuxIPhoneService() {
    saveSettings();
}

bool LinuxIPhoneService::initialize() {
    // Register D-Bus
    new LinuxIPhoneDBusAdaptor(this);

    auto bus = QDBusConnection::sessionBus();
    if (!bus.registerService("me.linuxiphone")) {
        qCritical() << "[Service] Failed to register D-Bus service";
        return false;
    }
    if (!bus.registerObject("/me/linuxiphone", this)) {
        qCritical() << "[Service] Failed to register D-Bus object";
        return false;
    }

    qInfo() << "[Service] D-Bus registered: me.linuxiphone";
    m_usbManager->start();

    // Start monitoring BlueZ for paired iPhones
    QString savedAddr = m_settings.value("Device/address").toString();
    if (!savedAddr.isEmpty()) {
        qInfo() << "[Service] Saved device:" << savedAddr;
        if (!m_iphoneManager->connectToAddress(savedAddr))
            m_iphoneManager->startMonitoring();
    } else {
        m_iphoneManager->startMonitoring();
    }
    return true;
}

const DeviceState &LinuxIPhoneService::deviceState() const {
    return m_iphoneManager->deviceState();
}

QString LinuxIPhoneService::lastNotificationTitle() const {
    return m_notifications.isEmpty() ? QString() : m_notifications.last().title;
}

QString LinuxIPhoneService::lastNotificationMessage() const {
    return m_notifications.isEmpty() ? QString() : m_notifications.last().message;
}

QString LinuxIPhoneService::lastNotificationApp() const {
    return m_notifications.isEmpty() ? QString() : m_notifications.last().appIdentifier;
}

QString LinuxIPhoneService::lastNotificationCategory() const {
    if (m_notifications.isEmpty()) return QString();
    return Notification::categoryName(m_notifications.last().category);
}

uint32_t LinuxIPhoneService::lastNotificationUid() const {
    return m_notifications.isEmpty() ? 0 : m_notifications.last().uid;
}

bool LinuxIPhoneService::lastNotificationHasPositive() const {
    return !m_notifications.isEmpty() && m_notifications.last().flags.positiveAction;
}

bool LinuxIPhoneService::lastNotificationHasNegative() const {
    return !m_notifications.isEmpty() && m_notifications.last().flags.negativeAction;
}

QString LinuxIPhoneService::lastNotificationPositiveLabel() const {
    return m_notifications.isEmpty() ? QString() : m_notifications.last().positiveActionLabel;
}

QString LinuxIPhoneService::lastNotificationNegativeLabel() const {
    return m_notifications.isEmpty() ? QString() : m_notifications.last().negativeActionLabel;
}

void LinuxIPhoneService::startScan() {
    m_iphoneManager->scanAllPairedDevices();
}

void LinuxIPhoneService::connectBle() {
    if (!m_iphoneManager->connectBle()) {
        setError(QStringLiteral("Не удалось запустить BLE-подключение"));
        return;
    }
    clearError();
}

void LinuxIPhoneService::disconnect() {
    m_iphoneManager->disconnectBluetooth();
}

void LinuxIPhoneService::connectToAddress(const QString &address) {
    if (!m_iphoneManager->connectToAddress(address))
        setError(QStringLiteral("Не удалось выбрать iPhone по Bluetooth-адресу"));
}

void LinuxIPhoneService::reconnectDevice() {
    if (!m_iphoneManager->reconnectNow()) {
        setError("Не удалось переподключить iPhone");
        return;
    }
    clearError();
}

void LinuxIPhoneService::togglePlayback() {
    if (!m_iphoneManager->playPauseMedia()) {
        setError("Не удалось переключить воспроизведение");
        return;
    }
    clearError();
}

void LinuxIPhoneService::nextTrack() {
    if (!m_iphoneManager->nextTrack()) {
        setError("Не удалось переключить на следующий трек");
        return;
    }
    clearError();
}

void LinuxIPhoneService::previousTrack() {
    if (!m_iphoneManager->previousTrack()) {
        setError("Не удалось переключить на предыдущий трек");
        return;
    }
    clearError();
}

void LinuxIPhoneService::startScreenMirroring() {
    const QString uxplay = QStandardPaths::findExecutable("uxplay");
    if (uxplay.isEmpty()) {
        setError("uxplay не установлен");
        return;
    }

    const QString pgrep = QStandardPaths::findExecutable("pgrep");
    if (!pgrep.isEmpty() && QProcess::execute(pgrep, {"-x", "uxplay"}) == 0) {
        // Do not kill a receiver belonging to another application or user.
        clearError();
        return;
    }

    QStringList args;
    const QString gstInspect = QStandardPaths::findExecutable("gst-inspect-1.0");
    if (!gstInspect.isEmpty() && QProcess::execute(gstInspect, {"--exists", "nvh264dec"}) == 0) {
        args << "-vd" << "nvh264dec";
    } else {
        args << "-avdec";
    }

    // Let GStreamer select an available sink. Forcing waylandsink fails on
    // installations without that plugin and on remote/X11 sessions.

    if (!QProcess::startDetached(uxplay, args)) {
        setError("Не удалось запустить показ экрана");
        return;
    }

    qInfo() << "[Screen] Started uxplay with args:" << args;
    clearError();
}

void LinuxIPhoneService::connectPhoneAudio() {
    if (!m_iphoneManager->connectAudioProfile()) {
        setError("Не удалось включить аудио с iPhone на ПК");
        return;
    }
    clearError();
}

void LinuxIPhoneService::startTethering() {
    if (!m_iphoneManager->connectTetheringProfile()) {
        setError("Не удалось поднять Bluetooth-тетеринг");
        return;
    }
    clearError();
}

QString LinuxIPhoneService::startBackup() {
    const QString path = m_usbManager->startBackup();
    if (path.isEmpty()) setError(QStringLiteral("Резервное копирование: требуется доверенный iPhone по USB и idevicebackup2"));
    else clearError();
    return path;
}

void LinuxIPhoneService::setNotificationsEnabled(bool enabled) {
    if (m_notificationsEnabled == enabled) return;
    m_notificationsEnabled = enabled;
    if (!enabled) onAncsSessionEnded();
    saveSettings();
    emit propertiesChanged();
}

void LinuxIPhoneService::setAutoReconnect(bool enabled) {
    if (m_autoReconnect == enabled) return;
    m_autoReconnect = enabled;
    m_iphoneManager->setAutoReconnect(enabled);
    saveSettings();
    emit propertiesChanged();
}

void LinuxIPhoneService::setDesktopNotifications(bool enabled) {
    if (m_desktopNotifications == enabled) return;
    m_desktopNotifications = enabled;
    if (!enabled) {
        QDBusInterface iface(QStringLiteral("org.freedesktop.Notifications"),
                             QStringLiteral("/org/freedesktop/Notifications"),
                             QStringLiteral("org.freedesktop.Notifications"),
                             QDBusConnection::sessionBus());
        for (uint id : std::as_const(m_desktopNotifIds))
            iface.asyncCall(QStringLiteral("CloseNotification"), id);
        m_desktopNotifIds.clear();
    }
    saveSettings();
    emit propertiesChanged();
}

void LinuxIPhoneService::performPositiveAction(uint32_t uid) {
    if (!m_ancsAvailable) return;
    const auto it = std::find_if(m_notifications.cbegin(), m_notifications.cend(),
                                 [uid](const Notification &n) { return n.uid == uid; });
    if (it != m_notifications.cend() && it->flags.positiveAction)
        m_iphoneManager->ancsManager()->performPositiveAction(uid);
}

void LinuxIPhoneService::performNegativeAction(uint32_t uid) {
    if (!m_ancsAvailable) return;
    const auto it = std::find_if(m_notifications.cbegin(), m_notifications.cend(),
                                 [uid](const Notification &n) { return n.uid == uid; });
    if (it != m_notifications.cend() && it->flags.negativeAction)
        m_iphoneManager->ancsManager()->performNegativeAction(uid);
}

void LinuxIPhoneService::onDesktopActionInvoked(uint notificationId, const QString &action) {
    const uint32_t uid = m_desktopNotifIds.key(notificationId, 0);
    if (!m_desktopNotifIds.contains(uid) || m_desktopNotifIds.value(uid) != notificationId) return;
    if (action == QStringLiteral("positive")) performPositiveAction(uid);
    else if (action == QStringLiteral("negative")) performNegativeAction(uid);
}

void LinuxIPhoneService::onAncsSessionEnded() {
    m_notifications.clear();
    QDBusInterface iface(QStringLiteral("org.freedesktop.Notifications"),
                         QStringLiteral("/org/freedesktop/Notifications"),
                         QStringLiteral("org.freedesktop.Notifications"),
                         QDBusConnection::sessionBus());
    for (uint id : std::as_const(m_desktopNotifIds))
        iface.asyncCall(QStringLiteral("CloseNotification"), id);
    m_desktopNotifIds.clear();
    emit propertiesChanged();
}

void LinuxIPhoneService::onDeviceConnected() {
    auto &state = m_iphoneManager->deviceState();
    qInfo() << "[Service] iPhone connected:" << state.deviceName;

    m_settings.setValue("Device/address", state.bluetoothAddress);
    m_settings.setValue("Device/name", state.deviceName);
    saveSettings();

    clearError(true);
    emit deviceConnected(state.deviceName);
    emit propertiesChanged();
}

void LinuxIPhoneService::onDeviceDisconnected() {
    qInfo() << "[Service] iPhone disconnected";
    m_ancsAvailable = false;
    onAncsStatusChanged();
    emit deviceDisconnected();
    emit propertiesChanged();
}

void LinuxIPhoneService::onStateChanged() {
    const auto &state = m_iphoneManager->deviceState();
    if (!state.bluetoothAddress.isEmpty()
        && m_settings.value("Device/address").toString() != state.bluetoothAddress) {
        m_settings.setValue("Device/address", state.bluetoothAddress);
        m_settings.setValue("Device/name", state.deviceName);
        saveSettings();
    }

    if (state.connected
        && (state.batteryAvailable || state.mediaAvailable)
        && !m_lastErrorFromAncs
        && (m_lastError.startsWith("BLE:") || m_lastError.startsWith("BLE error"))) {
        clearError();
    }

    emit propertiesChanged();
}

void LinuxIPhoneService::onManagerError(const QString &error) {
    const auto &state = m_iphoneManager->deviceState();
    if ((error.startsWith("BLE:") || error.startsWith("BLE error"))
        && state.connected
        && (state.batteryAvailable || state.mediaAvailable)
        && !m_lastErrorFromAncs) {
        clearError();
        return;
    }

    setError(error);
}

void LinuxIPhoneService::onAncsStatusChanged() {
    m_ancsStatus = m_iphoneManager->ancsStatusCode();
    m_ancsStatusText = m_iphoneManager->ancsStatusText();
    m_ancsGuidance = m_iphoneManager->ancsGuidance();
    m_ancsAvailable = (m_ancsStatus == QStringLiteral("ready"));

    if (m_ancsAvailable) {
        clearError(true);
    } else if (m_notificationsEnabled
               && m_ancsStatus != QStringLiteral("idle")
               && m_ancsStatus != QStringLiteral("discovering")) {
        setError(m_ancsGuidance.isEmpty() ? m_ancsStatusText : m_ancsGuidance, true);
    }

    emit propertiesChanged();
}

void LinuxIPhoneService::onNotification(const Notification &notification) {
    if (!m_notificationsEnabled) return;

    // Remove existing entry with same UID (handles Modified events)
    m_notifications.erase(
        std::remove_if(m_notifications.begin(), m_notifications.end(),
                       [&](const Notification &n) { return n.uid == notification.uid; }),
        m_notifications.end());

    // Store notification
    m_notifications.append(notification);
    while (m_notifications.size() > MAX_NOTIFICATIONS) {
        m_notifications.removeFirst();
    }

    // Notification contents are private: never log message bodies to the journal.
    if (m_desktopNotifications && notification.hasDetails() && !notification.flags.silent
        && !notification.flags.preExisting) {
        sendDesktopNotification(notification);
    }

    emit notificationReceived(notification.title, notification.message,
                              notification.appIdentifier,
                              Notification::categoryName(notification.category),
                              notification.uid);
    emit propertiesChanged();
}

void LinuxIPhoneService::onNotificationRemoved(uint32_t uid) {
    m_notifications.erase(
        std::remove_if(m_notifications.begin(), m_notifications.end(),
                       [uid](const Notification &n) { return n.uid == uid; }),
        m_notifications.end());

    // Close matching desktop notification
    if (m_desktopNotifIds.contains(uid)) {
        QDBusInterface iface(
            QStringLiteral("org.freedesktop.Notifications"),
            QStringLiteral("/org/freedesktop/Notifications"),
            QStringLiteral("org.freedesktop.Notifications"),
            QDBusConnection::sessionBus());
        iface.asyncCall(QStringLiteral("CloseNotification"), m_desktopNotifIds.take(uid));
    }

    emit propertiesChanged();
}

void LinuxIPhoneService::sendDesktopNotification(const Notification &notif) {
    QString summary = notif.title.isEmpty() ? notif.appIdentifier : notif.title;
    QString body = notif.message;
    if (!notif.subtitle.isEmpty()) {
        body = notif.subtitle + "\n" + body;
    }

    QString icon = "phone";
    switch (notif.category) {
    case NotificationCategory::IncomingCall:
    case NotificationCategory::MissedCall:
        icon = "call-start"; break;
    case NotificationCategory::Email:
        icon = "mail-message"; break;
    case NotificationCategory::Social:
        icon = "user-available"; break;
    case NotificationCategory::Schedule:
        icon = "x-office-calendar"; break;
    case NotificationCategory::News:
        icon = "news-subscribe"; break;
    case NotificationCategory::Entertainment:
        icon = "applications-multimedia"; break;
    default: break;
    }

    // Build actions for actionable notifications (calls)
    QStringList actions;
    if (notif.flags.positiveAction) {
        actions << "positive"
                << (notif.positiveActionLabel.isEmpty() ? "Accept" : notif.positiveActionLabel);
    }
    if (notif.flags.negativeAction) {
        actions << "negative"
                << (notif.negativeActionLabel.isEmpty() ? "Dismiss" : notif.negativeActionLabel);
    }

    // Urgency: 2=critical (calls), 1=normal, 0=low
    uint8_t urgency = 1;
    int timeout = -1; // server default
    if (notif.category == NotificationCategory::IncomingCall) {
        urgency = 2;
        timeout = 0; // persistent until dismissed
    }

    QVariantMap hints;
    hints["urgency"] = QVariant::fromValue(urgency);
    hints["desktop-entry"] = QStringLiteral("linuxiphone");

    // Replace existing notification for same UID
    uint32_t replacesId = m_desktopNotifIds.value(notif.uid, 0);

    QDBusInterface iface(
        QStringLiteral("org.freedesktop.Notifications"),
        QStringLiteral("/org/freedesktop/Notifications"),
        QStringLiteral("org.freedesktop.Notifications"),
        QDBusConnection::sessionBus());
    iface.setTimeout(2000);

    QDBusReply<uint> reply = iface.call(
        QStringLiteral("Notify"),
        QStringLiteral("LinuxIPhone"),  // app_name
        replacesId,                      // replaces_id
        icon,                            // app_icon
        summary,                         // summary
        body,                            // body
        actions,                         // actions
        hints,                           // hints
        timeout);                        // expire_timeout

    if (reply.isValid()) {
        m_desktopNotifIds[notif.uid] = reply.value();
    }
}

QString LinuxIPhoneService::getNotificationsJson() const {
    QJsonArray arr;
    for (const auto &n : m_notifications) {
        QJsonObject obj;
        obj["uid"] = static_cast<qint64>(n.uid);
        obj["title"] = n.title;
        obj["subtitle"] = n.subtitle;
        obj["message"] = n.message;
        obj["app"] = n.appIdentifier;
        obj["category"] = Notification::categoryName(n.category);
        obj["timestamp"] = n.timestamp.toString(Qt::ISODate);
        obj["important"] = n.flags.important;
        arr.append(obj);
    }
    return QJsonDocument(arr).toJson(QJsonDocument::Compact);
}

QString LinuxIPhoneService::getDeviceInfoJson() const {
    auto &s = m_iphoneManager->deviceState();
    QJsonObject obj;
    obj["connected"] = s.connected;
    obj["bleConnected"] = s.bleConnected;
    obj["nearby"] = s.nearby;
    obj["name"] = s.deviceName;
    obj["address"] = s.bluetoothAddress;
    obj["model"] = s.modelNumber;
    obj["serial"] = s.serialNumber;
    obj["firmware"] = s.firmwareRevision;
    obj["hardware"] = s.hardwareRevision;
    obj["software"] = s.softwareRevision;
    obj["manufacturer"] = s.manufacturerName;
    obj["battery"] = s.batteryLevel;
    obj["batteryAvailable"] = s.batteryAvailable;
    obj["batteryApproximate"] = s.batteryApproximate;
    obj["batterySource"] = s.batterySource;
    obj["batteryUpdatedAt"] = s.batteryUpdatedAt;
    obj["lastSeenAt"] = s.lastSeenAt;
    obj["rssi"] = s.rssi;
    obj["paired"] = s.paired;
    obj["trusted"] = s.trusted;
    obj["servicesResolved"] = s.servicesResolved;
    obj["connectionState"] = s.connectionState;
    obj["availableProfiles"] = QJsonArray::fromStringList(s.availableProfiles);
    obj["ancsAvailable"] = m_ancsAvailable;
    obj["ancsStatus"] = m_ancsStatus;
    obj["ancsStatusText"] = m_ancsStatusText;
    obj["ancsGuidance"] = m_ancsGuidance;
    obj["notificationsEnabled"] = m_notificationsEnabled;
    obj["desktopNotifications"] = m_desktopNotifications;
    obj["autoReconnect"] = m_autoReconnect;
    obj["notificationCount"] = m_notifications.size();
    obj["mediaAvailable"] = s.mediaAvailable;
    obj["mediaPlayerName"] = s.mediaPlayerName;
    obj["mediaStatus"] = s.mediaStatus;
    obj["mediaTitle"] = s.mediaTitle;
    obj["mediaArtist"] = s.mediaArtist;
    obj["mediaAlbum"] = s.mediaAlbum;
    obj["mediaPosition"] = static_cast<qint64>(s.mediaPosition);
    obj["mediaDuration"] = static_cast<qint64>(s.mediaDuration);
    obj["iphoneActivity"] = s.iphoneActivity;
    obj["iphoneWifiEnabled"] = s.iphoneWifiEnabled;
    obj["iphoneAirpodsConnected"] = s.iphoneAirpodsConnected;
    obj["iphoneClipboardActive"] = s.iphoneClipboardActive;
    obj["tetherBattery"] = s.tetherBattery;
    obj["tetherNetwork"] = s.tetherNetwork;
    obj["tetherSignal"] = s.tetherSignal;
    obj["findMyBeaconSeen"] = s.findMyBeaconSeen;
    obj["findMyBattery"] = s.findMyBattery;
    obj["airDropActive"] = s.airDropActive;
    obj["lastError"] = m_lastError;
    obj["usbConnected"] = m_usbManager->connected();
    obj["usbTrusted"] = m_usbManager->trusted();
    obj["usbStatus"] = m_usbManager->status();
    obj["backupInProgress"] = m_usbManager->backupInProgress();
    obj["backupStatus"] = m_usbManager->backupStatus();
    obj["backupPath"] = m_usbManager->backupPath();
    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

void LinuxIPhoneService::setError(const QString &error, bool fromAncs) {
    if (error.isEmpty() || m_lastError == error) {
        if (m_lastError == error) {
            m_lastErrorFromAncs = fromAncs;
        }
        return;
    }
    m_lastError = error;
    m_lastErrorFromAncs = fromAncs;
    emit propertiesChanged();
}

void LinuxIPhoneService::clearError(bool clearAncsOnly) {
    if (m_lastError.isEmpty() || (clearAncsOnly && !m_lastErrorFromAncs)) {
        return;
    }
    m_lastError.clear();
    m_lastErrorFromAncs = false;
    emit propertiesChanged();
}

void LinuxIPhoneService::loadSettings() {
    m_notificationsEnabled = m_settings.value("Settings/notificationsEnabled", true).toBool();
    m_autoReconnect = m_settings.value("Settings/autoReconnect", true).toBool();
    m_desktopNotifications = m_settings.value("Settings/desktopNotifications", true).toBool();
}

void LinuxIPhoneService::saveSettings() {
    m_settings.setValue("Settings/notificationsEnabled", m_notificationsEnabled);
    m_settings.setValue("Settings/autoReconnect", m_autoReconnect);
    m_settings.setValue("Settings/desktopNotifications", m_desktopNotifications);
}

} // namespace LinuxIPhone
