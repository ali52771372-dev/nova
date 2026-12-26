// AppRegistrar.cpp - see AppRegistrar.h
#include "AppRegistrar.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QTextStream>

namespace caspian {

namespace {

// Minimal [Desktop Entry] reader: returns the raw value of `key` (lowercased)
// from the main group. Enough for identity checks; DesktopEntry does the rest
// for the launcher itself.
QString rawValue(const QString &path, const QString &key)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    QTextStream in(&f);
    bool inMain = false;
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            inMain = line == QLatin1String("[Desktop Entry]");
            continue;
        }
        if (!inMain || line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq <= 0)
            continue;
        if (line.left(eq).trimmed().compare(key, Qt::CaseInsensitive) == 0)
            return line.mid(eq + 1).trimmed();
    }
    return {};
}

// First argv token of an Exec line, unquoted, basename only.
QString execProgram(const QString &exec)
{
    const QStringList tokens = exec.split(QRegularExpression(QStringLiteral("\\s+")),
                                          Qt::SkipEmptyParts);
    if (tokens.isEmpty())
        return {};
    QString first = tokens.first();
    if (first.startsWith(QLatin1Char('"')) && first.endsWith(QLatin1Char('"')) && first.size() > 1)
        first = first.mid(1, first.size() - 2);
    return QFileInfo(first).fileName();
}

} // namespace

QList<AppRegistrar::Entry> AppRegistrar::catalog()
{
    // Brand colours in Shell.qml's appTileColor() must include every id here.
    return {
        { QStringLiteral("caspian-calculator"), QStringLiteral("Calculator"), QStringLiteral("calc"),
          QStringLiteral("caspian-apps"), QStringLiteral("caspian-calculator"),
          QStringLiteral("Utility;Calculator;"), QStringLiteral("CASPIAN calculator") },
        { QStringLiteral("caspian-notes"), QStringLiteral("Notes"), QStringLiteral("notes"),
          QStringLiteral("caspian-apps"), QStringLiteral("caspian-notes"),
          QStringLiteral("Utility;TextEditor;"), QStringLiteral("CASPIAN notes") },
        { QStringLiteral("caspian-files"), QStringLiteral("Files"), QStringLiteral("files"),
          QStringLiteral("caspian-apps"), QStringLiteral("caspian-files"),
          QStringLiteral("Utility;FileManager;"), QStringLiteral("CASPIAN file manager") },
        { QStringLiteral("caspian-clock"), QStringLiteral("Clock"), QStringLiteral("clock"),
          QStringLiteral("caspian-apps"), QStringLiteral("caspian-clock"),
          QStringLiteral("Utility;Clock;"), QStringLiteral("CASPIAN alarm clock, timer and stopwatch") },
        { QStringLiteral("caspian-messages"), QStringLiteral("Messages"), QStringLiteral("sms"),
          QStringLiteral("caspian-apps"), QStringLiteral("caspian-messages"),
          QStringLiteral("Network;Chat;"), QStringLiteral("CASPIAN SMS messages") },
        { QStringLiteral("caspian-contacts"), QStringLiteral("Contacts"), QStringLiteral("contacts"),
          QStringLiteral("caspian-apps"), QStringLiteral("caspian-contacts"),
          QStringLiteral("Office;ContactManagement;"), QStringLiteral("CASPIAN contacts") },
        { QStringLiteral("caspian-gallery"), QStringLiteral("Gallery"), QStringLiteral("gallery"),
          QStringLiteral("caspian-apps"), QStringLiteral("caspian-gallery"),
          QStringLiteral("Graphics;Viewer;"), QStringLiteral("CASPIAN photo gallery") },
        { QStringLiteral("caspian-music"), QStringLiteral("Music"), QStringLiteral("music"),
          QStringLiteral("caspian-apps"), QStringLiteral("caspian-music"),
          QStringLiteral("Audio;Player;"), QStringLiteral("CASPIAN music player") },
        { QStringLiteral("caspian-video"), QStringLiteral("Video"), QStringLiteral("video"),
          QStringLiteral("caspian-apps"), QStringLiteral("caspian-video"),
          QStringLiteral("AudioVideo;Player;"), QStringLiteral("CASPIAN video player") },
        { QStringLiteral("caspian-calendar"), QStringLiteral("Calendar"), QStringLiteral("calendar"),
          QStringLiteral("caspian-apps"), QStringLiteral("caspian-calendar"),
          QStringLiteral("Office;Calendar;"), QStringLiteral("CASPIAN calendar and agenda") },
        { QStringLiteral("caspian-monitor"), QStringLiteral("System Monitor"), QStringLiteral("monitor"),
          QStringLiteral("caspian-apps"), QStringLiteral("caspian-monitor"),
          QStringLiteral("System;Monitor;"), QStringLiteral("CASPIAN system monitor") },
        { QStringLiteral("caspian-terminal"), QStringLiteral("Terminal"), QString(),
          QStringLiteral("caspian-terminal"), QStringLiteral("caspian-terminal"),
          QStringLiteral("System;TerminalEmulator;"), QStringLiteral("CASPIAN Linux terminal") },
    };
}

QString AppRegistrar::desktopText(const Entry &entry, const QString &binDir)
{
    QString exec = entry.binary;
    const QString beside = binDir + QLatin1Char('/') + entry.binary;
    if (!binDir.isEmpty() && QFileInfo(beside).isExecutable())
        exec = beside;
    if (!entry.arg.isEmpty())
        exec += QLatin1Char(' ') + entry.arg;

    // No --theme / --dark / --light here, by design: the app follows the
    // system theme live, so one launcher can never turn into a pair.
    return QStringLiteral("[Desktop Entry]\n"
                          "Type=Application\n"
                          "Name=%1\n"
                          "Comment=%2\n"
                          "Exec=%3\n"
                          "Icon=%4\n"
                          "Categories=%5\n"
                          "Terminal=false\n"
                          "StartupWMClass=%6\n"
                          "X-Caspian-SingleEntry=true\n")
        .arg(entry.name, entry.comment, exec, entry.icon, entry.categories, entry.id);
}

QString AppRegistrar::applicationsDir()
{
    QString dir = qEnvironmentVariable("XDG_DATA_HOME");
    if (dir.isEmpty())
        dir = QDir::homePath() + QStringLiteral("/.local/share");
    return dir + QStringLiteral("/applications");
}

bool AppRegistrar::ownedByCaspian(const QString &path)
{
    const QString exec = rawValue(path, QStringLiteral("Exec"));
    const QString wmClass = rawValue(path, QStringLiteral("StartupWMClass"));
    const QString id = QFileInfo(path).completeBaseName();

    if (exec.contains(QLatin1String("caspian-apps"))
            || exec.contains(QLatin1String("caspian-terminal"))
            || exec.contains(QLatin1String("caspian-shell")))
        return true;
    if (wmClass.startsWith(QLatin1String("caspian-"), Qt::CaseInsensitive))
        return true;
    if (id.startsWith(QLatin1String("caspian-"), Qt::CaseInsensitive)
            && rawValue(path, QStringLiteral("X-Caspian-SingleEntry")) == QLatin1String("true"))
        return true;
    return false;
}

QStringList AppRegistrar::sync(const QString &binDir, const QString &dirArg)
{
    const QString dir = dirArg.isEmpty() ? applicationsDir() : dirArg;
    QStringList removed;
    if (!QDir().mkpath(dir))
        return removed;

    // 1. Refresh every canonical launcher (write only when it changed: eMMC).
    QSet<QString> canonical;
    for (const Entry &e : catalog()) {
        const QString fileName = e.id + QStringLiteral(".desktop");
        canonical.insert(fileName);
        const QString text = desktopText(e, binDir);
        const QString path = dir + QLatin1Char('/') + fileName;
        QFile probe(path);
        if (probe.open(QIODevice::ReadOnly)
                && QString::fromUtf8(probe.readAll()) == text)
            continue;
        probe.close();
        QFile out(path);
        if (out.open(QIODevice::WriteOnly | QIODevice::Truncate))
            out.write(text.toUtf8());
    }

    // 2. Delete CASPIAN-owned leftovers that are not canonical launchers: old
    //    names (caspian-calc.desktop), per-theme variants (caspian-calculator-light),
    //    and duplicates that only differ by suffix.
    const QFileInfoList files = QDir(dir).entryInfoList(
        { QStringLiteral("*.desktop") }, QDir::Files | QDir::Hidden);
    for (const QFileInfo &fi : files) {
        const QString fileName = fi.fileName();
        if (canonical.contains(fileName))
            continue;
        if (!ownedByCaspian(fi.absoluteFilePath()))
            continue;
        if (QFile::remove(fi.absoluteFilePath()))
            removed << fileName;
    }
    return removed;
}

QStringList AppRegistrar::identityKeys(const QString &startupWMClass, const QString &exec,
                                       const QString &name)
{
    QStringList keys;
    const QString wm = startupWMClass.trimmed().toLower();
    if (!wm.isEmpty())
        keys << QStringLiteral("wm:") + wm;

    const QString program = execProgram(exec);
    if (!program.isEmpty()) {
        QStringList words{ program.toLower() };
        // Arguments that select the app (e.g. "caspian-apps calc"); flags and file
        // placeholders are ignored so "--light" can never split an identity.
        const QStringList tokens = exec.split(QRegularExpression(QStringLiteral("\\s+")),
                                              Qt::SkipEmptyParts);
        for (int i = 1; i < tokens.size(); ++i) {
            const QString t = tokens.at(i);
            if (t.startsWith(QLatin1Char('-')) || t.startsWith(QLatin1Char('%')))
                continue;
            words << t.toLower();
        }
        keys << QStringLiteral("exe:") + words.join(QLatin1Char(' '));
    }
    if (keys.isEmpty())
        keys << QStringLiteral("name:") + name.trimmed().toLower();
    return keys;
}

} // namespace caspian
