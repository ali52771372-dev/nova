// tst_memoryprofile.cpp - the RAM bands Caspian 2.0 ships for each device size.
//
// The 2 GB phone profile is a product decision, not a magic number in a
// constructor: these tests pin it so a later "tuning" cannot quietly turn a
// 2 GB phone into a thrashing device or a 512 MB board into an OOM.
#include <QtTest>

#include "lifecycle/LifecycleCore.h"

class TestMemoryProfile : public QObject
{
    Q_OBJECT

private slots:
    void halfGigIsAggressive();
    void twoGigIsBalanced();
    void largeDeviceIsRelaxed();
    void unknownSizeIsSafe();
    void bandsAreOrdered();
};

void TestMemoryProfile::halfGigIsAggressive()
{
    const auto p = caspian::lifecycle::profileForTotalMb(512);
    QCOMPARE(p.warnPct, 20);
    QCOMPARE(p.criticalPct, 8);
    QCOMPARE(p.safePct, 25);
    QVERIFY(p.freezeDelayMs <= 4000);        // freeze quickly, RAM is scarce
    QCOMPARE(QString::fromLatin1(p.name), QStringLiteral("512 MB"));
}

void TestMemoryProfile::twoGigIsBalanced()
{
    const auto p = caspian::lifecycle::profileForTotalMb(2048);
    QCOMPARE(p.warnPct, 15);
    QCOMPARE(p.criticalPct, 7);
    QCOMPARE(p.safePct, 20);
    // A 2 GB phone can hold several background apps: freezing them after 4 s
    // would make task switching feel broken.
    QVERIFY(p.freezeDelayMs >= 10000);
    QCOMPARE(QString::fromLatin1(p.name), QStringLiteral("2 GB"));
}

void TestMemoryProfile::largeDeviceIsRelaxed()
{
    const auto p = caspian::lifecycle::profileForTotalMb(8192);
    QCOMPARE(p.warnPct, 12);
    QCOMPARE(p.criticalPct, 5);
    QVERIFY(p.safePct < 20);
    QCOMPARE(QString::fromLatin1(p.name), QStringLiteral("standard"));
}

void TestMemoryProfile::unknownSizeIsSafe()
{
    // /proc unreadable: keep the 2 GB bands rather than killing apps aggressively.
    const auto p = caspian::lifecycle::profileForTotalMb(0);
    QCOMPARE(p.warnPct, 15);
    QCOMPARE(p.criticalPct, 7);
    QVERIFY(p.safePct >= p.warnPct);
}

void TestMemoryProfile::bandsAreOrdered()
{
    for (qint64 mb : { 0, 256, 512, 1024, 2048, 4096, 16384 }) {
        const auto p = caspian::lifecycle::profileForTotalMb(mb);
        QVERIFY2(p.criticalPct < p.warnPct, qPrintable(QString::number(mb)));
        QVERIFY2(p.warnPct <= p.safePct, qPrintable(QString::number(mb)));
        QVERIFY2(p.freezeDelayMs > 0, qPrintable(QString::number(mb)));
    }
}

QTEST_GUILESS_MAIN(TestMemoryProfile)
#include "tst_memoryprofile.moc"
