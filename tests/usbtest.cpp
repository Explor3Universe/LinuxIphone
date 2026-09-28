#include <QtTest>
#include <QFile>
#include <QTemporaryDir>
#include "usb/usbdevicemanager.h"

using namespace LinuxIPhone;

class UsbTest : public QObject {
    Q_OBJECT
private slots:
    void readOnlyProbe() {
        QTemporaryDir temporary;
        QVERIFY(temporary.isValid());
        auto script = [&temporary](const QString &name, const QByteArray &content) {
            QFile file(temporary.filePath(name));
            if (!file.open(QIODevice::WriteOnly)) return false;
            if (file.write("#!/bin/sh\n" + content) < 0) return false;
            file.close();
            return file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        };
        QVERIFY(script("idevice_id", "printf '0123456789abcdef\\n'\n"));
        QVERIFY(script("idevicepair", "test \"$1\" = --udid && test \"$3\" = validate\n"));

        const QByteArray previousPath = qgetenv("PATH");
        qputenv("PATH", QFile::encodeName(temporary.path()) + ':' + previousPath);
        {
            UsbDeviceManager manager;
            QSignalSpy spy(&manager, &UsbDeviceManager::stateChanged);
            manager.start();
            QTRY_VERIFY_WITH_TIMEOUT(manager.trusted(), 5000);
            QVERIFY(manager.connected());
            QVERIFY(!manager.backupInProgress());
            QVERIFY(spy.size() >= 1);
        }
        qputenv("PATH", previousPath);
    }
};

QTEST_GUILESS_MAIN(UsbTest)
#include "usbtest.moc"
