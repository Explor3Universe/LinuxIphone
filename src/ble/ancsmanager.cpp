#include "ble/ancsmanager.h"
#include "ble/ancsprotocol.h"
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
        qWarning() << "[ANCS] Attribute response timed out";
        finishNotificationRequest(false);
    });

    m_setupTimer = new QTimer(this);
    m_setupTimer->setSingleShot(true);
    m_setupTimer->setInterval(10000);
    connect(m_setupTimer, &QTimer::timeout, this, [this] {
        setStatus(QStringLiteral("subscription_failed"),
                  QStringLiteral("iPhone не подтвердил подписку ANCS"),
                  QStringLiteral("Проверьте разрешение уведомлений у Bluetooth-пары"), true);
        scheduleRediscovery();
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
    if (m_controller && m_controller != controller) emit sessionEnded();
    // Disconnect signals from old controller to prevent stale callbacks
    if (m_controller) {
        disconnect(m_controller, nullptr, this, nullptr);
    }

    // Clean up stale state from previous connection
    m_retryTimer->stop();
    m_setupTimer->stop();
    m_retryAttempt = 0;
    m_dataBuffer.clear();
    m_pendingNotifications.clear();
    m_requestQueue.clear();
    m_requestActive = false;
    m_dataSourceSubscribed = false;
    m_notificationSourceSubscribed = false;
    m_fragmentTimer->stop();
    m_notificationSource = {};
    m_controlPoint = {};
    m_dataSource = {};
    if (m_ancsService) {
        m_ancsService->disconnect(this);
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
    if (m_statusCode == QStringLiteral("ready")) emit sessionEnded();
    m_setupTimer->stop();
    m_fragmentTimer->stop();
    m_requestQueue.clear();
    m_pendingNotifications.clear();
    m_dataBuffer.clear();
    m_requestActive = false;
    if (m_ancsService) {
        m_ancsService->disconnect(this);
        m_ancsService->deleteLater();
        m_ancsService = nullptr;
    }
    m_dataSourceSubscribed = false;
    m_notificationSourceSubscribed = false;
    resetDiscoveryState();
    setStatus(QStringLiteral("discovering"),
              QStringLiteral("Поиск сервиса уведомлений iPhone"));
    m_controller->discoverServices();
}

void AncsManager::markBleUnavailable(const QString &detail) {
    if (m_statusCode == QStringLiteral("ready")) emit sessionEnded();
    m_retryTimer->stop();
    m_setupTimer->stop();
    m_fragmentTimer->stop();
    m_requestQueue.clear();
    m_pendingNotifications.clear();
    m_dataBuffer.clear();
    m_requestActive = false;
    m_dataSourceSubscribed = false;
    m_notificationSourceSubscribed = false;
    const QString text = detail.isEmpty()
        ? QStringLiteral("BLE-сессия для уведомлений недоступна")
        : detail;
    setStatus(QStringLiteral("ble_unavailable"), text);
}

void AncsManager::onServiceDiscovered(const QBluetoothUuid &uuid) {
    if (!m_controller) return;
    m_sawAnyService = true;
    if (uuid != ANCS_SERVICE_UUID) return;
    if (m_ancsService) return;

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
    connect(m_ancsService, &QLowEnergyService::descriptorWritten, this,
            [this](const QLowEnergyDescriptor &descriptor, const QByteArray &value) {
        if (value != QLowEnergyCharacteristic::CCCDEnableNotification) return;
        if (descriptor == m_dataSource.descriptor(
                QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration)) {
            m_dataSourceSubscribed = true;
            subscribeToCharacteristic(m_notificationSource);
        } else if (descriptor == m_notificationSource.descriptor(
                       QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration)) {
            m_notificationSourceSubscribed = true;
        }
        if (m_dataSourceSubscribed && m_notificationSourceSubscribed) {
            m_setupTimer->stop();
            m_retryTimer->stop();
            m_retryAttempt = 0;
            setStatus(QStringLiteral("ready"), QStringLiteral("Уведомления iPhone доступны"));
            emit ancsReady();
        }
    });
    connect(m_ancsService, &QLowEnergyService::errorOccurred, this,
            [this](QLowEnergyService::ServiceError error) {
        qWarning() << "[ANCS] GATT service error:" << error;
        setStatus(QStringLiteral("gatt_error"),
                  QStringLiteral("Ошибка доступа к сервису уведомлений"),
                  QStringLiteral("Проверьте Bluetooth-пару и разрешение уведомлений на iPhone"), true);
    });

    m_ancsService->discoverDetails();
    m_setupTimer->start();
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
    if (state != QLowEnergyService::RemoteServiceDiscovered || !m_ancsService) return;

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

    // Data Source must be subscribed before Notification Source: notifications
    // may arrive immediately after subscribing to Notification Source.
    subscribeToCharacteristic(m_dataSource);
    setStatus(QStringLiteral("discovering"), QStringLiteral("Ожидание подписки на ANCS"));
}

void AncsManager::subscribeToCharacteristic(const QLowEnergyCharacteristic &ch) {
    auto cccd = ch.descriptor(QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration);
    if (cccd.isValid()) {
        m_ancsService->writeDescriptor(cccd, QLowEnergyCharacteristic::CCCDEnableNotification);
    } else {
        setStatus(QStringLiteral("characteristics_missing"),
                  QStringLiteral("Не найдена настройка подписки ANCS"), {}, true);
    }
}

void AncsManager::onNotificationSourceChanged(const QLowEnergyCharacteristic &, const QByteArray &data) {
    parseNotificationSource(data);
}

void AncsManager::onDataSourceChanged(const QLowEnergyCharacteristic &, const QByteArray &data) {
    parseDataSource(data);
}

void AncsManager::parseNotificationSource(const QByteArray &data) {
    if (data.size() < 8 || !m_dataSourceSubscribed || !m_notificationSourceSubscribed) return;

    auto eventId    = static_cast<NotificationEvent>(static_cast<uint8_t>(data[0]));
    auto flags      = static_cast<uint8_t>(data[1]);
    auto categoryId = static_cast<NotificationCategory>(static_cast<uint8_t>(data[2]));
    auto catCount   = static_cast<uint8_t>(data[3]);
    uint32_t uid    = qFromLittleEndian<uint32_t>(data.constData() + 4);

    if (eventId == NotificationEvent::Removed) {
        m_pendingNotifications.remove(uid);
        m_requestQueue.removeAll(uid);
        emit notificationRemoved(uid);
        return;
    }

    if (eventId != NotificationEvent::Added && eventId != NotificationEvent::Modified) return;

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

    // Pre-existing notifications belong to this ANCS session too. The UI can
    // decide whether to show a desktop pop-up for them.
    if (!m_pendingNotifications.contains(uid) && m_pendingNotifications.size() >= MAX_PENDING_NOTIFICATIONS) {
        qWarning() << "[ANCS] Too many pending notifications, dropping" << uid;
        return;
    }
    m_pendingNotifications[uid] = notif;
    if (m_requestActive && m_activeUid == uid) return;
    if (!m_requestQueue.contains(uid)) m_requestQueue.enqueue(uid);
    requestNextNotification();
}

void AncsManager::requestNotificationAttributes(uint32_t uid) {
    if (!m_controlPoint.isValid() || !m_ancsService) {
        finishNotificationRequest(false);
        return;
    }

    m_ancsService->writeCharacteristic(m_controlPoint, AncsProtocol::attributesCommand(uid));
    m_fragmentTimer->start();
}

void AncsManager::parseDataSource(const QByteArray &data) {
    if (!m_requestActive || data.isEmpty()) return;
    if (m_dataBuffer.size() + data.size() > MAX_RESPONSE_BYTES) {
        qWarning() << "[ANCS] Oversized attribute response";
        finishNotificationRequest(false);
        return;
    }
    m_fragmentTimer->start();
    m_dataBuffer.append(data);
    processFragmentedResponse();
}

void AncsManager::processFragmentedResponse() {
    Notification notif = m_pendingNotifications.value(m_activeUid);
    bool complete = false;
    if (!m_pendingNotifications.contains(m_activeUid)
        || !AncsProtocol::decodeAttributes(m_dataBuffer, m_activeUid, notif, complete)) {
        finishNotificationRequest(false);
        return;
    }
    if (!complete) return;
    emit notificationReceived(notif);
    finishNotificationRequest(true);
}

void AncsManager::requestNextNotification() {
    if (m_requestActive || m_requestQueue.isEmpty()) return;
    m_activeUid = m_requestQueue.dequeue();
    m_requestActive = true;
    m_dataBuffer.clear();
    requestNotificationAttributes(m_activeUid);
}

void AncsManager::finishNotificationRequest(bool success) {
    if (!m_requestActive) return;
    if (!success) qWarning() << "[ANCS] Could not read attributes for" << m_activeUid;
    m_fragmentTimer->stop();
    m_dataBuffer.clear();
    m_pendingNotifications.remove(m_activeUid);
    m_requestActive = false;
    QTimer::singleShot(0, this, &AncsManager::requestNextNotification);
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
