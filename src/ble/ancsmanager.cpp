#include "ble/ancsmanager.h"
#include <QDebug>
#include <QLowEnergyDescriptor>
#include <QtEndian>

namespace LinuxIPhone {

const QBluetoothUuid AncsManager::ANCS_SERVICE_UUID(
    QUuid("7905F431-B5CE-4E99-A40F-4B1E122D00D0"));
const QBluetoothUuid AncsManager::NOTIFICATION_SOURCE_UUID(
    QUuid("9FBF120D-6301-42D9-8C58-25E699A21DBD"));
const QBluetoothUuid AncsManager::CONTROL_POINT_UUID(
    QUuid("69D1D8F3-45E1-49A8-9821-9BBDFDAAD9D9"));
const QBluetoothUuid AncsManager::DATA_SOURCE_UUID(
    QUuid("22EAC6E9-24D6-4BB5-BE44-B36ACE7C7BFB"));

AncsManager::AncsManager(QObject *parent)
    : QObject(parent)
{
    m_statusText = QStringLiteral("ANCS ожидает подключения iPhone");

    m_fragmentTimer = new QTimer(this);
    m_fragmentTimer->setSingleShot(true);
    m_fragmentTimer->setInterval(5000);
    connect(m_fragmentTimer, &QTimer::timeout, this, [this]() {
        qWarning() << "[ANCS] Fragment assembly timed out, discarding buffer";
        m_dataBuffer.clear();
    });

    m_retryTimer = new QTimer(this);
    m_retryTimer->setSingleShot(true);
    connect(m_retryTimer, &QTimer::timeout, this, [this]() {
        if (!m_controller
            || m_controller->state() != QLowEnergyController::ControllerState::ConnectedState) {
            return;
        }
        qInfo() << "[ANCS] Retrying service discovery (" << m_retryAttempt
                << "/" << MAX_DISCOVERY_RETRIES << ")";
        discoverAncs();
    });
}

void AncsManager::setController(QLowEnergyController *controller) {
    // Disconnect signals from old controller to prevent stale callbacks
    if (m_controller) {
        disconnect(m_controller, nullptr, this, nullptr);
    }

    // Clean up stale state from previous connection
    m_retryTimer->stop();
    m_retryAttempt = 0;
    m_dataBuffer.clear();
    m_pendingNotifications.clear();
    m_fragmentTimer->stop();
    m_notificationSource = {};
    m_controlPoint = {};
    m_dataSource = {};
    if (m_ancsService) {
        m_ancsService->deleteLater();
        m_ancsService = nullptr;
    }
    resetDiscoveryState();

    m_controller = controller;
    if (!m_controller) {
        setStatus(QStringLiteral("ble_unavailable"),
                  QStringLiteral("BLE-сессия для уведомлений недоступна"));
        return;
    }

    connect(m_controller, &QLowEnergyController::serviceDiscovered,
            this, &AncsManager::onServiceDiscovered);
    connect(m_controller, &QLowEnergyController::discoveryFinished,
            this, &AncsManager::onDiscoveryFinished);

    setStatus(QStringLiteral("idle"),
              QStringLiteral("ANCS ожидает публикации сервисов iPhone"));
}

void AncsManager::discoverAncs() {
    if (!m_controller) {
        markBleUnavailable();
        return;
    }
    resetDiscoveryState();
    setStatus(QStringLiteral("discovering"),
              QStringLiteral("Поиск сервиса уведомлений iPhone"));
    m_controller->discoverServices();
}

void AncsManager::markBleUnavailable(const QString &detail) {
    m_retryTimer->stop();
    const QString text = detail.isEmpty()
        ? QStringLiteral("BLE-сессия для уведомлений недоступна")
        : detail;
    setStatus(QStringLiteral("ble_unavailable"), text);
}

void AncsManager::onServiceDiscovered(const QBluetoothUuid &uuid) {
    m_sawAnyService = true;
    if (uuid != ANCS_SERVICE_UUID) return;

    m_sawAncsService = true;
    m_retryTimer->stop();
    qInfo() << "[ANCS] Service found";
    m_ancsService = m_controller->createServiceObject(uuid, this);
    if (!m_ancsService) {
        setStatus(QStringLiteral("characteristics_missing"),
                  QStringLiteral("Не удалось создать объект сервиса ANCS"),
                  {},
                  true);
        return;
    }

    setStatus(QStringLiteral("discovering"),
              QStringLiteral("ANCS найден, читаю характеристики"));

    connect(m_ancsService, &QLowEnergyService::stateChanged,
            this, &AncsManager::onServiceStateChanged);
    connect(m_ancsService, &QLowEnergyService::characteristicChanged,
            this, [this](const QLowEnergyCharacteristic &ch, const QByteArray &value) {
        if (ch.uuid() == NOTIFICATION_SOURCE_UUID)
            onNotificationSourceChanged(ch, value);
        else if (ch.uuid() == DATA_SOURCE_UUID)
            onDataSourceChanged(ch, value);
    });

    m_ancsService->discoverDetails();
}

void AncsManager::onDiscoveryFinished() {
    if (!m_sawAncsService) {
        if (m_sawAnyService) {
            setStatus(
                QStringLiteral("auth_required_suspected"),
                QStringLiteral("iPhone не открыл доступ к уведомлениям по Bluetooth"),
                QStringLiteral("На iPhone откройте: Настройки → Bluetooth → этот компьютер → "
                               "включите «Показывать уведомления». Если пункта нет или не "
                               "помогло, удалите пару и сопрягите iPhone заново."),
                true);
        } else {
            setStatus(
                QStringLiteral("not_exposed"),
                QStringLiteral("ANCS не найден в текущей BLE-сессии"),
                QStringLiteral("Подождите несколько секунд и повторите подключение. Если "
                               "уведомления не появляются, перепривяжите iPhone к компьютеру."),
                true);
        }
        scheduleRediscovery();
    }
}

void AncsManager::onServiceStateChanged(QLowEnergyService::ServiceState state) {
    if (state != QLowEnergyService::RemoteServiceDiscovered) return;

    qInfo() << "[ANCS] Service details discovered";

    m_notificationSource = m_ancsService->characteristic(NOTIFICATION_SOURCE_UUID);
    m_controlPoint = m_ancsService->characteristic(CONTROL_POINT_UUID);
    m_dataSource = m_ancsService->characteristic(DATA_SOURCE_UUID);

    if (!m_notificationSource.isValid() || !m_controlPoint.isValid() || !m_dataSource.isValid()) {
        setStatus(
            QStringLiteral("characteristics_missing"),
            QStringLiteral("Сервис ANCS найден, но его характеристики недоступны"),
            QStringLiteral("Снимите и заново создайте пару Bluetooth на iPhone, затем "
                           "разрешите показ уведомлений для этого компьютера."),
            true);
        scheduleRediscovery();
        return;
    }

    // Subscribe to Data Source first (Apple requirement)
    subscribeToCharacteristic(m_dataSource);
    // Then Notification Source
    subscribeToCharacteristic(m_notificationSource);

    qInfo() << "[ANCS] Subscribed to notifications";
    m_retryTimer->stop();
    m_retryAttempt = 0;
    setStatus(QStringLiteral("ready"),
              QStringLiteral("Уведомления iPhone доступны"));
    emit ancsReady();
}

void AncsManager::subscribeToCharacteristic(const QLowEnergyCharacteristic &ch) {
    auto cccd = ch.descriptor(QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration);
    if (cccd.isValid()) {
        m_ancsService->writeDescriptor(cccd, QLowEnergyCharacteristic::CCCDEnableNotification);
    }
}

void AncsManager::onNotificationSourceChanged(const QLowEnergyCharacteristic &, const QByteArray &data) {
    parseNotificationSource(data);
}

void AncsManager::onDataSourceChanged(const QLowEnergyCharacteristic &, const QByteArray &data) {
    parseDataSource(data);
}

void AncsManager::parseNotificationSource(const QByteArray &data) {
    if (data.size() < 8) return;

    auto eventId    = static_cast<NotificationEvent>(static_cast<uint8_t>(data[0]));
    auto flags      = static_cast<uint8_t>(data[1]);
    auto categoryId = static_cast<NotificationCategory>(static_cast<uint8_t>(data[2]));
    auto catCount   = static_cast<uint8_t>(data[3]);
    uint32_t uid    = qFromLittleEndian<uint32_t>(data.constData() + 4);

    if (eventId == NotificationEvent::Removed) {
        m_pendingNotifications.remove(uid);
        emit notificationRemoved(uid);
        return;
    }

    Notification notif;
    notif.uid = uid;
    notif.event = eventId;
    notif.category = categoryId;
    notif.categoryCount = catCount;
    notif.flags.silent = flags & 0x01;
    notif.flags.important = flags & 0x02;
    notif.flags.preExisting = flags & 0x04;
    notif.flags.positiveAction = flags & 0x08;
    notif.flags.negativeAction = flags & 0x10;

    if (notif.flags.preExisting) {
        return; // Don't fetch attributes for old notifications
    }

    m_pendingNotifications[uid] = notif;
    requestNotificationAttributes(uid);
}

void AncsManager::requestNotificationAttributes(uint32_t uid) {
    if (!m_controlPoint.isValid() || !m_ancsService) return;

    QByteArray cmd;
    cmd.append(static_cast<char>(0x00)); // GetNotificationAttributes

    // UID (little-endian)
    uint32_t uidLE = qToLittleEndian(uid);
    cmd.append(reinterpret_cast<const char*>(&uidLE), 4);

    // Request attributes with max lengths
    // AppIdentifier (no max length)
    cmd.append(static_cast<char>(0x00));

    // Title (max 255)
    cmd.append(static_cast<char>(0x01));
    cmd.append(static_cast<char>(0xFF));
    cmd.append(static_cast<char>(0x00));

    // Subtitle (max 255)
    cmd.append(static_cast<char>(0x02));
    cmd.append(static_cast<char>(0xFF));
    cmd.append(static_cast<char>(0x00));

    // Message (max 255)
    cmd.append(static_cast<char>(0x03));
    cmd.append(static_cast<char>(0xFF));
    cmd.append(static_cast<char>(0x00));

    // Date
    cmd.append(static_cast<char>(0x05));

    // PositiveActionLabel (max 64)
    cmd.append(static_cast<char>(0x06));
    cmd.append(static_cast<char>(0x40));
    cmd.append(static_cast<char>(0x00));

    // NegativeActionLabel (max 64)
    cmd.append(static_cast<char>(0x07));
    cmd.append(static_cast<char>(0x40));
    cmd.append(static_cast<char>(0x00));

    m_ancsService->writeCharacteristic(m_controlPoint, cmd);
}

void AncsManager::parseDataSource(const QByteArray &data) {
    m_fragmentTimer->start();
    m_dataBuffer.append(data);
    processFragmentedResponse();
}

void AncsManager::processFragmentedResponse() {
    if (m_dataBuffer.size() < 5) return;

    int pos = 0;
    uint8_t cmdId = static_cast<uint8_t>(m_dataBuffer[pos++]);
    if (cmdId != 0x00) { // GetNotificationAttributes response
        m_dataBuffer.clear();
        return;
    }

    uint32_t uid = qFromLittleEndian<uint32_t>(m_dataBuffer.constData() + pos);
    pos += 4;

    if (!m_pendingNotifications.contains(uid)) {
        m_dataBuffer.clear();
        return;
    }

    auto &notif = m_pendingNotifications[uid];

    // Parse TLV attributes
    while (pos < m_dataBuffer.size()) {
        if (pos + 3 > m_dataBuffer.size()) return; // Need more data (fragmented)

        uint8_t attrId = static_cast<uint8_t>(m_dataBuffer[pos++]);
        uint16_t attrLen = qFromLittleEndian<uint16_t>(m_dataBuffer.constData() + pos);
        pos += 2;

        if (pos + attrLen > m_dataBuffer.size()) return; // Fragmented, wait for more

        QString value = QString::fromUtf8(m_dataBuffer.mid(pos, attrLen));
        pos += attrLen;

        switch (attrId) {
        case 0: notif.appIdentifier = value; break;
        case 1: notif.title = value; break;
        case 2: notif.subtitle = value; break;
        case 3: notif.message = value; break;
        case 5: notif.date = value; break;
        case 6: notif.positiveActionLabel = value; break;
        case 7: notif.negativeActionLabel = value; break;
        }
    }

    m_dataBuffer.clear();
    m_fragmentTimer->stop();
    Notification finished = notif;
    m_pendingNotifications.remove(uid);
    emit notificationReceived(finished);
}

void AncsManager::performPositiveAction(uint32_t uid) {
    if (!m_controlPoint.isValid() || !m_ancsService) return;

    QByteArray cmd;
    cmd.append(static_cast<char>(0x02)); // PerformNotificationAction
    uint32_t uidLE = qToLittleEndian(uid);
    cmd.append(reinterpret_cast<const char*>(&uidLE), 4);
    cmd.append(static_cast<char>(0x00)); // ActionIDPositive

    m_ancsService->writeCharacteristic(m_controlPoint, cmd);
}

void AncsManager::performNegativeAction(uint32_t uid) {
    if (!m_controlPoint.isValid() || !m_ancsService) return;

    QByteArray cmd;
    cmd.append(static_cast<char>(0x02)); // PerformNotificationAction
    uint32_t uidLE = qToLittleEndian(uid);
    cmd.append(reinterpret_cast<const char*>(&uidLE), 4);
    cmd.append(static_cast<char>(0x01)); // ActionIDNegative

    m_ancsService->writeCharacteristic(m_controlPoint, cmd);
}

void AncsManager::resetDiscoveryState() {
    m_sawAncsService = false;
    m_sawAnyService = false;
}

void AncsManager::setStatus(const QString &code, const QString &text,
                            const QString &guidance, bool emitError) {
    const bool changed = m_statusCode != code
        || m_statusText != text
        || m_guidance != guidance;

    m_statusCode = code;
    m_statusText = text;
    m_guidance = guidance;

    if (!changed) {
        return;
    }

    emit statusChanged();
    if (emitError) {
        emit ancsError(guidance.isEmpty() ? text : guidance);
    }
}

void AncsManager::scheduleRediscovery() {
    if (!m_controller
        || m_controller->state() != QLowEnergyController::ControllerState::ConnectedState
        || m_retryAttempt >= MAX_DISCOVERY_RETRIES) {
        return;
    }

    ++m_retryAttempt;
    const int delayMs = 3000 * m_retryAttempt;
    qInfo() << "[ANCS] Scheduling rediscovery in" << delayMs << "ms";
    m_retryTimer->start(delayMs);
}

} // namespace LinuxIPhone
