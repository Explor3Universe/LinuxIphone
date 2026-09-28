#pragma once

#include <QObject>
#include <QProcess>
#include <QTimer>

namespace LinuxIPhone {

// Read-only USB detection. Pairing/trust is always performed by the user;
// this class never modifies the phone or its pair records.
class UsbDeviceManager : public QObject {
    Q_OBJECT
public:
    explicit UsbDeviceManager(QObject *parent = nullptr);
    void start();
    bool connected() const { return !m_udid.isEmpty(); }
    bool trusted() const { return m_trusted; }
    QString status() const { return m_status; }
    bool backupInProgress() const { return m_backupProcess.state() != QProcess::NotRunning; }
    QString backupStatus() const { return m_backupStatus; }
    QString backupPath() const { return m_backupPath; }
    QString startBackup();

signals:
    void stateChanged();

private:
    void probe();
    void onFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void run(const QString &program, const QStringList &arguments);
    void setState(const QString &udid, bool trusted, const QString &status);

    enum class Phase { Idle, Listing, Validating };

    QTimer m_timer;
    QTimer m_timeout;
    QProcess m_process;
    QProcess m_backupProcess;
    Phase m_phase = Phase::Idle;
    bool m_timedOut = false;
    QString m_udid;
    QString m_status;
    QString m_backupStatus;
    QString m_backupPath;
    bool m_trusted = false;
};

} // namespace LinuxIPhone
