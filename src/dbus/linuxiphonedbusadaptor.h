#pragma once
#include <QDBusAbstractAdaptor>
#include <QDBusVariant>
#include <QStringList>
#include "service/linuxiphoneservice.h"

namespace LinuxIPhone {

class LinuxIPhoneDBusAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "me.linuxiphone.Manager")

    // Connection state
    Q_PROPERTY(bool Connected READ connected NOTIFY propertiesChanged)
    Q_PROPERTY(bool Nearby READ nearby NOTIFY propertiesChanged)
    Q_PROPERTY(bool Paired READ paired NOTIFY propertiesChanged)
    Q_PROPERTY(bool Trusted READ trusted NOTIFY propertiesChanged)
    Q_PROPERTY(bool ServicesResolved READ servicesResolved NOTIFY propertiesChanged)
    Q_PROPERTY(int RSSI READ rssi NOTIFY propertiesChanged)
    Q_PROPERTY(QString DeviceName READ deviceName NOTIFY propertiesChanged)
    Q_PROPERTY(QString BluetoothAddress READ bluetoothAddress NOTIFY propertiesChanged)
    Q_PROPERTY(QString ModelNumber READ modelNumber NOTIFY propertiesChanged)
    Q_PROPERTY(QString SerialNumber READ serialNumber NOTIFY propertiesChanged)
    Q_PROPERTY(QString FirmwareRevision READ firmwareRevision NOTIFY propertiesChanged)
    Q_PROPERTY(QString HardwareRevision READ hardwareRevision NOTIFY propertiesChanged)
    Q_PROPERTY(QString SoftwareRevision READ softwareRevision NOTIFY propertiesChanged)
    Q_PROPERTY(QString ManufacturerName READ manufacturerName NOTIFY propertiesChanged)
    Q_PROPERTY(QString LastSeenAt READ lastSeenAt NOTIFY propertiesChanged)
    Q_PROPERTY(QString ConnectionState READ connectionState NOTIFY propertiesChanged)

    // Battery
    Q_PROPERTY(bool BleConnected READ bleConnected NOTIFY propertiesChanged)
    Q_PROPERTY(int BatteryLevel READ batteryLevel NOTIFY propertiesChanged)
    Q_PROPERTY(bool BatteryAvailable READ batteryAvailable NOTIFY propertiesChanged)
    Q_PROPERTY(bool BatteryApproximate READ batteryApproximate NOTIFY propertiesChanged)
    Q_PROPERTY(QString BatterySource READ batterySource NOTIFY propertiesChanged)
    Q_PROPERTY(QString BatteryUpdatedAt READ batteryUpdatedAt NOTIFY propertiesChanged)

    // ANCS
    Q_PROPERTY(bool AncsAvailable READ ancsAvailable NOTIFY propertiesChanged)
    Q_PROPERTY(bool NotificationsEnabled READ notificationsEnabled NOTIFY propertiesChanged)
    Q_PROPERTY(int NotificationCount READ notificationCount NOTIFY propertiesChanged)
    Q_PROPERTY(QString LastNotificationTitle READ lastNotificationTitle NOTIFY propertiesChanged)
    Q_PROPERTY(QString LastNotificationMessage READ lastNotificationMessage NOTIFY propertiesChanged)
    Q_PROPERTY(QString LastNotificationApp READ lastNotificationApp NOTIFY propertiesChanged)
    Q_PROPERTY(QString LastNotificationCategory READ lastNotificationCategory NOTIFY propertiesChanged)
    Q_PROPERTY(uint LastNotificationUid READ lastNotificationUid NOTIFY propertiesChanged)
    Q_PROPERTY(bool LastNotificationHasPositive READ lastNotificationHasPositive NOTIFY propertiesChanged)
    Q_PROPERTY(bool LastNotificationHasNegative READ lastNotificationHasNegative NOTIFY propertiesChanged)
    Q_PROPERTY(QString LastNotificationPositiveLabel READ lastNotificationPositiveLabel NOTIFY propertiesChanged)
    Q_PROPERTY(QString LastNotificationNegativeLabel READ lastNotificationNegativeLabel NOTIFY propertiesChanged)
    Q_PROPERTY(QString AncsStatus READ ancsStatus NOTIFY propertiesChanged)
    Q_PROPERTY(QString AncsStatusText READ ancsStatusText NOTIFY propertiesChanged)
    Q_PROPERTY(QString AncsGuidance READ ancsGuidance NOTIFY propertiesChanged)
    Q_PROPERTY(QString LastError READ lastError NOTIFY propertiesChanged)
    Q_PROPERTY(bool UsbConnected READ usbConnected NOTIFY propertiesChanged)
    Q_PROPERTY(bool UsbTrusted READ usbTrusted NOTIFY propertiesChanged)
    Q_PROPERTY(QString UsbStatus READ usbStatus NOTIFY propertiesChanged)
    Q_PROPERTY(bool BackupInProgress READ backupInProgress NOTIFY propertiesChanged)
    Q_PROPERTY(QString BackupStatus READ backupStatus NOTIFY propertiesChanged)
    Q_PROPERTY(QString BackupPath READ backupPath NOTIFY propertiesChanged)

    // Media
    Q_PROPERTY(bool MediaAvailable READ mediaAvailable NOTIFY propertiesChanged)
    Q_PROPERTY(QString MediaPlayerName READ mediaPlayerName NOTIFY propertiesChanged)
    Q_PROPERTY(QString MediaStatus READ mediaStatus NOTIFY propertiesChanged)
    Q_PROPERTY(QString MediaStatusText READ mediaStatusText NOTIFY propertiesChanged)
    Q_PROPERTY(QString MediaTitle READ mediaTitle NOTIFY propertiesChanged)
    Q_PROPERTY(QString MediaArtist READ mediaArtist NOTIFY propertiesChanged)
    Q_PROPERTY(QString MediaAlbum READ mediaAlbum NOTIFY propertiesChanged)
    Q_PROPERTY(uint MediaPosition READ mediaPosition NOTIFY propertiesChanged)
    Q_PROPERTY(uint MediaDuration READ mediaDuration NOTIFY propertiesChanged)

    // Continuity BLE (passive scanning)
    Q_PROPERTY(QString IphoneActivity READ iphoneActivity NOTIFY propertiesChanged)
    Q_PROPERTY(bool IphoneWifiEnabled READ iphoneWifiEnabled NOTIFY propertiesChanged)
    Q_PROPERTY(bool IphoneAirpodsConnected READ iphoneAirpodsConnected NOTIFY propertiesChanged)
    Q_PROPERTY(bool IphoneClipboardActive READ iphoneClipboardActive NOTIFY propertiesChanged)
    Q_PROPERTY(int TetherBattery READ tetherBattery NOTIFY propertiesChanged)
    Q_PROPERTY(QString TetherNetwork READ tetherNetwork NOTIFY propertiesChanged)
    Q_PROPERTY(int TetherSignal READ tetherSignal NOTIFY propertiesChanged)
    Q_PROPERTY(bool FindMyBeaconSeen READ findMyBeaconSeen NOTIFY propertiesChanged)
    Q_PROPERTY(int FindMyBattery READ findMyBattery NOTIFY propertiesChanged)
    Q_PROPERTY(bool AirDropActive READ airDropActive NOTIFY propertiesChanged)

    // Settings
    Q_PROPERTY(bool AutoReconnect READ autoReconnect NOTIFY propertiesChanged)
    Q_PROPERTY(bool DesktopNotifications READ desktopNotifications NOTIFY propertiesChanged)

public:
    explicit LinuxIPhoneDBusAdaptor(LinuxIPhoneService *service)
        : QDBusAbstractAdaptor(service), m_service(service)
    {
        connect(m_service, &LinuxIPhoneService::propertiesChanged,
                this, &LinuxIPhoneDBusAdaptor::propertiesChanged);
        connect(m_service, &LinuxIPhoneService::deviceConnected,
                this, &LinuxIPhoneDBusAdaptor::DeviceConnected);
        connect(m_service, &LinuxIPhoneService::deviceDisconnected,
                this, &LinuxIPhoneDBusAdaptor::DeviceDisconnected);
        connect(m_service, &LinuxIPhoneService::notificationReceived,
                this, &LinuxIPhoneDBusAdaptor::NotificationReceived);
    }

    // Property getters
    bool connected() const { return m_service->deviceState().connected; }
    bool nearby() const { return m_service->deviceState().nearby; }
    bool paired() const { return m_service->deviceState().paired; }
    bool trusted() const { return m_service->deviceState().trusted; }
    bool servicesResolved() const { return m_service->deviceState().servicesResolved; }
    int rssi() const { return m_service->deviceState().rssi; }
    QString deviceName() const { return m_service->deviceState().deviceName; }
    QString bluetoothAddress() const { return m_service->deviceState().bluetoothAddress; }
    QString modelNumber() const { return m_service->deviceState().modelNumber; }
    QString serialNumber() const { return m_service->deviceState().serialNumber; }
    QString firmwareRevision() const { return m_service->deviceState().firmwareRevision; }
    QString hardwareRevision() const { return m_service->deviceState().hardwareRevision; }
    QString softwareRevision() const { return m_service->deviceState().softwareRevision; }
    QString manufacturerName() const { return m_service->deviceState().manufacturerName; }
    QString lastSeenAt() const { return m_service->deviceState().lastSeenAt; }
    QString connectionState() const { return m_service->deviceState().connectionState; }

    bool bleConnected() const { return m_service->deviceState().bleConnected; }
    int batteryLevel() const { return m_service->deviceState().batteryLevel; }
    bool batteryAvailable() const { return m_service->deviceState().batteryAvailable; }
    bool batteryApproximate() const { return m_service->deviceState().batteryApproximate; }
    QString batterySource() const { return m_service->deviceState().batterySource; }
    QString batteryUpdatedAt() const { return m_service->deviceState().batteryUpdatedAt; }

    bool ancsAvailable() const { return m_service->ancsAvailable(); }
    bool notificationsEnabled() const { return m_service->notificationsEnabled(); }
    int notificationCount() const { return m_service->notificationCount(); }
    QString lastNotificationTitle() const { return m_service->lastNotificationTitle(); }
    QString lastNotificationMessage() const { return m_service->lastNotificationMessage(); }
    QString lastNotificationApp() const { return m_service->lastNotificationApp(); }
    QString lastNotificationCategory() const { return m_service->lastNotificationCategory(); }
    uint lastNotificationUid() const { return m_service->lastNotificationUid(); }
    bool lastNotificationHasPositive() const { return m_service->lastNotificationHasPositive(); }
    bool lastNotificationHasNegative() const { return m_service->lastNotificationHasNegative(); }
    QString lastNotificationPositiveLabel() const { return m_service->lastNotificationPositiveLabel(); }
    QString lastNotificationNegativeLabel() const { return m_service->lastNotificationNegativeLabel(); }
    QString ancsStatus() const { return m_service->ancsStatus(); }
    QString ancsStatusText() const { return m_service->ancsStatusText(); }
    QString ancsGuidance() const { return m_service->ancsGuidance(); }
    QString lastError() const { return m_service->lastError(); }
    bool usbConnected() const { return m_service->usbConnected(); }
    bool usbTrusted() const { return m_service->usbTrusted(); }
    QString usbStatus() const { return m_service->usbStatus(); }
    bool backupInProgress() const { return m_service->backupInProgress(); }
    QString backupStatus() const { return m_service->backupStatus(); }
    QString backupPath() const { return m_service->backupPath(); }

    bool mediaAvailable() const { return m_service->deviceState().mediaAvailable; }
    QString mediaPlayerName() const { return m_service->deviceState().mediaPlayerName; }
    QString mediaStatus() const { return m_service->deviceState().mediaStatus; }
    QString mediaStatusText() const {
        const auto &status = m_service->deviceState().mediaStatus;
        if (status == "playing") return "Воспроизведение";
        if (status == "paused") return "Пауза";
        if (status == "stopped") return "Остановлено";
        return status;
    }
    QString mediaTitle() const { return m_service->deviceState().mediaTitle; }
    QString mediaArtist() const { return m_service->deviceState().mediaArtist; }
    QString mediaAlbum() const { return m_service->deviceState().mediaAlbum; }
    uint mediaPosition() const { return m_service->deviceState().mediaPosition; }
    uint mediaDuration() const { return m_service->deviceState().mediaDuration; }

    QString iphoneActivity() const { return m_service->deviceState().iphoneActivity; }
    bool iphoneWifiEnabled() const { return m_service->deviceState().iphoneWifiEnabled; }
    bool iphoneAirpodsConnected() const { return m_service->deviceState().iphoneAirpodsConnected; }
    bool iphoneClipboardActive() const { return m_service->deviceState().iphoneClipboardActive; }
    int tetherBattery() const { return m_service->deviceState().tetherBattery; }
    QString tetherNetwork() const { return m_service->deviceState().tetherNetwork; }
    int tetherSignal() const { return m_service->deviceState().tetherSignal; }
    bool findMyBeaconSeen() const { return m_service->deviceState().findMyBeaconSeen; }
    int findMyBattery() const { return m_service->deviceState().findMyBattery; }
    bool airDropActive() const { return m_service->deviceState().airDropActive; }

    bool autoReconnect() const { return m_service->autoReconnect(); }
    bool desktopNotifications() const { return m_service->desktopNotifications(); }

public slots:
    Q_NOREPLY void StartScan() { m_service->startScan(); }
    Q_NOREPLY void ConnectBle() { m_service->connectBle(); }
    Q_NOREPLY void Disconnect() { m_service->disconnect(); }
    Q_NOREPLY void ConnectToAddress(const QString &address) { m_service->connectToAddress(address); }
    Q_NOREPLY void ReconnectDevice() { m_service->reconnectDevice(); }
    Q_NOREPLY void TogglePlayback() { m_service->togglePlayback(); }
    Q_NOREPLY void NextTrack() { m_service->nextTrack(); }
    Q_NOREPLY void PreviousTrack() { m_service->previousTrack(); }
    Q_NOREPLY void StartScreenMirroring() { m_service->startScreenMirroring(); }
    Q_NOREPLY void ConnectPhoneAudio() { m_service->connectPhoneAudio(); }
    Q_NOREPLY void StartTethering() { m_service->startTethering(); }
    QString StartBackup() { return m_service->startBackup(); }

    Q_NOREPLY void SetNotificationsEnabled(bool enabled) { m_service->setNotificationsEnabled(enabled); }
    Q_NOREPLY void SetAutoReconnect(bool enabled) { m_service->setAutoReconnect(enabled); }
    Q_NOREPLY void SetDesktopNotifications(bool enabled) { m_service->setDesktopNotifications(enabled); }

    Q_NOREPLY void PerformPositiveAction(uint uid) { m_service->performPositiveAction(uid); }
    Q_NOREPLY void PerformNegativeAction(uint uid) { m_service->performNegativeAction(uid); }

    QString GetNotificationsJson() { return m_service->getNotificationsJson(); }
    QString GetDeviceInfoJson() { return m_service->getDeviceInfoJson(); }

signals:
    void propertiesChanged();
    void DeviceConnected(const QString &name);
    void DeviceDisconnected();
    void NotificationReceived(const QString &title, const QString &message,
                              const QString &app, const QString &category, uint uid);

private:
    LinuxIPhoneService *m_service;
};

} // namespace LinuxIPhone
