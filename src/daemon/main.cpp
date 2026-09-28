#include <QCoreApplication>
#include <QDebug>
#include <QSocketNotifier>
#include <signal.h>
#include <sys/signalfd.h>
#include <sys/stat.h>
#include <unistd.h>
#include <memory>
#include "service/linuxiphoneservice.h"

int main(int argc, char *argv[]) {
    // Child processes that create iPhone backups must not leave data readable
    // by other local users, even when the directory is private.
    umask(0077);
    // Calling Qt from a POSIX signal handler is unsafe. Consume shutdown
    // signals on the event loop so Bluetooth and D-Bus resources can close.
    sigset_t signalMask;
    sigemptyset(&signalMask);
    sigaddset(&signalMask, SIGINT);
    sigaddset(&signalMask, SIGTERM);
    const bool signalsBlocked = sigprocmask(SIG_BLOCK, &signalMask, nullptr) == 0;
    const int signalFd = signalsBlocked ? signalfd(-1, &signalMask, SFD_NONBLOCK | SFD_CLOEXEC) : -1;
    if (signalsBlocked && signalFd < 0) sigprocmask(SIG_UNBLOCK, &signalMask, nullptr);

    QCoreApplication app(argc, argv);
    app.setApplicationName("LinuxIPhone");
    app.setApplicationVersion("0.2.0");
    app.setOrganizationName("LinuxIPhone");

    std::unique_ptr<QSocketNotifier> notifier;
    if (signalFd >= 0) {
        notifier = std::make_unique<QSocketNotifier>(signalFd, QSocketNotifier::Read);
        QObject::connect(notifier.get(), &QSocketNotifier::activated, &app, [&app, signalFd] {
            signalfd_siginfo info;
            (void)read(signalFd, &info, sizeof(info));
            app.quit();
        });
    } else {
        qWarning() << "Could not install orderly shutdown signal handling";
    }

    qInfo() << "LinuxIPhone daemon v0.2.0 starting...";

    LinuxIPhone::LinuxIPhoneService service;
    if (!service.initialize()) {
        notifier.reset();
        if (signalFd >= 0) close(signalFd);
        return 1;
    }

    qInfo() << "LinuxIPhone daemon ready";
    const int result = app.exec();
    notifier.reset();
    if (signalFd >= 0) close(signalFd);
    return result;
}
