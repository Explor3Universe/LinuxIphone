#pragma once
#include <QObject>
#include <QTimer>
#include <QLowEnergyController>
#include <QLowEnergyService>
#include <QLowEnergyCharacteristic>
#include <QByteArray>
#include <QMap>
#include <QQueue>
#include <QString>
#include "models/notification.h"

namespace LinuxIPhone {

class AncsManager : public QObject {
    Q_OBJECT
public:
    explicit AncsManager(QObject *parent = nullptr);

    void setController(QLowEnergyController *controller);
    void discoverAncs();
    void markBleUnavailable(const QString &detail = {});
    void requestNotificationAttributes(uint32_t uid);
    void performPositiveAction(uint32_t uid);
    void performNegativeAction(uint32_t uid);

    QString statusCode() const { return m_statusCode; }
    QString statusText() const { return m_statusText; }
    QString guidance() const { return m_guidance; }

    // ANCS UUIDs
    static const QBluetoothUuid ANCS_SERVICE_UUID;
    static const QBluetoothUuid NOTIFICATION_SOURCE_UUID;
    static const QBluetoothUuid CONTROL_POINT_UUID;
    static const QBluetoothUuid DATA_SOURCE_UUID;

signals:
    void notificationReceived(const Notification &notification);
    void notificationRemoved(uint32_t uid);
    void sessionEnded();
    void ancsReady();
    void ancsError(const QString &error);
    void statusChanged();

private slots:
    void onServiceDiscovered(const QBluetoothUuid &uuid);
    void onDiscoveryFinished();
    void onServiceStateChanged(QLowEnergyService::ServiceState state);
    void onNotificationSourceChanged(const QLowEnergyCharacteristic &ch, const QByteArray &value);
    void onDataSourceChanged(const QLowEnergyCharacteristic &ch, const QByteArray &value);

private:
    void subscribeToCharacteristic(const QLowEnergyCharacteristic &ch);
    void parseNotificationSource(const QByteArray &data);
    void parseDataSource(const QByteArray &data);
    void processFragmentedResponse();
    void requestNextNotification();
    void finishNotificationRequest(bool success);
    void resetDiscoveryState();
    void setStatus(const QString &code, const QString &text,
                   const QString &guidance = {}, bool emitError = false);
    void scheduleRediscovery();

    QLowEnergyController *m_controller = nullptr;
    QLowEnergyService *m_ancsService = nullptr;

    QLowEnergyCharacteristic m_notificationSource;
    QLowEnergyCharacteristic m_controlPoint;
    QLowEnergyCharacteristic m_dataSource;

    QMap<uint32_t, Notification> m_pendingNotifications;
    QQueue<uint32_t> m_requestQueue;
    uint32_t m_activeUid = 0;
    bool m_requestActive = false;
    bool m_dataSourceSubscribed = false;
    bool m_notificationSourceSubscribed = false;
    QByteArray m_dataBuffer;
    QTimer *m_fragmentTimer = nullptr;
    QTimer *m_retryTimer = nullptr;
    QTimer *m_setupTimer = nullptr;
    bool m_sawAncsService = false;
    bool m_sawAnyService = false;
    int m_retryAttempt = 0;
    QString m_statusCode = QStringLiteral("idle");
    QString m_statusText;
    QString m_guidance;

    static constexpr int MAX_DISCOVERY_RETRIES = 3;
    static constexpr int MAX_PENDING_NOTIFICATIONS = 100;
    static constexpr int MAX_RESPONSE_BYTES = 16384;
};

} // namespace LinuxIPhone
