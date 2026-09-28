#include "usb/usbdevicemanager.h"

#include <QRegularExpression>
#include <QStandardPaths>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUuid>

namespace LinuxIPhone {

UsbDeviceManager::UsbDeviceManager(QObject *parent) : QObject(parent) {
    m_timer.setInterval(15000);
    connect(&m_timer, &QTimer::timeout, this, &UsbDeviceManager::probe);
    m_timeout.setInterval(7000);
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        m_timedOut = true;
        m_process.kill(); // Only our own USB helper process, never a system service.
    });
    connect(&m_process, &QProcess::finished, this, &UsbDeviceManager::onFinished);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        m_timeout.stop();
        m_phase = Phase::Idle;
        setState({}, false, QStringLiteral("Не удалось запустить USB-инструмент"));
    });
    connect(&m_backupProcess, &QProcess::finished, this,
            [this](int code, QProcess::ExitStatus exitStatus) {
        m_backupStatus = exitStatus == QProcess::NormalExit && code == 0
            ? QStringLiteral("Резервная копия завершена")
            : QStringLiteral("Ошибка резервного копирования; неполные данные сохранены");
        emit stateChanged();
        probe();
    });
    // idevicebackup2 can produce lots of file names and progress output.
    // Drain it without keeping sensitive paths or contents in memory/logs.
    connect(&m_backupProcess, &QProcess::readyReadStandardOutput, this,
            [this] { m_backupProcess.readAllStandardOutput(); });
    connect(&m_backupProcess, &QProcess::readyReadStandardError, this,
            [this] { m_backupProcess.readAllStandardError(); });
    connect(&m_backupProcess, &QProcess::errorOccurred, this,
            [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            m_backupStatus = QStringLiteral("Не удалось запустить idevicebackup2");
            emit stateChanged();
        }
    });
    m_status = QStringLiteral("Проверка USB не начата");
}

void UsbDeviceManager::start() {
    m_timer.start();
    probe();
}

void UsbDeviceManager::setState(const QString &udid, bool trusted, const QString &status) {
    if (m_udid == udid && m_trusted == trusted && m_status == status) return;
    m_udid = udid;
    m_trusted = trusted;
    m_status = status;
    emit stateChanged();
}

void UsbDeviceManager::probe() {
    if (backupInProgress() || m_phase != Phase::Idle || m_process.state() != QProcess::NotRunning) return;
    const QString tool = QStandardPaths::findExecutable(QStringLiteral("idevice_id"));
    if (tool.isEmpty()) {
        setState({}, false, QStringLiteral("Для USB нужен libimobiledevice"));
        return;
    }
    m_phase = Phase::Listing;
    run(tool, {QStringLiteral("--list")});
}

QString UsbDeviceManager::startBackup() {
    if (!trusted() || !connected() || backupInProgress()) return {};
    const QString tool = QStandardPaths::findExecutable(QStringLiteral("idevicebackup2"));
    if (tool.isEmpty()) {
        m_backupStatus = QStringLiteral("Не установлен idevicebackup2");
        emit stateChanged();
        return {};
    }
    // Each run gets a new private directory; never overwrite or delete an
    // existing backup. The daemon's umask is 0077 (see main.cpp).
    const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (documents.isEmpty() || !QDir::isAbsolutePath(documents)) return {};
    const QString base = documents + QStringLiteral("/LinuxIPhone/Backups");
    const QFileInfo oldBase(base);
    const bool baseExisted = oldBase.exists();
    if (oldBase.isSymLink()) {
        m_backupStatus = QStringLiteral("Каталог резервных копий не должен быть символьной ссылкой");
        emit stateChanged();
        return {};
    }
    if (!QDir().mkpath(base)) {
        m_backupStatus = QStringLiteral("Не удалось создать каталог резервных копий");
        emit stateChanged();
        return {};
    }
    if (!baseExisted) QFile::setPermissions(base, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    constexpr auto unsafePermissions = QFile::ReadGroup | QFile::WriteGroup | QFile::ExeGroup
        | QFile::ReadOther | QFile::WriteOther | QFile::ExeOther;
    if (QFileInfo(base).permissions() & unsafePermissions) {
        m_backupStatus = QStringLiteral("Каталог резервных копий доступен другим пользователям");
        emit stateChanged();
        return {};
    }
    const QString path = base + QLatin1Char('/')
        + QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss"))
        + QLatin1Char('-') + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    if (!QDir().mkdir(path)
        || !QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)) {
        m_backupStatus = QStringLiteral("Не удалось создать приватный каталог резервной копии");
        emit stateChanged();
        return {};
    }
    m_backupPath = path;
    m_backupStatus = QStringLiteral("Создание резервной копии…");
    m_backupProcess.setProgram(tool);
    m_backupProcess.setArguments({QStringLiteral("--udid"), m_udid,
                                  QStringLiteral("backup"), path});
    m_backupProcess.start();
    emit stateChanged();
    return path;
}

void UsbDeviceManager::run(const QString &program, const QStringList &arguments) {
    m_timedOut = false;
    m_process.setProgram(program);
    m_process.setArguments(arguments);
    m_timeout.start();
    m_process.start();
}

void UsbDeviceManager::onFinished(int code, QProcess::ExitStatus exitStatus) {
    m_timeout.stop();
    if (m_timedOut) {
        m_phase = Phase::Idle;
        setState({}, false, QStringLiteral("Проверка USB превысила время ожидания"));
        return;
    }
    const Phase phase = m_phase;
    m_phase = Phase::Idle;
    if (phase == Phase::Validating) {
        const bool trusted = exitStatus == QProcess::NormalExit && code == 0;
        setState(m_udid, trusted, trusted
            ? QStringLiteral("USB: iPhone подключён и доверен")
            : QStringLiteral("USB: разблокируйте iPhone и подтвердите доверие"));
        return;
    }
    if (phase != Phase::Listing) return;
    if (exitStatus != QProcess::NormalExit || code != 0) {
        setState({}, false, QStringLiteral("Служба USB недоступна (usbmuxd)"));
        return;
    }
    // idevice_id lists identifiers one per line. Validate before using one
    // as the argument of a second process; never put it in a shell command.
    const QStringList ids = QString::fromUtf8(m_process.readAllStandardOutput())
                                .split('\n', Qt::SkipEmptyParts);
    static const QRegularExpression validId(QStringLiteral("^[A-Fa-f0-9-]{16,64}$"));
    QString udid;
    for (const auto &id : ids)
        if (validId.match(id.trimmed()).hasMatch()) { udid = id.trimmed(); break; }
    if (udid.isEmpty()) {
        setState({}, false, QStringLiteral("iPhone по USB не подключён"));
        return;
    }
    const QString pairTool = QStandardPaths::findExecutable(QStringLiteral("idevicepair"));
    if (pairTool.isEmpty()) {
        setState(udid, false, QStringLiteral("iPhone найден; установите idevicepair для проверки доверия"));
        return;
    }
    // The identity is updated before validate's asynchronous completion.
    setState(udid, false, QStringLiteral("USB: проверка доверия"));
    m_phase = Phase::Validating;
    run(pairTool, {QStringLiteral("--udid"), udid, QStringLiteral("validate")});
}

} // namespace LinuxIPhone
