#pragma once
#include <QByteArray>
#include <QString>
#include <cstdint>

namespace LinuxIPhone {
namespace Continuity {

// ── Apple Continuity BLE message types (company ID 0x004C) ──────────
enum MessageType : uint8_t {
    AirDrop          = 0x05,
    ProximityPairing = 0x07,
    HeySiri          = 0x08,
    AirPlayTarget    = 0x09,
    MagicSwitch      = 0x0B,
    Handoff          = 0x0C,
    TetheringTarget  = 0x0D,
    TetheringSource  = 0x0E,
    NearbyAction     = 0x0F,
    NearbyInfo       = 0x10,
    FindMy           = 0x12,
};

// ── Nearby Info (0x10) ──────────────────────────────────────────────
struct NearbyInfoData {
    enum Activity : uint8_t {
        Unknown           = 0x00,
        Idle              = 0x03,
        AudioPlaying      = 0x05,
        ScreenOn          = 0x07,
        VideoPlaying      = 0x09,
        WatchUnlocked     = 0x0A,
        RecentInteraction = 0x0B,
        Driving           = 0x0D,
        PhoneCall         = 0x0E,
    };

    Activity activity = Unknown;
    bool wifiEnabled = false;
    bool airpodsConnected = false;
    bool watchLocked = true;
    bool autoUnlockEnabled = false;
    uint8_t rawStatus = 0;
    uint8_t rawFlags = 0;

    QString activityString() const;
};

// ── Tethering Source (0x0E) ─────────────────────────────────────────
struct TetheringSourceData {
    enum NetworkType : uint8_t {
        NetUnknown = 0x00,
        OneXRTT    = 0x01,
        GPRS       = 0x02,
        EDGE       = 0x03,
        ThreeG     = 0x04,
        LTE        = 0x05,
    };

    uint8_t batteryLevel = 0;
    NetworkType networkType = NetUnknown;
    uint8_t signalBars = 0;

    QString networkString() const;
};

// ── Handoff (0x0C) ──────────────────────────────────────────────────
struct HandoffData {
    uint8_t version = 0;
    bool clipboardActive = false;
    uint16_t sequenceNumber = 0;
};

// ── AirDrop (0x05) ──────────────────────────────────────────────────
struct AirDropData {
    QByteArray appleIdHash;  // 2 bytes
    QByteArray phoneHash;    // 2 bytes
    QByteArray emailHash;    // 2 bytes
    QByteArray email2Hash;   // 2 bytes
};

// ── Find My (0x12) ──────────────────────────────────────────────────
struct FindMyData {
    bool ownerConnected = false;
    uint8_t batteryState = 0; // 0-3
    QByteArray publicKey;     // 22 bytes
    uint8_t hint = 0;
};

// ── Parsers ─────────────────────────────────────────────────────────
bool parseNearbyInfo(const QByteArray &data, NearbyInfoData &out);
bool parseTetheringSource(const QByteArray &data, TetheringSourceData &out);
bool parseHandoff(const QByteArray &data, HandoffData &out);
bool parseAirDrop(const QByteArray &data, AirDropData &out);
bool parseFindMy(const QByteArray &data, FindMyData &out);

} // namespace Continuity
} // namespace LinuxIPhone
