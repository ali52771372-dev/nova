// tst_appupdates.cpp - unit tests for version comparison and update lookup.
#include <QtTest/QtTest>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "AppUpdates.h"

class TestAppUpdates : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void compareIsNumeric();
    void findsNewestNewerPackage();
    void ignoresSameOrOlderPackages();
    void ignoresMalformedNames();
    void emptyInstalledVersionMeansZero();
};

void TestAppUpdates::compareIsNumeric()
{
    QVERIFY(compareVersions(QStringLiteral("1.10"), QStringLiteral("1.9")) > 0);
    QVERIFY(compareVersions(QStringLiteral("1.9"), QStringLiteral("1.10")) < 0);
    QCOMPARE(compareVersions(QStringLiteral("2.0"), QStringLiteral("2")), 0);
    QVERIFY(compareVersions(QStringLiteral("1.2.1"), QStringLiteral("1.2")) > 0);
    QCOMPARE(compareVersions(QStringLiteral("1.0"), QStringLiteral("1.0")), 0);
}

static void touchFile(const QString &path)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("x");
}

void TestAppUpdates::findsNewestNewerPackage()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString apps = tmp.filePath(QStringLiteral("APPS"));
    const QString dl = tmp.filePath(QStringLiteral("Downloads"));
    touchFile(apps + "/snake-1.2.capp");
    touchFile(dl + "/snake-1.10.capp");
    touchFile(dl + "/snake-1.5.capp");
    touchFile(apps + "/other-9.0.capp");

    const AppUpdate u = findUpdate(QStringLiteral("snake"), QStringLiteral("1.1"),
                                   { apps, dl });
    QCOMPARE(u.version, QStringLiteral("1.10"));
    QVERIFY(u.path.endsWith(QStringLiteral("snake-1.10.capp")));
}

void TestAppUpdates::ignoresSameOrOlderPackages()
{
    QTemporaryDir tmp;
    const QString apps = tmp.filePath(QStringLiteral("APPS"));
    touchFile(apps + "/snake-1.2.capp");
    touchFile(apps + "/snake-1.0.capp");
    const AppUpdate same = findUpdate(QStringLiteral("snake"), QStringLiteral("1.2"), { apps });
    QVERIFY(same.version.isEmpty());
    QVERIFY(same.path.isEmpty());
    const AppUpdate newer = findUpdate(QStringLiteral("snake"), QStringLiteral("1.3"), { apps });
    QVERIFY(newer.version.isEmpty());
}

void TestAppUpdates::ignoresMalformedNames()
{
    QTemporaryDir tmp;
    const QString apps = tmp.filePath(QStringLiteral("APPS"));
    touchFile(apps + "/snake-beta.capp");
    touchFile(apps + "/snake.capp");
    touchFile(apps + "/snakes-2.0.capp");     // different id, same prefix
    const AppUpdate u = findUpdate(QStringLiteral("snake"), QStringLiteral("1.0"), { apps });
    QVERIFY(u.version.isEmpty());
}

void TestAppUpdates::emptyInstalledVersionMeansZero()
{
    QTemporaryDir tmp;
    const QString apps = tmp.filePath(QStringLiteral("APPS"));
    touchFile(apps + "/snake-0.1.capp");
    const AppUpdate u = findUpdate(QStringLiteral("snake"), QString(), { apps });
    QCOMPARE(u.version, QStringLiteral("0.1"));
}

QTEST_APPLESS_MAIN(TestAppUpdates)
#include "tst_appupdates.moc"
