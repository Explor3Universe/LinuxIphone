#pragma once
#include <QObject>
#include <QTimer>
#include <QElapsedTimer>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusObjectPath>
#include <QDBusPendingReply>
#include <QBluetoothDeviceInfo>
#include <QBluetoothDeviceDiscoveryAgent>
#include <QBluetoothUuid>
#include <QLowEnergyController>
#include <QLowEnergyService>
#include "models/devicestate.h"
#include "models/notification.h"
#include "ble/ancsmanager.h"
#include "ble/continuityparser.h"

namespace LinuxIPhone {

class IPhoneManager : public QObject {
    Q_OBJECT
public:
    explicit IPhoneManager(QObject *parent = nullptr);
    ~IPhoneManager();

    void startMonitoring();
    void scanAllPairedDevices();
    bool connectBle();
    bool connectToAddress(const QString &address);
    void disconnectDevice();
    void disconnectBluetooth();
    void setAutoReconnect(bool enabled) { m_autoReconnect = enabled; }
    bool reconnectNow();
    bool playPauseMedia();
    bool nextTrack();
    bool previousTrack();
    bool connectAudioProfile();
    bool connectTetheringProfile();

    const DeviceState &deviceState() const { return m_state; }
    AncsManager *ancsManager() { return m_ancsManager; }
    QString ancsStatusCode() const { return m_ancsManager->statusCode(); }
    QString ancsStatusText() const { return m_ancsManager->statusText(); }
    QString ancsGuidance() const { return m_ancsManager->guidance(); }

signals:
    void deviceConnected();
    void deviceDisconnected();
    void stateChanged();
    void errorOccurred(const QString &error);

private slots:
    void onServiceDiscovered(const QBluetoothUuid &uuid);
    void onBatteryServiceStateChanged(QLowEnergyService::ServiceState state);
    void onBatteryCharacteristicChanged(const QLowEnergyCharacteristic &ch,
                                       const QByteArray &value);
    void onPlayerPropertiesChanged(const QString &interface,
                                   const QVariantMap &changed,
                                   const QStringList &invalidated);
    void stopDiscoveryBurst();
    void onBleAdvertisement(const QBluetoothDeviceInfo &info);
    void onBluezPropertiesChanged(const QString &interface,
                                  const QVariantMap &changed,
                                  const QStringList &invalidated);
    void pollDeviceState();

private:
    QStringList availableDevicePaths() const;
    void scanPairedDevices();
    bool isAppleDevice(const QString &devicePath);
    void readDeviceProperties(const QString &devicePath);
    void readBattery(const QString &devicePath);
    void readMediaPlayer(const QString &playerPath);
    void setWatchedDevicePath(const QString &devicePath);
    void setWatchedPlayerPath(const QString &playerPath);
    void requestBluezConnect();
    bool requestBluezMethod(const QString &objectPath,
                            const QString &interface,
                            const QString &method,
                            const QVariantList &args = {});
    bool connectProfile(const QString &uuid, const QString &label);
    bool sendPlayerCommand(const QString &method);
    void startDiscoveryBurst();
    void touchSeen();
    void refreshPresenceState();
    void updateConnectionState();
    void setError(const QString &error);
    void clearMediaState();
    QString playerPath() const;
    QString macToPath(const QString &mac);
    void tryBleConnection();
    void scheduleBleRetry();
    void resetGattBattery();
    void stopBleSession(const QString &reason);
    void applyBatteryValue(uint8_t level, bool exact);

    AncsManager *m_ancsManager;
    QLowEnergyController *m_bleController = nullptr;
    QLowEnergyService *m_batteryService = nullptr;
    QBluetoothDeviceDiscoveryAgent *m_bleScanner = nullptr;
    QBluetoothDeviceInfo m_bleCandidate;
    QTimer m_gattTimeoutTimer;
    QTimer m_bleReconnectTimer;
    QTimer m_continuityStaleTimer;
    int m_bleReconnectAttempts = 0;
    static constexpr int MAX_BLE_RECONNECT_ATTEMPTS = 3;
    DeviceState m_state;

    QString m_devicePath;
    QString m_watchedDevicePath;
    QString m_playerPath;
    QString m_watchedPlayerPath;
    QString m_targetAddress;
    QString m_discoveryAdapterPath;
    QTimer m_pollTimer;
    QTimer m_discoveryStopTimer;
    bool m_wasConnected = false;
    bool m_autoReconnect = true;
    bool m_bleRequested = false;
    bool m_hasExactBatteryLevel = false;
    QElapsedTimer m_lastConnectAttempt;
    QElapsedTimer m_lastDiscoveryAttempt;
    QElapsedTimer m_lastSeenTimer;

    static constexpr uint16_t APPLE_COMPANY_ID = 0x004C;
    static const QBluetoothUuid BATTERY_SERVICE_UUID;
    static const QBluetoothUuid BATTERY_LEVEL_UUID;
    static constexpr auto A2DP_SOURCE_UUID = "0000110a-0000-1000-8000-00805f9b34fb";
    static constexpr auto NAP_UUID = "00001116-0000-1000-8000-00805f9b34fb";
};

} // namespace LinuxIPhone
