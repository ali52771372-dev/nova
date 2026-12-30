// tst_appregistrar.cpp - one launcher per app, no dark/light leftovers.
//
// Ali's report: "every app is there twice, one dark and one light". These
// tests pin the three causes down so they cannot come back:
//   1. the shell and `cmake --install` both wrote launchers;
//   2. older versions used different file names (caspian-calc.desktop);
//   3. per-theme variants (caspian-calculator-light.desktop, Exec ... --dark).
#include <QtTest>

#include <QTemporaryDir>

#include "AppRegistrar.h"

namespace {

void writeFile(const QString &path, const QString &text)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(text.toUtf8());
}

int countDesktopFiles(const QString &dir)
{
    return QDir(dir).entryList({ QStringLiteral("*.desktop") }, QDir::Files).size();
}

} // namespace

class TestAppRegistrar : public QObject
{
    Q_OBJECT

private slots:
    void catalogHasOneEntryPerApp();
    void syncWritesCanonicalLaunchersOnce();
    void syncIsIdempotent();
    void syncRemovesLegacyAndThemeVariants();
    void syncLeavesForeignLaunchersAlone();
    void launcherCarriesNoThemeArgument();
    void identityKeyFoldsThemeVariants();
    void identityKeyKeepsDifferentAppsApart();
};

void TestAppRegistrar::catalogHasOneEntryPerApp()
{
    const auto catalog = caspian::AppRegistrar::catalog();
    QSet<QString> ids;
    for (const auto &e : catalog) {
        QVERIFY(!ids.contains(e.id));
        ids.insert(e.id);
        QVERIFY(!e.name.isEmpty());
        QVERIFY(!e.icon.isEmpty());
        QVERIFY(!e.binary.isEmpty());
    }
    // the eight originals plus music, video, calendar and the terminal
    QVERIFY(!ids.contains(QStringLiteral("caspian-calculator")));
    QVERIFY(ids.contains(QStringLiteral("caspian-music")));
    QVERIFY(ids.contains(QStringLiteral("caspian-video")));
    QVERIFY(ids.contains(QStringLiteral("caspian-calendar")));
    QVERIFY(ids.contains(QStringLiteral("caspian-terminal")));
    QCOMPARE(ids.size(), catalog.size());
}

void TestAppRegistrar::syncWritesCanonicalLaunchersOnce()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QStringList removed = caspian::AppRegistrar::sync(QStringLiteral("/opt/caspian/bin"), tmp.path());
    QVERIFY(removed.isEmpty());
    QCOMPARE(countDesktopFiles(tmp.path()), caspian::AppRegistrar::catalog().size());

    // Exactly one launcher per app *name*: the duplicate-entry symptom.
    QSet<QString> names;
    for (const auto &e : caspian::AppRegistrar::catalog()) {
        const QString path = tmp.path() + QLatin1Char('/') + e.id + QStringLiteral(".desktop");
        QVERIFY2(QFileInfo::exists(path), qPrintable(path));
        QVERIFY(!names.contains(e.name));
        names.insert(e.name);
    }
}

void TestAppRegistrar::syncIsIdempotent()
{
    QTemporaryDir tmp;
    caspian::AppRegistrar::sync(QStringLiteral("/opt/caspian/bin"), tmp.path());
    const QString before = [] (const QString &dir) {
        QStringList out;
        const auto files = QDir(dir).entryList({ QStringLiteral("*.desktop") },
                                               QDir::Files, QDir::Name);
        for (const QString &f : files)
            out << f + QLatin1Char(':') + QString::fromUtf8(
                       [&] { QFile x(dir + QLatin1Char('/') + f);
                             return x.open(QIODevice::ReadOnly) ? x.readAll() : QByteArray(); }());
        return out.join(QLatin1Char('\n'));
    }(tmp.path());
    const QStringList removed = caspian::AppRegistrar::sync(QStringLiteral("/opt/caspian/bin"), tmp.path());
    QVERIFY(removed.isEmpty());
    const QString after = [] (const QString &dir) {
        QStringList out;
        const auto files = QDir(dir).entryList({ QStringLiteral("*.desktop") },
                                               QDir::Files, QDir::Name);
        for (const QString &f : files)
            out << f + QLatin1Char(':') + QString::fromUtf8(
                       [&] { QFile x(dir + QLatin1Char('/') + f);
                             return x.open(QIODevice::ReadOnly) ? x.readAll() : QByteArray(); }());
        return out.join(QLatin1Char('\n'));
    }(tmp.path());
    QCOMPARE(after, before);
}

void TestAppRegistrar::syncRemovesLegacyAndThemeVariants()
{
    QTemporaryDir tmp;
    // What a real device accumulated across versions:
    writeFile(tmp.path() + QStringLiteral("/caspian-calc.desktop"),
              QStringLiteral("[Desktop Entry]\nType=Application\nName=Calculator\n"
                             "Exec=caspian-apps calc --light\n"));
    writeFile(tmp.path() + QStringLiteral("/caspian-calculator-light.desktop"),
              QStringLiteral("[Desktop Entry]\nType=Application\nName=Calculator\n"
                             "StartupWMClass=caspian-calculator\nExec=caspian-apps calc --theme light\n"));
    writeFile(tmp.path() + QStringLiteral("/caspian-calculator-dark.desktop"),
              QStringLiteral("[Desktop Entry]\nType=Application\nName=Calculator\n"
                             "StartupWMClass=caspian-calculator\nExec=caspian-apps calc --dark\n"));
    writeFile(tmp.path() + QStringLiteral("/caspian-apps-notes.desktop"),
              QStringLiteral("[Desktop Entry]\nType=Application\nName=Notes\nExec=caspian-apps notes\n"));

    const QStringList removed = caspian::AppRegistrar::sync(QStringLiteral("/opt/caspian/bin"), tmp.path());
    QCOMPARE(removed.size(), 4);
    QVERIFY(!QFileInfo::exists(tmp.path() + QStringLiteral("/caspian-calc.desktop")));
    QVERIFY(!QFileInfo::exists(tmp.path() + QStringLiteral("/caspian-calculator-light.desktop")));
    QVERIFY(!QFileInfo::exists(tmp.path() + QStringLiteral("/caspian-calculator-dark.desktop")));
    QVERIFY(!QFileInfo::exists(tmp.path() + QStringLiteral("/caspian-apps-notes.desktop")));
    // ... and the canonical launchers are all that is left
    QCOMPARE(countDesktopFiles(tmp.path()), caspian::AppRegistrar::catalog().size());
}

void TestAppRegistrar::syncLeavesForeignLaunchersAlone()
{
    QTemporaryDir tmp;
    const QString foreign = tmp.path() + QStringLiteral("/org.example.Tool.desktop");
    writeFile(foreign, QStringLiteral("[Desktop Entry]\nType=Application\nName=Tool\n"
                                      "Exec=/usr/bin/tool --dark\n"));
    caspian::AppRegistrar::sync(QStringLiteral("/opt/caspian/bin"), tmp.path());
    QVERIFY(QFileInfo::exists(foreign));
    QCOMPARE(countDesktopFiles(tmp.path()), caspian::AppRegistrar::catalog().size() + 1);
}

void TestAppRegistrar::launcherCarriesNoThemeArgument()
{
    for (const auto &e : caspian::AppRegistrar::catalog()) {
        const QString text = caspian::AppRegistrar::desktopText(e, QStringLiteral("/opt/caspian/bin"));
        QVERIFY(!text.contains(QStringLiteral("--light")));
        QVERIFY(!text.contains(QStringLiteral("--dark")));
        QVERIFY(!text.contains(QStringLiteral("--theme")));
        // one StartupWMClass, matching the app id (window tracking keys on it)
        QCOMPARE(text.count(QStringLiteral("StartupWMClass=")), 1);
        QVERIFY(text.contains(QStringLiteral("StartupWMClass=%1").arg(e.id)));
    }
}

void TestAppRegistrar::identityKeyFoldsThemeVariants()
{
    // Identical program, three ways of describing it -> intersecting keys, so
    // the launcher folds them into one row.
    const QStringList a = caspian::AppRegistrar::identityKeys(
        QStringLiteral("caspian-calculator"), QStringLiteral("caspian-apps calc"), QStringLiteral("Calculator"));
    const QStringList b = caspian::AppRegistrar::identityKeys(
        QStringLiteral("CASPIAN-Calculator"), QStringLiteral("caspian-apps calc --light"),
        QStringLiteral("Calculator (light)"));
    const QStringList c = caspian::AppRegistrar::identityKeys(
        QString(), QStringLiteral("/usr/local/bin/caspian-apps calc"), QStringLiteral("Calc"));

    const auto intersects = [] (const QStringList &x, const QStringList &y) {
        for (const QString &k : x)
            if (y.contains(k))
                return true;
        return false;
    };
    QVERIFY(intersects(a, b));      // same StartupWMClass, different case + flags
    QVERIFY(intersects(a, c));      // wm class vs. bare Exec, same program + argument
    QVERIFY(intersects(b, c));
    QVERIFY(a.contains(QStringLiteral("wm:caspian-calculator")));
    QVERIFY(c.contains(QStringLiteral("exe:caspian-apps calc")));
}

void TestAppRegistrar::identityKeyKeepsDifferentAppsApart()
{
    const QStringList calc = caspian::AppRegistrar::identityKeys(
        QString(), QStringLiteral("caspian-apps calc"), QString());
    const QStringList clock = caspian::AppRegistrar::identityKeys(
        QString(), QStringLiteral("caspian-apps clock"), QString());
    const QStringList firefox = caspian::AppRegistrar::identityKeys(
        QString(), QStringLiteral("firefox %u"), QString());
    QVERIFY(calc != clock);
    QVERIFY(firefox != calc);
    QCOMPARE(firefox, QStringList{ QStringLiteral("exe:firefox") });
    // no Exec at all: fall back to the name so the two rows still differ
    QVERIFY(caspian::AppRegistrar::identityKeys(QString(), QString(), QStringLiteral("A"))
            != caspian::AppRegistrar::identityKeys(QString(), QString(), QStringLiteral("B")));
}

QTEST_GUILESS_MAIN(TestAppRegistrar)
#include "tst_appregistrar.moc"
