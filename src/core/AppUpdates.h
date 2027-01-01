// AppUpdates.h - finds newer Caspian packages for installed apps.
//
// A package file named "<id>-<version>.capp" is an update for the installed app
// <id> when its version is newer than the version recorded at install time.
#pragma once

#include <QString>
#include <QStringList>

struct AppUpdate {
    QString version;   // empty when there is no update
    QString path;      // the package file to install from Files
};

// Numeric dotted comparison: "1.10" > "1.9". Non-numeric parts count as 0,
// so a malformed name never looks newer than a real one.
int compareVersions(const QString &a, const QString &b);

// The folders searched for packages: ~/APPS, ~/Downloads, and each folder
// directly inside /media/caspian (where USB drives are mounted).
QStringList packageSearchDirs();

// Newest package for `ident` in `dirs`, if it is newer than `installedVersion`
// (an empty installed version counts as "0").
AppUpdate findUpdate(const QString &ident, const QString &installedVersion,
                     const QStringList &dirs);
