#include <QCoreApplication>
#include <QDebug>
#include <signal.h>
#include "service/linuxiphoneservice.h"

static void signalHandler(int) {
    QCoreApplication::quit();
}

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    app.setApplicationName("LinuxIPhone");
    app.setApplicationVersion("0.1.0");
    app.setOrganizationName("LinuxIPhone");

    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);

    qInfo() << "LinuxIPhone daemon v0.1.0 starting...";

    LinuxIPhone::LinuxIPhoneService service;
    service.initialize();

    qInfo() << "LinuxIPhone daemon ready";
    return app.exec();
}
