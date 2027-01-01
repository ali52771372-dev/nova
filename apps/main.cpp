// caspian-apps - small Qt Quick apps for the shell: notes, files, clock and more.
//   caspian-apps notes|files|clock|...
// Each one is a normal Wayland (or X11) client; the shell launches them
// through the .desktop files in data/applications.
#include <QDateTime>
#include <QDirIterator>
#include <QStorageInfo>
#include <QTimer>
#include <QVariant>
#include <functional>
#include <memory>
#include <signal.h>
#include <unistd.h>
#include <algorithm>
#include <QJsonArray>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QHash>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QFont>
#include <QFontDatabase>
#include <QJsonDocument>
#include <QJsonObject>
#include <QCoreApplication>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QColor>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

class Helper : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QColor accent READ accent NOTIFY themeChanged)
    Q_PROPERTY(bool dark READ dark NOTIFY themeChanged)
    Q_PROPERTY(QString themeName READ themeName NOTIFY themeChanged)

public:
    Helper()
    {
        // Follow the shell's theme, and keep following it: Caspian 2.0 apps read
        // the system theme instead of being launched in a fixed one, so a
        // change in Settings must repaint open windows without a restart and
        // there is no reason for a dark and a light launcher to exist.
        reloadTheme();
        const QString path = settingsPath();
        if (QFileInfo::exists(path))
            m_watch.addPath(path);
        connect(&m_watch, &QFileSystemWatcher::fileChanged, this, [this](const QString &p) {
            // QSaveFile replaces the file, which drops the watch; the timer
            // re-adds it after the writer finished.
            Q_UNUSED(p)
            m_debounce.start();
        });
        connect(&m_watch, &QFileSystemWatcher::directoryChanged, this, [this](const QString &) {
            m_debounce.start();
        });
        m_watch.addPath(QFileInfo(path).absolutePath());
        m_debounce.setSingleShot(true);
        m_debounce.setInterval(120);
        connect(&m_debounce, &QTimer::timeout, this, [this]() {
            reloadTheme();
            const QString p = settingsPath();
            if (QFileInfo::exists(p) && !m_watch.files().contains(p))
                m_watch.addPath(p);
        });
    }
    QColor accent() const { return m_accent; }
    bool dark() const { return m_dark; }
    QString themeName() const { return m_dark ? QStringLiteral("dark") : QStringLiteral("light"); }
    Q_INVOKABLE QString settingsFile() const { return settingsPath(); }

    // ---- music / video library ---------------------------------------
    // Scans the user's standard folders (plus /media, /run/media mounts) for
    // playable files. Bounded: a 2 GB phone should not walk the whole disk.
    Q_INVOKABLE QVariantList mediaLibrary(const QString &kind) const
    {
        QStringList roots;
        const bool video = kind == QLatin1String("video");
        roots << (video ? QStandardPaths::writableLocation(QStandardPaths::MoviesLocation)
                        : QStandardPaths::writableLocation(QStandardPaths::MusicLocation));
        const QString home = QDir::homePath();
        for (const char *d : {"Music", "Videos", "Downloads"}) {
            const QString p = home + QLatin1Char('/') + QLatin1String(d);
            if (!roots.contains(p))
                roots << p;
        }
        for (const QString &mount : {QStringLiteral("/media"), QStringLiteral("/run/media")})
            for (const QString &user : QDir(mount).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
                roots << mount + QLatin1Char('/') + user;

        QStringList names;
        if (video)
            names << QStringLiteral("*.mp4") << QStringLiteral("*.mkv") << QStringLiteral("*.webm")
                  << QStringLiteral("*.avi") << QStringLiteral("*.mov") << QStringLiteral("*.m4v");
        else
            names << QStringLiteral("*.mp3") << QStringLiteral("*.ogg") << QStringLiteral("*.opus")
                  << QStringLiteral("*.flac") << QStringLiteral("*.wav") << QStringLiteral("*.m4a")
                  << QStringLiteral("*.aac");

        struct Item { QString path; QString title; QString artist; qint64 mtime; };
        QList<Item> found;
        for (const QString &root : roots) {
            if (root.isEmpty() || !QFileInfo(root).isDir())
                continue;
            QDirIterator it(root, names, QDir::Files, QDirIterator::Subdirectories);
            int guard = 0;
            while (it.hasNext() && found.size() < 800 && guard < 20000) {
                ++guard;
                it.next();
                const QFileInfo fi = it.fileInfo();
                if (fi.size() < 8192)          // artwork/zero-byte stubs
                    continue;
                Item item{ fi.absoluteFilePath(), fi.completeBaseName(), QString(),
                           fi.lastModified().toMSecsSinceEpoch() };
                // "Artist - Title" file names are the norm on a phone
                const int dash = item.title.indexOf(QStringLiteral(" - "));
                if (dash > 0) {
                    item.artist = item.title.left(dash).trimmed();
                    item.title = item.title.mid(dash + 3).trimmed();
                }
                found.append(item);
            }
        }
        std::sort(found.begin(), found.end(), [](const Item &a, const Item &b) {
            return a.title.compare(b.title, Qt::CaseInsensitive) < 0;
        });
        QVariantList out;
        for (const Item &i : found) {
            QVariantMap m;
            m.insert(QStringLiteral("path"), i.path);
            m.insert(QStringLiteral("url"), QUrl::fromLocalFile(i.path).toString());
            m.insert(QStringLiteral("title"), i.title);
            m.insert(QStringLiteral("artist"), i.artist);
            m.insert(QStringLiteral("size"), humanSize(QFileInfo(i.path).size()));
            out << m;
        }
        return out;
    }
    // True only when this build has QtMultimedia *and* the device has a usable
    // playback backend. A phone image can carry the module with an empty
    // GStreamer/FFmpeg install; in that case creating a MediaPlayer crashes the
    // app, so we browse the library and hand files to an external player
    // instead of pretending playback works.
    // Live tile content for the shell. An empty value removes the drop file, so
    // the tile goes back to its static face. Written on the runtime tmpfs.
    Q_INVOKABLE void publishLive(const QString &appId, const QString &value,
                                 const QString &subtitle, const QString &heading) const
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)
                            + QStringLiteral("/caspian/live");
        const QString path = dir + QLatin1Char('/') + appId + QStringLiteral(".json");
        if (value.isEmpty()) {
            QFile::remove(path);
            return;
        }
        QDir().mkpath(dir);
        QSaveFile f(path);
        if (!f.open(QIODevice::WriteOnly))
            return;
        f.write(QJsonDocument(QJsonObject{ { QStringLiteral("value"), value },
                                           { QStringLiteral("subtitle"), subtitle },
                                           { QStringLiteral("heading"), heading } }).toJson(QJsonDocument::Compact));
        f.commit();
    }

    Q_INVOKABLE bool mediaAvailable() const
    {
#ifdef CASPIAN_WITH_MULTIMEDIA
        static const bool ok = probePlaybackBackend();
        return ok;
#else
        return false;
#endif
    }
    // Playback without QtMultimedia: hand the file to an external player that a
    // lightweight install usually has. Returns the program used or "".
    // a .capp package: show name and permissions, then install
    Q_INVOKABLE bool installPackage(const QString &path) const
    {
        return QProcess::startDetached(QStringLiteral("caspian-run"),
                                       { QStringLiteral("--install"), path });
    }

    // ---- system packages (.apk) -------------------------------------
    // Reads an .apk without installing it, so the Files app can show what
    // the package will write to the system before anything happens.
    Q_INVOKABLE QVariantMap inspectApk(const QString &path) const
    {
        QVariantMap r;
        r.insert(QStringLiteral("ok"), false);
        QProcess list;
        list.start(QStringLiteral("tar"), { QStringLiteral("-tzf"), path });
        if (!list.waitForFinished(15000) || list.exitCode() != 0)
            return r;
        const QStringList entries = QString::fromUtf8(list.readAllStandardOutput())
                                        .split(QLatin1Char('\n'), Qt::SkipEmptyParts);

        static const QStringList systemDirs = { "usr", "etc", "lib", "bin", "sbin", "boot", "var" };
        static const QStringList scriptNames = { ".pre-install", ".post-install", ".pre-upgrade",
                                                 ".post-upgrade", ".pre-deinstall", ".post-deinstall",
                                                 ".trigger" };
        bool signedPkg = false;
        QStringList scripts, systemSample;
        int systemCount = 0;
        for (const QString &raw : entries) {
            const QString e = raw.startsWith(QStringLiteral("./")) ? raw.mid(2) : raw;
            if (e.startsWith(QStringLiteral(".SIGN.")))
                signedPkg = true;
            else if (scriptNames.contains(e))
                scripts << e;
            else if (!e.startsWith(QLatin1Char('.'))) {
                const QString top = e.section(QLatin1Char('/'), 0, 0);
                if (systemDirs.contains(top) && !e.endsWith(QLatin1Char('/'))) {
                    ++systemCount;
                    if (systemSample.size() < 12)
                        systemSample << e;
                }
            }
        }

        // Some packages store the metadata as ./.PKGINFO, others as .PKGINFO.
        QByteArray meta;
        for (const char *member : { ".PKGINFO", "./.PKGINFO" }) {
            QProcess info;
            info.start(QStringLiteral("tar"), { QStringLiteral("-xzOf"), path, QString::fromLatin1(member) });
            if (info.waitForFinished(15000) && info.exitCode() == 0) {
                meta = info.readAllStandardOutput();
                break;
            }
        }
        QString name, version, desc;
        if (!meta.isEmpty()) {
            const QStringList lines = QString::fromUtf8(meta).split(QLatin1Char('\n'));
            for (const QString &line : lines) {
                const int eq = line.indexOf(QLatin1Char('='));
                if (eq < 0)
                    continue;
                const QString key = line.left(eq).trimmed();
                const QString value = line.mid(eq + 1).trimmed();
                if (key == QLatin1String("pkgname")) name = value;
                else if (key == QLatin1String("pkgver")) version = value;
                else if (key == QLatin1String("pkgdesc")) desc = value;
            }
        }
        if (name.isEmpty())
            return r;
        r.insert(QStringLiteral("ok"), true);
        r.insert(QStringLiteral("name"), name);
        r.insert(QStringLiteral("version"), version);
        r.insert(QStringLiteral("desc"), desc);
        r.insert(QStringLiteral("signed"), signedPkg);
        r.insert(QStringLiteral("scripts"), scripts);
        r.insert(QStringLiteral("systemCount"), systemCount);
        r.insert(QStringLiteral("systemSample"), systemSample);
        return r;
    }

    // Installs through the root helper (doas, no password, only this command).
    // The helper checks the path and reports back through apkFinished.
    Q_INVOKABLE void installApk(const QString &path, bool untrusted)
    {
        QStringList args = { QStringLiteral("-n"), QStringLiteral("/usr/libexec/caspian-pkg-install"), path };
        if (untrusted)
            args << QStringLiteral("--untrusted");
        QProcess *p = new QProcess(this);
        connect(p, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                [this, p](int code, QProcess::ExitStatus) {
                    const QString text = QString::fromUtf8(p->readAllStandardOutput()
                                                           + p->readAllStandardError()).trimmed();
                    emit apkFinished(code, text.isEmpty() ? QStringLiteral("done") : text);
                    p->deleteLater();
                });
        connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError) {
            emit apkFinished(1, QStringLiteral("could not start the installer"));
            p->deleteLater();
        });
        p->start(QStringLiteral("doas"), args);
    }

    Q_INVOKABLE bool hasMpv() const
    {
        return !QStandardPaths::findExecutable(QStringLiteral("mpv")).isEmpty();
    }
    Q_INVOKABLE QString openExternally(const QString &path) const
    {
        if (!QFileInfo::exists(path))
            return {};
        for (const QString &p : {QStringLiteral("mpv"), QStringLiteral("ffplay"),
                                 QStringLiteral("gst-play-1.0")}) {
            if (!QStandardPaths::findExecutable(p).isEmpty()) {
                QStringList args;
                if (p == QLatin1String("mpv")) {
                    // hardware H.264 decoding on the Pi, cheap scaling, sound
                    // through the sound server; details go to a log file
                    args << QStringLiteral("--fullscreen")
                         << QStringLiteral("--hwdec=v4l2m2m-copy")
                         << QStringLiteral("--profile=fast")
                         << QStringLiteral("--vo=gpu,wlshm")
                         << QStringLiteral("--ao=pipewire,pulse,alsa")
                         << QStringLiteral("--log-file=") + QDir::homePath()
                                + QStringLiteral("/.cache/caspian-mpv.log");
                    const QString conf = QStandardPaths::locate(
                        QStandardPaths::GenericDataLocation,
                        QStringLiteral("caspian/mpv-input.conf"));
                    if (!conf.isEmpty())
                        args << QStringLiteral("--input-conf=") + conf;
                }
                QProcess::startDetached(p, args << path);
                return p;
            }
        }
        return QDesktopServices::openUrl(QUrl::fromLocalFile(path)) ? QStringLiteral("xdg-open")
                                                                    : QString();
    }

    // ---- files
    Q_INVOKABLE QVariantList list(const QString &dir, bool hidden) const
    {
        QDir::Filters flt = QDir::AllEntries | QDir::NoDotAndDotDot;
        if (hidden)
            flt |= QDir::Hidden;
        QVariantList out;
        const QFileInfoList entries = QDir(dir).entryInfoList(
            flt, QDir::DirsFirst | QDir::IgnoreCase | QDir::Name);
        for (const QFileInfo &fi : entries) {
            QVariantMap m;
            m.insert(QStringLiteral("name"), fi.fileName());
            m.insert(QStringLiteral("path"), fi.absoluteFilePath());
            m.insert(QStringLiteral("isDir"), fi.isDir());
            m.insert(QStringLiteral("size"), fi.isDir() ? QString() : humanSize(fi.size()));
            out << m;
        }
        return out;
    }
    Q_INVOKABLE QString home() const { return QDir::homePath(); }
    Q_INVOKABLE QString parentOf(const QString &p) const
    {
        const QString up = QFileInfo(p).absolutePath();
        return up.isEmpty() ? QStringLiteral("/") : up;
    }
    Q_INVOKABLE bool openPath(const QString &p) const
    {
        return QDesktopServices::openUrl(QUrl::fromLocalFile(p));
    }
    Q_INVOKABLE QString humanSize(qint64 b) const
    {
        const char *u[] = {"B", "KB", "MB", "GB", "TB"};
        double v = double(b);
        int i = 0;
        while (v >= 1024 && i < 4) { v /= 1024; ++i; }
        return QStringLiteral("%1 %2").arg(v, 0, 'f', i == 0 ? 0 : 1).arg(QLatin1String(u[i]));
    }

    // ---- calendar (~/.local/share/caspian/calendar.json)
    Q_INVOKABLE QVariantList loadEvents() const
    {
        QFile f(eventsPath());
        if (!f.open(QIODevice::ReadOnly))
            return {};
        QVariantList out;
        const QJsonArray a = QJsonDocument::fromJson(f.readAll()).array();
        for (const QJsonValue &v : a)
            out << v.toObject().toVariantMap();
        return out;
    }
    Q_INVOKABLE bool saveEvents(const QVariantList &list) const
    {
        QJsonArray a;
        for (const QVariant &v : list)
            a << QJsonObject::fromVariantMap(v.toMap());
        QDir().mkpath(QFileInfo(eventsPath()).absolutePath());
        QFile f(eventsPath());
        return f.open(QIODevice::WriteOnly | QIODevice::Truncate)
               && f.write(QJsonDocument(a).toJson(QJsonDocument::Compact)) >= 0;
    }

    // ---- alarms (~/.local/share/caspian/alarms.json): {time:"07:30", label, enabled}
    Q_INVOKABLE QVariantList loadAlarms() const
    {
        QFile f(alarmsPath());
        if (!f.open(QIODevice::ReadOnly))
            return {};
        QVariantList out;
        const QJsonArray a = QJsonDocument::fromJson(f.readAll()).array();
        for (const QJsonValue &v : a)
            out << v.toObject().toVariantMap();
        return out;
    }
    Q_INVOKABLE bool saveAlarms(const QVariantList &list) const
    {
        QJsonArray a;
        for (const QVariant &v : list)
            a << QJsonObject::fromVariantMap(v.toMap());
        QDir().mkpath(QFileInfo(alarmsPath()).absolutePath());
        QFile f(alarmsPath());
        return f.open(QIODevice::WriteOnly | QIODevice::Truncate)
               && f.write(QJsonDocument(a).toJson(QJsonDocument::Compact)) >= 0;
    }

    // ---- file manager shortcuts
    Q_INVOKABLE QVariantList places() const
    {
        struct P { const char *name, *path, *icon; };
        const QString home = QDir::homePath();
        QList<P> list = {
            { "Home", qUtf8Printable(home), "user-home" },
            { "Pictures", qUtf8Printable(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)), "folder-pictures" },
            { "Music", qUtf8Printable(QStandardPaths::writableLocation(QStandardPaths::MusicLocation)), "folder-music" },
            { "Videos", qUtf8Printable(QStandardPaths::writableLocation(QStandardPaths::MoviesLocation)), "folder-videos" },
            { "Downloads", qUtf8Printable(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)), "folder-download" },
        };
        QVariantList out;
        for (const P &p : list) {
            if (!QFileInfo(QString::fromUtf8(p.path)).isDir())
                continue;
            QVariantMap m;
            m.insert(QStringLiteral("name"), QString::fromUtf8(p.name));
            m.insert(QStringLiteral("path"), QString::fromUtf8(p.path));
            m.insert(QStringLiteral("icon"), QString::fromUtf8(p.icon));
            out << m;
        }
        // USB sticks mounted by the automount helper appear under /media/<user>.
        const QString mediaDir = QStringLiteral("/media/") + QFileInfo(home).fileName();
        for (const QString &drive : QDir(mediaDir).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            QVariantMap m;
            m.insert(QStringLiteral("name"), QStringLiteral("USB: ") + drive);
            m.insert(QStringLiteral("path"), mediaDir + QLatin1Char('/') + drive);
            m.insert(QStringLiteral("icon"), QStringLiteral("drive-removable-media"));
            out << m;
        }
        return out;
    }

    // ---- notes (plain text files)
    Q_INVOKABLE QStringList noteIds() const
    {
        QStringList ids = QDir(notesDir()).entryList({QStringLiteral("*.txt")}, QDir::Files);
        std::sort(ids.begin(), ids.end(), std::greater<QString>());
        return ids;
    }
    // Note list with what the list needs: title (first line), modified time and
    // size. Reading every file is fine at phone scale and keeps notes plain
    // text on disk (no database to corrupt).
    Q_INVOKABLE QVariantList noteIndex(const QString &query) const
    {
        const QString q = query.trimmed().toLower();
        QVariantList out;
        const QStringList ids = noteIds();
        for (const QString &id : ids) {
            QFile f(notesDir() + QLatin1Char('/') + id);
            if (!f.open(QIODevice::ReadOnly))
                continue;
            const QString text = QString::fromUtf8(f.readAll());
            QString title = text.section(QLatin1Char('\n'), 0, 0).trimmed();
            if (title.isEmpty())
                title = QObject::tr("(empty note)");
            if (!q.isEmpty() && !text.toLower().contains(q))
                continue;
            QVariantMap m;
            m.insert(QStringLiteral("id"), id);
            m.insert(QStringLiteral("title"), title);
            m.insert(QStringLiteral("snippet"),
                     text.simplified().mid(title.length(), 60).trimmed());
            m.insert(QStringLiteral("modified"),
                     QFileInfo(notesDir() + QLatin1Char('/') + id).lastModified()
                         .toString(QStringLiteral("yyyy-MM-dd HH:mm")));
            m.insert(QStringLiteral("words"), text.split(QRegularExpression(QStringLiteral("\\s+")),
                                                         Qt::SkipEmptyParts).size());
            out << m;
            if (out.size() >= 300)
                break;
        }
        return out;
    }
    Q_INVOKABLE QString newNoteId() const
    {
        return QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"))
               + QStringLiteral(".txt");
    }
    Q_INVOKABLE QString readNote(const QString &id) const
    {
        if (!validId(id)) return {};
        QFile f(notesDir() + QLatin1Char('/') + id);
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
    }
    Q_INVOKABLE bool writeNote(const QString &id, const QString &text) const
    {
        if (!validId(id)) return false;
        QDir().mkpath(notesDir());
        QFile f(notesDir() + QLatin1Char('/') + id);
        return f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(text.toUtf8()) >= 0;
    }
    Q_INVOKABLE bool removeNote(const QString &id) const
    {
        return validId(id) && QFile::remove(notesDir() + QLatin1Char('/') + id);
    }

    // ---- clock: alarm sound (freedesktop sound theme through pw-play/paplay)
    Q_INVOKABLE void alarm() const
    {
        const QString file = QStringLiteral("/usr/share/sounds/freedesktop/stereo/alarm-clock-elapsed.oga");
        if (!QFileInfo::exists(file)) return;
        for (const QString &p : {QStringLiteral("pw-play"), QStringLiteral("paplay")}) {
            if (!QStandardPaths::findExecutable(p).isEmpty()) {
                QProcess::startDetached(p, {file});
                return;
            }
        }
    }

    // =================================================================
    //  System apps: Messages, Contacts, Gallery, Monitor
    // =================================================================

    // ---- async command runner (mmcli etc.)
    void run(const QString &prog, const QStringList &args, int timeoutMs,
             const std::function<void(bool, const QString &)> &cb)
    {
        auto *p = new QProcess(this);
        auto *t = new QTimer(p);
        t->setSingleShot(true);
        connect(t, &QTimer::timeout, p, [p]() { if (p->state() != QProcess::NotRunning) p->kill(); });
        connect(p, &QProcess::finished, this, [p, cb](int code, QProcess::ExitStatus st) {
            const bool ok = st == QProcess::NormalExit && code == 0;
            const QString out = QString::fromLocal8Bit(p->readAllStandardOutput());
            p->deleteLater();
            cb(ok, out);
        });
        connect(p, &QProcess::errorOccurred, this, [p, cb](QProcess::ProcessError e) {
            if (e == QProcess::FailedToStart) { p->deleteLater(); cb(false, QString()); }
        });
        p->start(prog, args);
        t->start(timeoutMs);
    }
    static QList<int> idsIn(const QString &text, const QString &kind)
    {
        QList<int> ids;
        const QRegularExpression re(kind + QStringLiteral("(\\d+)"));
        auto it = re.globalMatch(text);
        while (it.hasNext()) {
            const int id = it.next().captured(1).toInt();
            if (!ids.contains(id)) ids << id;
        }
        std::sort(ids.begin(), ids.end(), std::greater<int>());     // newest first
        return ids;
    }
    static QString cleanNumber(const QString &number)
    {
        QString out;
        for (const QChar c : number) {
            if (c.isDigit() || c == QLatin1Char('*') || c == QLatin1Char('#')
                    || (c == QLatin1Char('+') && out.isEmpty())) out += c;
            else if (!QStringLiteral(" -()").contains(c)) return {};
        }
        return out;
    }
    static QJsonValue deepFind(const QJsonValue &v, const QString &key)
    {
        if (v.isObject()) {
            const QJsonObject o = v.toObject();
            if (o.contains(key)) return o.value(key);
            for (auto it = o.begin(); it != o.end(); ++it) {
                const QJsonValue r = deepFind(it.value(), key);
                if (!r.isUndefined()) return r;
            }
        } else if (v.isArray()) {
            const QJsonArray a = v.toArray();
            for (const QJsonValue &e : a) {
                const QJsonValue r = deepFind(e, key);
                if (!r.isUndefined()) return r;
            }
        }
        return QJsonValue(QJsonValue::Undefined);
    }
    static QString str(const QJsonValue &v)
    {
        const QString s = v.isString() ? v.toString().trimmed() : QString();
        return s == QLatin1String("--") ? QString() : s;
    }

    // ---- SMS through ModemManager
    Q_INVOKABLE void loadSms()
    {
        if (m_smsBusy) return;
        m_smsBusy = true;
        run(QStringLiteral("mmcli"), {"-m", "any", "--messaging-list-sms", "-J"}, 8000,
            [this](bool ok, const QString &out) {
            QList<int> ids = ok ? idsIn(out, QStringLiteral("/SMS/")) : QList<int>();
            if (ids.size() > 60) ids = ids.mid(0, 60);
            if (ids.isEmpty()) { m_smsBusy = false; emit smsLoaded(QVariantList()); return; }
            auto acc = std::make_shared<QVariantList>();
            auto step = std::make_shared<std::function<void(int)>>();
            std::weak_ptr<std::function<void(int)>> weak = step;
            *step = [this, ids, acc, weak](int i) {
                if (i >= ids.size()) { m_smsBusy = false; emit smsLoaded(*acc); return; }
                auto strong = weak.lock();
                run(QStringLiteral("mmcli"), {"-s", QString::number(ids.at(i)), "-J"}, 5000,
                    [this, ids, acc, strong, i](bool ok2, const QString &o2) {
                    if (ok2) {
                        QVariantMap m = parseSms(o2.toUtf8());
                        if (!m.isEmpty()) { m.insert(QStringLiteral("id"), ids.at(i)); acc->append(m); }
                    }
                    if (strong) (*strong)(i + 1);
                });
            };
            (*step)(0);
        });
    }
    static QVariantMap parseSms(const QByteArray &json)
    {
        const QJsonDocument doc = QJsonDocument::fromJson(json);
        if (!doc.isObject()) return {};
        const QJsonValue root = doc.object();
        const QString number = str(deepFind(root, QStringLiteral("number")));
        const QString text = str(deepFind(root, QStringLiteral("text")));
        const QString state = str(deepFind(root, QStringLiteral("state")));
        const QString pdu = str(deepFind(root, QStringLiteral("pdu-type")));
        if (number.isEmpty() && text.isEmpty()) return {};
        QVariantMap m;
        m.insert(QStringLiteral("number"), number);
        m.insert(QStringLiteral("text"), text);
        m.insert(QStringLiteral("state"), state);
        m.insert(QStringLiteral("incoming"), pdu == QLatin1String("deliver")
                 || state == QLatin1String("received") || state == QLatin1String("receiving"));
        const QDateTime ts = QDateTime::fromString(str(deepFind(root, QStringLiteral("timestamp"))), Qt::ISODate);
        m.insert(QStringLiteral("ts"), ts.isValid() ? double(ts.toMSecsSinceEpoch()) : 0.0);
        return m;
    }
    Q_INVOKABLE void sendSms(const QString &number, const QString &text)
    {
        const QString n = cleanNumber(number);
        if (n.isEmpty() || text.trimmed().isEmpty()) {
            emit smsSent(false, tr("Enter a valid number and a message"));
            return;
        }
        QString t = text;
        t.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
        t.replace(QLatin1Char('\''), QStringLiteral("\\'"));
        run(QStringLiteral("mmcli"),
            {"-m", "any", QStringLiteral("--messaging-create-sms=number=%1,text='%2'").arg(n, t)}, 8000,
            [this](bool ok, const QString &out) {
            const QList<int> ids = ok ? idsIn(out, QStringLiteral("/SMS/")) : QList<int>();
            if (ids.isEmpty()) { emit smsSent(false, tr("The modem refused the message")); return; }
            run(QStringLiteral("mmcli"), {"-s", QString::number(ids.first()), "--send"}, 40000,
                [this](bool ok2, const QString &) {
                emit smsSent(ok2, ok2 ? QString() : tr("The message could not be sent"));
            });
        });
    }

    // ---- start a voice call (the shell notices it and shows the call screen)
    Q_INVOKABLE void call(const QString &number)
    {
        const QString n = cleanNumber(number);
        if (n.isEmpty()) { emit callResult(tr("Invalid phone number")); return; }
        run(QStringLiteral("mmcli"),
            {"-m", "any", QStringLiteral("--voice-create-call=number=%1").arg(n)}, 8000,
            [this](bool ok, const QString &out) {
            const QList<int> ids = ok ? idsIn(out, QStringLiteral("/Call/")) : QList<int>();
            if (ids.isEmpty()) { emit callResult(tr("No modem available")); return; }
            run(QStringLiteral("mmcli"), {"-o", QString::number(ids.first()), "--start"}, 15000,
                [this](bool ok2, const QString &) {
                emit callResult(ok2 ? QString() : tr("The call could not be started"));
            });
        });
    }
    Q_INVOKABLE void openApp(const QString &which, const QString &arg)
    {
        QStringList args{which};
        if (!arg.isEmpty()) args << arg;
        QProcess::startDetached(QCoreApplication::applicationFilePath(), args);
    }

    // ---- contacts (~/.local/share/caspian/contacts.json)
    Q_INVOKABLE QVariantList loadContacts() const
    {
        QFile f(contactsPath());
        if (!f.open(QIODevice::ReadOnly)) return {};
        const QJsonArray a = QJsonDocument::fromJson(f.readAll()).array();
        QVariantList out;
        for (const QJsonValue &v : a) out << v.toObject().toVariantMap();
        std::sort(out.begin(), out.end(), [](const QVariant &x, const QVariant &y) {
            return x.toMap().value(QStringLiteral("name")).toString().compare(
                       y.toMap().value(QStringLiteral("name")).toString(), Qt::CaseInsensitive) < 0;
        });
        return out;
    }
    Q_INVOKABLE bool saveContacts(const QVariantList &list) const
    {
        QJsonArray a;
        for (const QVariant &v : list) a << QJsonObject::fromVariantMap(v.toMap());
        QDir().mkpath(QFileInfo(contactsPath()).absolutePath());
        QFile f(contactsPath());
        return f.open(QIODevice::WriteOnly | QIODevice::Truncate)
               && f.write(QJsonDocument(a).toJson(QJsonDocument::Compact)) >= 0;
    }
    // name for a phone number ("" if unknown); compares the last 9 digits
    Q_INVOKABLE QString contactName(const QString &number) const
    {
        const QString key = tail(number);
        if (key.isEmpty()) return {};
        const QVariantList all = loadContacts();
        for (const QVariant &v : all) {
            const QVariantMap m = v.toMap();
            if (tail(m.value(QStringLiteral("number")).toString()) == key)
                return m.value(QStringLiteral("name")).toString();
        }
        return {};
    }

    // ---- gallery
    Q_INVOKABLE QVariantList images() const
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
        struct Item { QString path; qint64 mtime; };
        QList<Item> found;
        QDirIterator it(dir, {"*.png", "*.jpg", "*.jpeg", "*.webp", "*.gif", "*.bmp"},
                        QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext() && found.size() < 1500) {
            it.next();
            found.append({it.filePath(), it.fileInfo().lastModified().toMSecsSinceEpoch()});
        }
        std::sort(found.begin(), found.end(), [](const Item &a, const Item &b) { return a.mtime > b.mtime; });
        QVariantList out;
        for (int i = 0; i < found.size() && i < 600; ++i) {
            QVariantMap m;
            m.insert(QStringLiteral("path"), found.at(i).path);
            m.insert(QStringLiteral("url"), QUrl::fromLocalFile(found.at(i).path).toString());
            out << m;
        }
        return out;
    }
    // only files inside the Pictures folder may be removed (to the trash)
    Q_INVOKABLE bool trash(const QString &path) const
    {
        const QString base = QFileInfo(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)).canonicalFilePath();
        const QString real = QFileInfo(path).canonicalFilePath();
        if (base.isEmpty() || real.isEmpty() || !real.startsWith(base + QLatin1Char('/'))) return false;
        return QFile::moveToTrash(real);
    }

    // ---- system monitor
    Q_INVOKABLE QVariantMap sysInfo()
    {
        QVariantMap m;
        // memory
        qint64 total = 0, avail = 0, swapT = 0, swapF = 0;
        QFile mf(QStringLiteral("/proc/meminfo"));
        if (mf.open(QIODevice::ReadOnly)) {
            const QStringList lines = QString::fromLatin1(mf.readAll()).split(QLatin1Char('\n'));
            for (const QString &l : lines) {
                const QStringList f = l.simplified().split(QLatin1Char(' '));
                if (f.size() < 2) continue;
                const qint64 kb = f.at(1).toLongLong();
                if (f.at(0) == QLatin1String("MemTotal:")) total = kb;
                else if (f.at(0) == QLatin1String("MemAvailable:")) avail = kb;
                else if (f.at(0) == QLatin1String("SwapTotal:")) swapT = kb;
                else if (f.at(0) == QLatin1String("SwapFree:")) swapF = kb;
            }
        }
        m.insert(QStringLiteral("memTotal"), humanSize(total * 1024));
        m.insert(QStringLiteral("memUsed"), humanSize((total - avail) * 1024));
        m.insert(QStringLiteral("memPct"), total > 0 ? int(100 * (total - avail) / total) : 0);
        // compressed memory: original size and what it really occupies
        const QStringList z = readTrim(QStringLiteral("/sys/block/zram0/mm_stat"))
                                  .simplified().split(QLatin1Char(' '));
        m.insert(QStringLiteral("zram"), z.size() > 2 && z.at(0).toLongLong() > 0
                 ? tr("%1 of apps held in %2").arg(humanSize(z.at(0).toLongLong()),
                                                  humanSize(z.at(2).toLongLong()))
                 : QString());
        m.insert(QStringLiteral("swapPct"), swapT > 0 ? int(100 * (swapT - swapF) / swapT) : 0);
        // cpu (usage since the previous call)
        QFile sf(QStringLiteral("/proc/stat"));
        int cpu = 0;
        if (sf.open(QIODevice::ReadOnly)) {
            const QStringList f = QString::fromLatin1(sf.readLine()).simplified().split(QLatin1Char(' '));
            if (f.size() >= 8) {
                qint64 tot = 0;
                for (int i = 1; i <= 8 && i < f.size(); ++i) tot += f.at(i).toLongLong();
                const qint64 idle = f.at(4).toLongLong() + f.at(5).toLongLong();
                if (m_prevTotal > 0 && tot > m_prevTotal)
                    cpu = int(100 - 100 * (idle - m_prevIdle) / (tot - m_prevTotal));
                m_prevTotal = tot; m_prevIdle = idle;
            }
        }
        m.insert(QStringLiteral("cpuPct"), qBound(0, cpu, 100));
        QFile lf(QStringLiteral("/proc/loadavg"));
        m.insert(QStringLiteral("load"), lf.open(QIODevice::ReadOnly)
                 ? QString::fromLatin1(lf.readAll()).split(QLatin1Char(' ')).mid(0, 3).join(QLatin1Char(' ')) : QString());
        QFile uf(QStringLiteral("/proc/uptime"));
        int up = uf.open(QIODevice::ReadOnly) ? int(QString::fromLatin1(uf.readAll()).split(QLatin1Char(' ')).value(0).toDouble()) : 0;
        m.insert(QStringLiteral("uptime"), QStringLiteral("%1 h %2 min").arg(up / 3600).arg((up / 60) % 60));
        // storage
        const QStorageInfo st(QDir::homePath());
        m.insert(QStringLiteral("diskPct"), st.bytesTotal() > 0 ? int(100 * (st.bytesTotal() - st.bytesAvailable()) / st.bytesTotal()) : 0);
        m.insert(QStringLiteral("diskText"), tr("%1 free of %2").arg(humanSize(st.bytesAvailable()), humanSize(st.bytesTotal())));
        // battery + temperature
        int bat = -1; QString batState;
        const QStringList sup = QDir(QStringLiteral("/sys/class/power_supply")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &n : sup) {
            if (readTrim(QStringLiteral("/sys/class/power_supply/%1/type").arg(n)) != QLatin1String("Battery")) continue;
            bool ok = false;
            const int c = readTrim(QStringLiteral("/sys/class/power_supply/%1/capacity").arg(n)).toInt(&ok);
            if (ok) { bat = c; batState = readTrim(QStringLiteral("/sys/class/power_supply/%1/status").arg(n)); break; }
        }
        m.insert(QStringLiteral("battery"), bat);
        m.insert(QStringLiteral("batteryState"), batState);
        double tmax = 0;
        const QStringList zones = QDir(QStringLiteral("/sys/class/thermal")).entryList({QStringLiteral("thermal_zone*")}, QDir::Dirs);
        for (const QString &z : zones)
            tmax = qMax(tmax, readTrim(QStringLiteral("/sys/class/thermal/%1/temp").arg(z)).toDouble() / 1000.0);
        m.insert(QStringLiteral("temp"), tmax > 0 ? QStringLiteral("%1 °C").arg(tmax, 0, 'f', 0) : QStringLiteral("-"));
        return m;
    }
    // own processes: memory and CPU per process, biggest memory first.
    // CPU is a delta between two calls (procfs only exposes counters).
    Q_INVOKABLE QVariantList topProcesses(int n)
    {
        struct P { int pid; qint64 rss; int cpu; QString name; };
        QList<P> list;
        const long page = sysconf(_SC_PAGESIZE);
        const long ticks = sysconf(_SC_CLK_TCK) > 0 ? sysconf(_SC_CLK_TCK) : 100;
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const double elapsedSec = m_prevSampleMs > 0 ? (now - m_prevSampleMs) / 1000.0 : 0.0;
        QHash<int, qint64> ticksNow;

        const QStringList dirs = QDir(QStringLiteral("/proc")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &d : dirs) {
            bool ok = false;
            const int pid = d.toInt(&ok);
            if (!ok || pid <= 1) continue;
            if (QFileInfo(QStringLiteral("/proc/") + d).ownerId() != getuid()) continue;
            const QStringList sm = readTrim(QStringLiteral("/proc/%1/statm").arg(d)).split(QLatin1Char(' '));
            if (sm.size() < 2) continue;
            const QString name = readTrim(QStringLiteral("/proc/%1/comm").arg(d));
            if (name.isEmpty()) continue;

            qint64 cpuTicks = 0;
            const QString stat = readTrim(QStringLiteral("/proc/%1/stat").arg(d));
            const int close = stat.lastIndexOf(QLatin1Char(')'));
            if (close > 0) {
                const QStringList f = stat.mid(close + 2).split(QLatin1Char(' '), Qt::SkipEmptyParts);
                // after the comm field: state(0) ... utime(11) stime(12)
                if (f.size() > 12)
                    cpuTicks = f.at(11).toLongLong() + f.at(12).toLongLong();
            }
            ticksNow.insert(pid, cpuTicks);
            int cpu = 0;
            if (elapsedSec > 0.05 && m_prevTicks.contains(pid)) {
                const double used = double(cpuTicks - m_prevTicks.value(pid)) / double(ticks);
                cpu = qBound(0, int(100.0 * used / elapsedSec), 100);
            }
            list.append({ pid, sm.at(1).toLongLong() * page, cpu, name });
        }
        m_prevTicks = ticksNow;
        m_prevSampleMs = now;
        std::sort(list.begin(), list.end(), [](const P &a, const P &b) { return a.rss > b.rss; });
        QVariantList out;
        for (int i = 0; i < list.size() && i < n; ++i) {
            QVariantMap m;
            m.insert(QStringLiteral("pid"), list.at(i).pid);
            m.insert(QStringLiteral("name"), list.at(i).name);
            m.insert(QStringLiteral("mem"), humanSize(list.at(i).rss));
            m.insert(QStringLiteral("cpu"), list.at(i).cpu);
            out << m;
        }
        return out;
    }
    Q_INVOKABLE bool endProcess(int pid) const
    {
        if (pid <= 1 || pid == int(getpid())) return false;
        if (QFileInfo(QStringLiteral("/proc/%1").arg(pid)).ownerId() != getuid()) return false;
        return ::kill(pid, SIGTERM) == 0;
    }

signals:
    void apkFinished(int code, const QString &message);
    void themeChanged();
    void smsLoaded(const QVariantList &messages);
    void smsSent(bool ok, const QString &error);
    void callResult(const QString &error);

private:
#ifdef CASPIAN_WITH_MULTIMEDIA
    static bool probePlaybackBackend()
    {
        // 1. Qt's own FFmpeg backend (Qt >= 6.5 usually; harmless to check)
        const QStringList pluginRoots = QCoreApplication::libraryPaths();
        for (const QString &root : pluginRoots) {
            const QString dir = root + QStringLiteral("/multimedia");
            if (QDir(dir).entryList({ QStringLiteral("*ffmpeg*") }, QDir::Files).size() > 0)
                return true;
        }
        // 2. GStreamer with real decoders (playback/ogg/wav/ffmpeg plugins)
        const QStringList bases = {
            QStringLiteral("/usr/lib/x86_64-linux-gnu"), QStringLiteral("/usr/lib/aarch64-linux-gnu"),
            QStringLiteral("/usr/lib64"), QStringLiteral("/usr/lib"),
        };
        for (const QString &base : bases) {
            const QString gst = base + QStringLiteral("/gstreamer-1.0");
            const QStringList plugins = QDir(gst).entryList({ QStringLiteral("libgst*") }, QDir::Files);
            for (const QString &p : plugins)
                if (p.contains(QLatin1String("playback")) || p.contains(QLatin1String("libav"))
                        || p.contains(QLatin1String("ogg")) || p.contains(QLatin1String("wav"))
                        || p.contains(QLatin1String("autodetect")))
                    return true;
        }
        return false;
    }
#endif
    // Exactly the file ShellSettings writes. AppConfigLocation is NOT that
    // directory: caspian-apps has no organisation set, so it resolves to
    // ~/.config/caspian-calculator. Using it made every app read a settings file
    // that never existed - the app was stuck on the default theme and a theme
    // change in Settings could not reach an open window.
    static QString settingsPath()
    {
        return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
               + QStringLiteral("/caspian/caspian-shell/settings.json");
    }
    void reloadTheme()
    {
        bool dark = true;
        QColor accent(QStringLiteral("#0078d7"));
        QFile f(settingsPath());
        if (f.open(QIODevice::ReadOnly)) {
            const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
            dark = o.value(QStringLiteral("theme")).toString() != QLatin1String("light");
            const QColor c(o.value(QStringLiteral("accent")).toString());
            if (c.isValid())
                accent = c;
        }
        if (dark == m_dark && accent == m_accent)
            return;
        qInfo("caspian-apps: theme is now %s", dark ? "dark" : "light");
        m_dark = dark;
        m_accent = accent;
        emit themeChanged();
    }

    static QString alarmsPath()
    {
        return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
               + QStringLiteral("/caspian/alarms.json");
    }
    static QString eventsPath()
    {
        return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
               + QStringLiteral("/caspian/calendar.json");
    }
    static QString contactsPath()
    {
        return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
               + QStringLiteral("/caspian/contacts.json");
    }
    static QString tail(const QString &number)
    {
        QString d;
        for (const QChar c : number) if (c.isDigit()) d += c;
        return d.right(9);
    }
    static QString readTrim(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).trimmed() : QString();
    }
    static QString notesDir()
    {
        return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
               + QStringLiteral("/caspian/notes");
    }
    static bool validId(const QString &id)
    {
        static const QRegularExpression re(QStringLiteral("^[0-9]{8}-[0-9]{6}\\.txt$"));
        return re.match(id).hasMatch();
    }

    QColor m_accent = QColor(QStringLiteral("#0078d7"));
    QFileSystemWatcher m_watch;
    QTimer m_debounce;
    bool m_smsBusy = false;
    qint64 m_prevTotal = 0;
    qint64 m_prevIdle = 0;
    qint64 m_prevSampleMs = 0;
    QHash<int, qint64> m_prevTicks;
    bool m_dark = true;
};

int main(int argc, char *argv[])
{
    const QString which = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("notes");
    struct App { const char *key, *qml, *desktop; };
    static const App apps[] = {
        {"notes", "Notes", "caspian-notes"},
        {"files", "Files", "caspian-files"},           {"clock", "Clock", "caspian-clock"},
        {"sms", "Messages", "caspian-messages"},       {"contacts", "Contacts", "caspian-contacts"},
        {"gallery", "Gallery", "caspian-gallery"},     {"monitor", "Monitor", "caspian-monitor"},
        {"music", "Music", "caspian-music"},           {"video", "Video", "caspian-video"},
        {"calendar", "Calendar", "caspian-calendar"},
    };
    const App *app = nullptr;
    for (const App &a : apps)
        if (which == QLatin1String(a.key)) app = &a;
    if (!app) {
        qWarning("usage: caspian-apps notes|files|clock|sms|contacts|gallery|monitor|music|video|calendar [arg]");
        return 2;
    }

    QGuiApplication qapp(argc, argv);
    QGuiApplication::setApplicationName(QString::fromLatin1(app->desktop));
    QGuiApplication::setDesktopFileName(QString::fromLatin1(app->desktop));

    // Selawik (Segoe-metric) is bundled with the shell: use it as the default
    // face here too, otherwise the apps look like a different OS. Missing
    // glyphs (Persian) fall back per character to the system font.
    static const char *const faces[] = {
        ":/fonts/Selawik-Light.ttf", ":/fonts/Selawik-Regular.ttf",
        ":/fonts/Selawik-Semibold.ttf", ":/fonts/Selawik-Bold.ttf",
    };
    for (const char *f : faces)
        QFontDatabase::addApplicationFont(QString::fromLatin1(f));
    {
        QFont base = QGuiApplication::font();
        base.setFamily(QStringLiteral("Selawik"));
        QGuiApplication::setFont(base);
    }

    Helper helper;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("Helper"), &helper);
    // Caspian 2.0: --light / --dark / --theme are accepted and ignored. Old
    // launchers passed them; the app now always follows the system theme, so a
    // stale entry opens the same single app instead of a lookalike twin.
    QString startArg;
    QString shotPath;
    for (int i = 2; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg == QLatin1String("--screenshot")) {
            if (i + 1 < argc)
                shotPath = QString::fromLocal8Bit(argv[++i]);   // CI: grab and quit
            continue;
        }
        if (arg == QLatin1String("--light") || arg == QLatin1String("--dark")) {
            qInfo("caspian-apps: '%s' is obsolete - the app follows the system theme",
                  qUtf8Printable(arg));
            continue;
        }
        if (arg == QLatin1String("--theme")) {
            ++i;                                  // skip its value too
            qInfo("caspian-apps: '--theme' is obsolete - the app follows the system theme");
            continue;
        }
        startArg = arg;
    }
    engine.rootContext()->setContextProperty(QStringLiteral("StartArg"), startArg);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
                     &qapp, []() { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.load(QUrl(QStringLiteral("qrc:/apps/%1.qml").arg(QLatin1String(app->qml))));

    // --screenshot <file>: let the window settle, grab it, quit. Same CI
    // contract as caspian-shell --screenshot, so every app can be reviewed
    // headlessly.
    if (!shotPath.isEmpty()) {
        // CASPIAN_SCREENSHOT_DELAY lets CI grab the window later (e.g. after a
        // theme change written to settings.json) instead of at first paint.
        int delayMs = 1400;
        if (qEnvironmentVariableIsSet("CASPIAN_SCREENSHOT_DELAY"))
            delayMs = qMax(200, qEnvironmentVariableIntValue("CASPIAN_SCREENSHOT_DELAY"));
        QTimer::singleShot(delayMs, &qapp, [&engine, shotPath]() {
            const auto windows = QGuiApplication::topLevelWindows();
            for (QWindow *w : windows) {
                if (auto *qw = qobject_cast<QQuickWindow *>(w)) {
                    qw->grabWindow().save(shotPath);
                    break;
                }
            }
            QCoreApplication::quit();
        });
    }
    return qapp.exec();
}

#include "main.moc"
