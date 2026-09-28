#pragma once
#include <QObject>
#include <QList>
#include <QHash>
#include <QProcess>
#include <QSettings>
#include "models/devicestate.h"
#include "models/notification.h"
#include "ble/iphonemanager.h"
#include "usb/usbdevicemanager.h"

namespace LinuxIPhone {

class LinuxIPhoneService : public QObject {
    Q_OBJECT
public:
    explicit LinuxIPhoneService(QObject *parent = nullptr);
    ~LinuxIPhoneService();

    bool initialize();

    // State access
    const DeviceState &deviceState() const;
    bool notificationsEnabled() const { return m_notificationsEnabled; }
    int notificationCount() const { return m_notifications.size(); }
    QString lastNotificationTitle() const;
    QString lastNotificationMessage() const;
    QString lastNotificationApp() const;
    QString lastNotificationCategory() const;
    uint32_t lastNotificationUid() const;
    bool lastNotificationHasPositive() const;
    bool lastNotificationHasNegative() const;
    QString lastNotificationPositiveLabel() const;
    QString lastNotificationNegativeLabel() const;
    bool autoReconnect() const { return m_autoReconnect; }
    bool desktopNotifications() const { return m_desktopNotifications; }
    bool ancsAvailable() const { return m_ancsAvailable; }
    QString ancsStatus() const { return m_ancsStatus; }
    QString ancsStatusText() const { return m_ancsStatusText; }
    QString ancsGuidance() const { return m_ancsGuidance; }
    QString lastError() const { return m_lastError; }
    bool usbConnected() const { return m_usbManager->connected(); }
    bool usbTrusted() const { return m_usbManager->trusted(); }
    QString usbStatus() const { return m_usbManager->status(); }
    bool backupInProgress() const { return m_usbManager->backupInProgress(); }
    QString backupStatus() const { return m_usbManager->backupStatus(); }
    QString backupPath() const { return m_usbManager->backupPath(); }

    // Actions
    void startScan();
    void connectBle();
    void disconnect();
    void connectToAddress(const QString &address);
    void reconnectDevice();
    void togglePlayback();
    void nextTrack();
    void previousTrack();
    void startScreenMirroring();
    void connectPhoneAudio();
    void startTethering();
    QString startBackup();
    void setNotificationsEnabled(bool enabled);
    void setAutoReconnect(bool enabled);
    void setDesktopNotifications(bool enabled);
    void performPositiveAction(uint32_t uid);
    void performNegativeAction(uint32_t uid);

    // Data export
    QString getNotificationsJson() const;
    QString getDeviceInfoJson() const;

signals:
    void propertiesChanged();
    void deviceConnected(const QString &name);
    void deviceDisconnected();
    void notificationReceived(const QString &title, const QString &message,
                              const QString &app, const QString &category, uint32_t uid);

private slots:
    void onDeviceConnected();
    void onDeviceDisconnected();
    void onStateChanged();
    void onNotification(const Notification &notification);
    void onNotificationRemoved(uint32_t uid);
    void onManagerError(const QString &error);
    void onAncsStatusChanged();
    void onAncsSessionEnded();
    void onDesktopActionInvoked(uint notificationId, const QString &action);

private:
    void sendDesktopNotification(const Notification &notif);
    void setError(const QString &error, bool fromAncs = false);
    void clearError(bool clearAncsOnly = false);
    void loadSettings();
    void saveSettings();

    IPhoneManager *m_iphoneManager;
    UsbDeviceManager *m_usbManager;
    QSettings m_settings;

    QList<Notification> m_notifications;
    static constexpr int MAX_NOTIFICATIONS = 50;

    bool m_notificationsEnabled = true;
    bool m_autoReconnect = true;
    bool m_desktopNotifications = true;
    bool m_ancsAvailable = false;
    QString m_ancsStatus = QStringLiteral("idle");
    QString m_ancsStatusText;
    QString m_ancsGuidance;
    QString m_lastError;
    bool m_lastErrorFromAncs = false;

    // Desktop notification ID tracking (ANCS UID -> freedesktop notif ID)
    QHash<uint32_t, uint> m_desktopNotifIds;
};

} // namespace LinuxIPhone
