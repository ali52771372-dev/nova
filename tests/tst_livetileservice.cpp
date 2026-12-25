#include <QtTest>
#include "LiveTileService.h"

class LiveTileServiceTest : public QObject
{
    Q_OBJECT
private slots:
    void recognizesClockTile();
    void recognizesCalendarTile();
    void recognizesBatteryTile();
    void leavesOrdinaryAppsStatic();
};

void LiveTileServiceTest::recognizesClockTile()
{
    LiveTileService service;
    const QVariantMap info = service.tileInfo(QStringLiteral("org.gnome.clocks.desktop"),
                                              QStringLiteral("Clocks"));
    QVERIFY(info.contains(QStringLiteral("kind")));
    QCOMPARE(info.value(QStringLiteral("kind")).toString(), QStringLiteral("clock"));
    QVERIFY(!info.value(QStringLiteral("value")).toString().isEmpty());
}

void LiveTileServiceTest::recognizesCalendarTile()
{
    LiveTileService service;
    const QVariantMap info = service.tileInfo(QStringLiteral("org.gnome.Calendar.desktop"),
                                              QStringLiteral("Calendar"));
    QCOMPARE(info.value(QStringLiteral("kind")).toString(), QStringLiteral("calendar"));
    QVERIFY(!info.value(QStringLiteral("value")).toString().isEmpty());
}

void LiveTileServiceTest::recognizesBatteryTile()
{
    LiveTileService service;
    const QVariantMap info = service.tileInfo(QStringLiteral("org.gnome.PowerStats.desktop"),
                                              QStringLiteral("Power Statistics"));
    QCOMPARE(info.value(QStringLiteral("kind")).toString(), QStringLiteral("battery"));
    QVERIFY(info.contains(QStringLiteral("value")));
}

void LiveTileServiceTest::leavesOrdinaryAppsStatic()
{
    LiveTileService service;
    QVERIFY(service.tileInfo(QStringLiteral("firefox.desktop"),
                             QStringLiteral("Firefox")).isEmpty());
}

QTEST_GUILESS_MAIN(LiveTileServiceTest)
#include "tst_livetileservice.moc"
