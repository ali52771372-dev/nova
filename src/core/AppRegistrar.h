// AppRegistrar.h - one canonical .desktop entry per CASPIAN app, and nothing else.
//
// Why this exists (Caspian 2.0):
//   The shell used to write its own launchers into ~/.local/share/applications
//   on every start while `cmake --install` also dropped a set into
//   /usr/share/applications, and older versions used different file names and
//   per-theme variants (caspian-calc.desktop, caspian-calculator-light.desktop, ...).
//   Every one of those lingered forever, so Start listed each app two or more
//   times, some of them launching an outdated light/dark build.
//
// The rules Caspian 2.0 enforces:
//   * every app has exactly ONE launcher, named caspian-<app>.desktop;
//   * the launcher carries no theme argument - the app reads the system theme
//     itself and follows it live (see apps/main.cpp), so no dark/light pair can
//     ever be generated again;
//   * on every start, obsolete CASPIAN-owned launchers (same app, older name, or a
//     --light/--dark/--theme variant) are removed from the user's applications
//     directory. Files that are not ours are never touched.
//
// Qt Core only, so it is unit-tested without a GUI (tests/tst_appregistrar.cpp).
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace caspian {

class AppRegistrar
{
public:
    struct Entry {
        QString id;          // "caspian-calculator" (the desktop file is <id>.desktop)
        QString name;        // "Calculator"
        QString arg;         // caspian-apps sub-command, e.g. "calc" (empty = own binary)
        QString binary;      // "caspian-apps" / "caspian-terminal"
        QString icon;        // "caspian-calculator"
        QString categories;  // "Utility;Calculator;"
        QString comment;
    };

    // Every app the shell ships. Order is the order Start seeds tiles in.
    static QList<Entry> catalog();

    // Canonical launcher text for `entry`; `binDir` is the directory that holds
    // the caspian binaries (QCoreApplication::applicationDirPath()).
    static QString desktopText(const Entry &entry, const QString &binDir);

    // The user's applications directory (XDG_DATA_HOME/applications).
    static QString applicationsDir();

    // Writes/refreshes every canonical launcher in `dir` and deletes CASPIAN-owned
    // leftovers that are not canonical. Returns the removed file names.
    static QStringList sync(const QString &binDir, const QString &dir = QString());

    // True when the .desktop file was created by CASPIAN (its Exec runs one of our
    // binaries or it carries a caspian-* StartupWMClass). Used by sync() and by
    // the unit test.
    static bool ownedByCaspian(const QString &path);

    // Every identity a launcher can be recognised by: its StartupWMClass and
    // its Exec command line without flags (and the display name when neither
    // exists). AppLauncher folds two entries into one row when any of their
    // keys match, so a duplicate installed by a package, an old version or a
    // theme variant is only ever listed once.
    static QStringList identityKeys(const QString &startupWMClass, const QString &exec,
                                    const QString &name);
};

} // namespace caspian
