#pragma once

#include <QByteArray>
#include "models/notification.h"

namespace LinuxIPhone::AncsProtocol {

QByteArray attributesCommand(uint32_t uid);

// A response has no length prefix. Incomplete fragments are not errors; only
// seven ordered attribute tuples complete the request.
bool decodeAttributes(const QByteArray &data, uint32_t uid, Notification &notification,
                      bool &complete);

} // namespace LinuxIPhone::AncsProtocol
