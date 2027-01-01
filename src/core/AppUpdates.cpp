// AppUpdates.cpp - see AppUpdates.h
#include "AppUpdates.h"

#include <QDir>
#include <QFileInfo>

int compareVersions(const QString &a, const QString &b)
{
    const QStringList pa = a.split(QLatin1Char('.'));
    const QStringList pb = b.split(QLatin1Char('.'));
    const int n = qMax(pa.size(), pb.size());
    for (int i = 0; i < n; ++i) {
        const qlonglong x = i < pa.size() ? pa.at(i).toLongLong() : 0;
        const qlonglong y = i < pb.size() ? pb.at(i).toLongLong() : 0;
        if (x != y)
            return x < y ? -1 : 1;
    }
    return 0;
}

QStringList packageSearchDirs()
{
    QStringList dirs;
    dirs << QDir::homePath() + QStringLiteral("/APPS")
         << QDir::homePath() + QStringLiteral("/Downloads");
    const QDir media(QStringLiteral("/media/caspian"));
    for (const QString &sub : media.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        dirs << media.filePath(sub);
    return dirs;
}

AppUpdate findUpdate(const QString &ident, const QString &installedVersion,
                     const QStringList &dirs)
{
    const QString installed = installedVersion.isEmpty() ? QStringLiteral("0") : installedVersion;
    AppUpdate best;
    if (ident.isEmpty())
        return best;
    for (const QString &dirPath : dirs) {
        const QDir dir(dirPath);
        const QFileInfoList files = dir.entryInfoList({ QStringLiteral("*.capp") },
                                                      QDir::Files | QDir::Readable);
        for (const QFileInfo &fi : files) {
            const QString base = fi.completeBaseName();      // "<id>-<version>"
            if (!base.startsWith(ident + QLatin1Char('-')))
                continue;
            const QString ver = base.mid(ident.size() + 1);
            if (ver.isEmpty() || !ver.at(0).isDigit())
                continue;
            if (compareVersions(ver, installed) <= 0)
                continue;
            if (best.version.isEmpty() || compareVersions(ver, best.version) > 0) {
                best.version = ver;
                best.path = fi.absoluteFilePath();
            }
        }
    }
    return best;
}
