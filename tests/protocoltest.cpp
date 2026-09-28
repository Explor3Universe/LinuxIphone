#include <QtTest>
#include "ble/ancsprotocol.h"
#include "ble/continuityparser.h"

using namespace LinuxIPhone;

class ProtocolTest : public QObject {
    Q_OBJECT
private slots:
    void commandHasOnlySpecifiedLengths() {
        QCOMPARE(AncsProtocol::attributesCommand(0x12345678),
                 QByteArray::fromHex("00785634120001ff0002ff0003ff00050607"));
    }

    void fragmentedAttributes() {
        QByteArray response = QByteArray::fromHex("0078563412");
        auto add = [&response](char id, const QByteArray &value) {
            response.append(id);
            response.append(char(value.size() & 0xff));
            response.append(char(value.size() >> 8));
            response.append(value);
        };
        add(0, "com.example.app");
        add(1, QString::fromUtf8("Звонок > домой").toUtf8());
        add(2, {});
        add(3, "Hello");
        add(5, "20260928T120000");
        add(6, "Answer");
        add(7, "Decline");

        Notification notification;
        bool complete = false;
        for (int size = 0; size < response.size(); ++size) {
            Notification partial = notification;
            QVERIFY(AncsProtocol::decodeAttributes(response.left(size), 0x12345678,
                                                   partial, complete));
            QVERIFY(!complete);
            QVERIFY(partial.title.isEmpty());
        }
        QVERIFY(AncsProtocol::decodeAttributes(response, 0x12345678, notification, complete));
        QVERIFY(complete);
        QCOMPARE(notification.title, QString::fromUtf8("Звонок > домой"));
        QCOMPARE(notification.positiveActionLabel, QStringLiteral("Answer"));
        QCOMPARE(notification.negativeActionLabel, QStringLiteral("Decline"));

        auto invalid = response;
        invalid[5] = char(7);
        QVERIFY(!AncsProtocol::decodeAttributes(invalid, 0x12345678, notification, complete));
        QVERIFY(!AncsProtocol::decodeAttributes(response, 0x12345679, notification, complete));
        QVERIFY(!AncsProtocol::decodeAttributes(response + char(0), 0x12345678,
                                                notification, complete));
    }

    void rejectsTruncatedAdvertisement() {
        Continuity::NearbyInfoData info;
        QVERIFY(!Continuity::parseNearbyInfo(QByteArray::fromHex("10060304"), info));
        QVERIFY(Continuity::parseNearbyInfo(QByteArray::fromHex("10020304"), info));
        QVERIFY(info.wifiEnabled);
        Continuity::FindMyData findMy;
        QVERIFY(!Continuity::parseFindMy(QByteArray::fromHex("1201"), findMy));
    }
};

QTEST_GUILESS_MAIN(ProtocolTest)
#include "protocoltest.moc"
