// Parsers of the phone services: nmcli terse output and ModemManager JSON.
#include <QtTest>
#include "NetworkService.h"
#include "TelephonyService.h"

class PhoneServicesTest : public QObject
{
    Q_OBJECT
private slots:
    void splitTerseHandlesEscapes()
    {
        const QStringList f = NetworkService::splitTerse(
            QStringLiteral("*:My\\:Net:78:WPA2"));
        QCOMPARE(f.size(), 4);
        QCOMPARE(f.at(0), QStringLiteral("*"));
        QCOMPARE(f.at(1), QStringLiteral("My:Net"));
        QCOMPARE(f.at(2), QStringLiteral("78"));
        QCOMPARE(f.at(3), QStringLiteral("WPA2"));
    }

    void wifiListIsMergedAndSorted()
    {
        const QString text = QStringLiteral(
            " :Cafe:40:WPA2\n"
            " :Home:90:WPA2 WPA3\n"
            "*:Office:55:WPA2\n"
            " :Cafe:70:WPA2\n"          // duplicate, stronger
            " ::30:WPA2\n"              // hidden network, skipped
            " :Open:20:--\n");
        const QVariantList list = NetworkService::parseWifiList(text, {QStringLiteral("Home")});
        QCOMPARE(list.size(), 4);
        QCOMPARE(list.at(0).toMap().value("ssid").toString(), QStringLiteral("Office"));
        QVERIFY(list.at(0).toMap().value("active").toBool());
        QCOMPARE(list.at(1).toMap().value("ssid").toString(), QStringLiteral("Home"));
        QVERIFY(list.at(1).toMap().value("known").toBool());
        QCOMPARE(list.at(2).toMap().value("ssid").toString(), QStringLiteral("Cafe"));
        QCOMPARE(list.at(2).toMap().value("signal").toInt(), 70);
        QCOMPARE(list.at(3).toMap().value("ssid").toString(), QStringLiteral("Open"));
        QVERIFY(!list.at(3).toMap().value("secure").toBool());
        QCOMPARE(list.at(1).toMap().value("bars").toInt(), 4);
    }

    void modemJson()
    {
        const QByteArray json = R"({"modem":{"3gpp":{"operator-name":"Test Net",
            "registration-state":"home"},
            "generic":{"state":"registered","unlock-required":"--",
            "signal-quality":{"value":"73","recent":"yes"}}}})";
        const TelephonyService::ModemInfo m = TelephonyService::parseModem(json);
        QVERIFY(m.present);
        QVERIFY(m.registered);
        QVERIFY(!m.simLocked);
        QCOMPARE(m.operatorName, QStringLiteral("Test Net"));
        QCOMPARE(m.signal, 73);
    }

    void modemLockedAndMissing()
    {
        const QByteArray locked = R"({"modem":{"generic":{"state":"locked",
            "unlock-required":"sim-pin","signal-quality":"--"}}})";
        const auto m = TelephonyService::parseModem(locked);
        QVERIFY(m.present);
        QVERIFY(m.simLocked);
        QVERIFY(!m.registered);
        QCOMPARE(m.signal, -1);
        QVERIFY(!TelephonyService::parseModem("garbage").present);
    }

    void callParsing()
    {
        const QByteArray json = R"({"call":{"dbus-path":"/org/freedesktop/ModemManager1/Call/4",
            "properties":{"direction":"incoming","number":"+15551234",
            "state":"ringing-in","state-reason":"incoming-new"}}})";
        const auto c = TelephonyService::parseCall(json);
        QVERIFY(c.valid);
        QVERIFY(c.incoming);
        QCOMPARE(c.number, QStringLiteral("+15551234"));
        QCOMPARE(TelephonyService::mapState(c.state), QStringLiteral("ringing"));
        QCOMPARE(TelephonyService::mapState("ringing-out"), QStringLiteral("dialing"));
        QCOMPARE(TelephonyService::mapState("held"), QStringLiteral("active"));
        QCOMPARE(TelephonyService::mapState("terminated"), QStringLiteral("idle"));
    }

    void callIds()
    {
        const QList<int> ids = TelephonyService::parseCallIds(
            QStringLiteral("{\"modem.voice.call\":[\"/org/freedesktop/ModemManager1/Call/2\","
                           "\"/org/freedesktop/ModemManager1/Call/10\"]}"));
        QCOMPARE(ids, (QList<int>{2, 10}));
        QVERIFY(TelephonyService::parseCallIds("nothing here").isEmpty());
    }

    void smsParsing()
    {
        const QByteArray json = R"({"sms":{"content":{"number":"+4912345","text":"hello"},
            "properties":{"pdu-type":"deliver","state":"received",
            "timestamp":"2024-05-01T10:00:00+00:00"}}})";
        const auto s = TelephonyService::parseSms(json);
        QVERIFY(s.valid);
        QVERIFY(s.incoming);
        QCOMPARE(s.number, QStringLiteral("+4912345"));
        QCOMPARE(s.text, QStringLiteral("hello"));
        const QByteArray sent = R"({"sms":{"content":{"number":"+1","text":"x"},
            "properties":{"pdu-type":"submit","state":"sent"}}})";
        QVERIFY(!TelephonyService::parseSms(sent).incoming);
    }

    void numberSanitizing()
    {
        QCOMPARE(TelephonyService::sanitizeNumber("+98 (912) 123-4567"),
                 QStringLiteral("+989121234567"));
        QCOMPARE(TelephonyService::sanitizeNumber("*123#"), QStringLiteral("*123#"));
        QVERIFY(TelephonyService::sanitizeNumber("12;rm -rf").isEmpty());
        QVERIFY(TelephonyService::sanitizeNumber("").isEmpty());
    }
};

QTEST_GUILESS_MAIN(PhoneServicesTest)
#include "tst_phoneservices.moc"
