#include "ble/continuityparser.h"

namespace LinuxIPhone {
namespace Continuity {

namespace {
bool validHeader(const QByteArray &data, uint8_t type, int minimumBytes) {
    return data.size() >= minimumBytes
        && static_cast<uint8_t>(data[0]) == type
        && static_cast<uint8_t>(data[1]) <= data.size() - 2;
}
}

QString NearbyInfoData::activityString() const
{
    switch (activity) {
    case Idle:              return QStringLiteral("Idle");
    case AudioPlaying:      return QStringLiteral("Audio Playing");
    case ScreenOn:          return QStringLiteral("Screen On");
    case VideoPlaying:      return QStringLiteral("Video Playing");
    case WatchUnlocked:     return QStringLiteral("Watch Unlocked");
    case RecentInteraction: return QStringLiteral("Recent Interaction");
    case Driving:           return QStringLiteral("Driving");
    case PhoneCall:         return QStringLiteral("Phone Call");
    default:                return QStringLiteral("Unknown");
    }
}

QString TetheringSourceData::networkString() const
{
    switch (networkType) {
    case OneXRTT: return QStringLiteral("1xRTT");
    case GPRS:    return QStringLiteral("GPRS");
    case EDGE:    return QStringLiteral("EDGE");
    case ThreeG:  return QStringLiteral("3G");
    case LTE:     return QStringLiteral("4G/LTE");
    default:      return QStringLiteral("Unknown");
    }
}

bool parseNearbyInfo(const QByteArray &data, NearbyInfoData &out)
{
    // [type=0x10] [len] [statusFlags] [dataFlags] [authTag...]
    if (!validHeader(data, NearbyInfo, 4)) return false;

    uint8_t status = static_cast<uint8_t>(data[2]);
    uint8_t flags  = static_cast<uint8_t>(data[3]);

    out.rawStatus = status;
    out.rawFlags = flags;
    out.activity = static_cast<NearbyInfoData::Activity>(status & 0x0F);
    out.airpodsConnected  = (flags & 0x01) != 0;
    out.wifiEnabled       = (flags & 0x04) != 0;
    out.watchLocked       = (flags & 0x20) != 0;
    out.autoUnlockEnabled = (flags & 0x80) != 0;

    return true;
}

bool parseTetheringSource(const QByteArray &data, TetheringSourceData &out)
{
    // [type=0x0E] [len=0x06] [battery] [netType] [signal] [unk] [unk]
    if (!validHeader(data, TetheringSource, 5)) return false;

    out.batteryLevel = static_cast<uint8_t>(data[2]);
    out.networkType  = static_cast<TetheringSourceData::NetworkType>(static_cast<uint8_t>(data[3]));
    out.signalBars   = static_cast<uint8_t>(data[4]);

    return true;
}

bool parseHandoff(const QByteArray &data, HandoffData &out)
{
    // [type=0x0C] [len=0x0E] [version] [clipStatus] [seqHi] [seqLo] ...
    if (!validHeader(data, Handoff, 6)) return false;

    out.version = static_cast<uint8_t>(data[2]);
    out.clipboardActive = (static_cast<uint8_t>(data[3]) == 0x08);
    out.sequenceNumber = static_cast<uint16_t>(
        (static_cast<uint8_t>(data[4]) << 8) | static_cast<uint8_t>(data[5]));

    return true;
}

bool parseAirDrop(const QByteArray &data, AirDropData &out)
{
    // [type=0x05] [len=0x12] [zeros 8] [version] [hashes...]
    if (!validHeader(data, AirDrop, 20)) return false;

    out.appleIdHash = data.mid(11, 2);
    out.phoneHash   = data.mid(13, 2);
    out.emailHash   = data.mid(15, 2);
    out.email2Hash  = data.mid(17, 2);

    return true;
}

bool parseFindMy(const QByteArray &data, FindMyData &out)
{
    // [type=0x12] [len=0x19] [status] [publicKey 22] [keyBits] [hint]
    if (!validHeader(data, FindMy, 27)) return false;

    uint8_t status = static_cast<uint8_t>(data[2]);
    out.ownerConnected = (status & 0x04) != 0;
    out.batteryState   = (status >> 6) & 0x03;
    out.publicKey      = data.mid(3, 22);
    out.hint           = static_cast<uint8_t>(data[26]);

    return true;
}

} // namespace Continuity
} // namespace LinuxIPhone
