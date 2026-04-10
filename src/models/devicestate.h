#pragma once
#include <QStringList>
#include <QString>
#include <cstdint>

namespace LinuxIPhone {

struct DeviceState {
    bool connected = false;
    bool bleConnected = false;
    bool nearby = false;
    bool paired = false;
    bool trusted = false;
    bool servicesResolved = false;
    int rssi = -100;

    // Battery Service (0x180F)
    uint8_t batteryLevel = 0;
    bool batteryAvailable = false;
    bool batteryApproximate = false;
    QString batterySource;
    QString batteryUpdatedAt;

    // Device Information Service (0x180A)
    QString deviceName;
    QString modelNumber;
    QString serialNumber;
    QString firmwareRevision;
    QString hardwareRevision;
    QString softwareRevision;
    QString manufacturerName;

    // Bluetooth
    QString bluetoothAddress;
    QString bluetoothAlias;
    QString lastSeenAt;
    QString connectionState;

    // Media
    bool mediaAvailable = false;
    QString mediaPlayerName;
    QString mediaStatus;
    QString mediaTitle;
    QString mediaArtist;
    QString mediaAlbum;
    uint32_t mediaPosition = 0;
    uint32_t mediaDuration = 0;

    // Profiles / capabilities
    QStringList availableProfiles;

    // Continuity BLE (passive, from nearby iPhone advertisements)
    QString iphoneActivity;         // From Nearby Info (0x10)
    bool iphoneWifiEnabled = false;
    bool iphoneAirpodsConnected = false;
    bool iphoneClipboardActive = false; // From Handoff (0x0C)
    int tetherBattery = -1;         // From Tethering Source (0x0E)
    QString tetherNetwork;
    int tetherSignal = -1;
    bool findMyBeaconSeen = false;  // From Find My (0x12)
    uint8_t findMyBattery = 0;
    bool airDropActive = false;     // From AirDrop (0x05)

    void reset() { *this = DeviceState{}; }
};

} // namespace LinuxIPhone
