#include "ble/ancsprotocol.h"
#include <QtEndian>

namespace LinuxIPhone::AncsProtocol {

QByteArray attributesCommand(uint32_t uid) {
    QByteArray cmd;
    cmd.append(char(0));
    const uint32_t littleEndian = qToLittleEndian(uid);
    cmd.append(reinterpret_cast<const char *>(&littleEndian), sizeof(littleEndian));
    cmd.append(char(0)); // AppIdentifier
    for (uint8_t id : {uint8_t(1), uint8_t(2), uint8_t(3)}) {
        cmd.append(char(id));
        cmd.append(char(0xFF));
        cmd.append(char(0));
    }
    cmd.append(char(5)); // Date
    cmd.append(char(6)); // PositiveActionLabel (no max-length parameter)
    cmd.append(char(7)); // NegativeActionLabel (no max-length parameter)
    return cmd;
}

bool decodeAttributes(const QByteArray &data, uint32_t uid, Notification &notification,
                      bool &complete) {
    complete = false;
    if (data.size() < 5) return true;
    if (static_cast<uint8_t>(data[0]) != 0
        || qFromLittleEndian<uint32_t>(data.constData() + 1) != uid) return false;

    Notification result = notification;
    int pos = 5;
    constexpr uint8_t attributes[] = {0, 1, 2, 3, 5, 6, 7};
    for (uint8_t expected : attributes) {
        if (data.size() - pos < 3) return true;
        if (static_cast<uint8_t>(data[pos++]) != expected) return false;
        const uint16_t length = qFromLittleEndian<uint16_t>(data.constData() + pos);
        pos += 2;
        if (length > data.size() - pos) return true;
        const QString value = QString::fromUtf8(data.constData() + pos, length);
        pos += length;
        switch (expected) {
        case 0: result.appIdentifier = value; break;
        case 1: result.title = value; break;
        case 2: result.subtitle = value; break;
        case 3: result.message = value; break;
        case 5: result.date = value; break;
        case 6: result.positiveActionLabel = value; break;
        case 7: result.negativeActionLabel = value; break;
        }
    }
    if (pos != data.size()) return false;
    notification = result;
    complete = true;
    return true;
}

} // namespace LinuxIPhone::AncsProtocol
