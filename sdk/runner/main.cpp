// caspian-run: runs one Caspian app (an installed id or a project folder).
//   caspian-run <id|folder> [--watch] [--screenshot file.png]
//   caspian-run --install file.capp
#include <QtCore>
#include <QColor>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QGuiApplication>
#include <QJSValue>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlNetworkAccessManagerFactory>
#include <QQuickWindow>
#include <QQmlEngine>
#include <QSocketNotifier>
#include <QTimer>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#ifdef __linux__
#include <linux/joystick.h>
#endif
#ifdef CASPIAN_HAVE_AUDIO
#include <QSoundEffect>
#include <QMediaPlayer>
#include <QAudioOutput>
#endif
#ifdef CASPIAN_HAVE_DBUS
#include <QDBusConnection>
#include <QDBusMessage>
#endif

static QString dataRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
}

// Values coming from QML may still be wrapped in a QJSValue.
static QVariant plain(const QVariant &v)
{
    return v.userType() == qMetaTypeId<QJSValue>() ? v.value<QJSValue>().toVariant() : v;
}

struct Manifest {
    QString id, name, version, dir;
    QStringList permissions;
    bool rtl = false;
    bool has(const char *p) const { return permissions.contains(QLatin1String(p)); }
};

static bool loadManifest(const QString &dir, Manifest &m)
{
    QFile f(dir + "/app.json");
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning("caspian-run: no app.json in %s", qPrintable(dir));
        return false;
    }
    QJsonParseError err;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll(), &err).object();
    static const QRegularExpression idRe("^[a-z0-9][a-z0-9._-]{1,63}$");
    m.id = o.value("id").toString();
    if (!idRe.match(m.id).hasMatch() || m.id.contains("..")) {
        qWarning("caspian-run: app.json has no valid \"id\" %s", qPrintable(err.errorString()));
        return false;
    }
    m.name = o.value("name").toString(m.id);
    m.version = o.value("version").toString("1.0");
    m.rtl = o.value("rtl").toBool();
    if (o.value("apiLevel").toInt(1) > 1) {
        qWarning("caspian-run: %s needs a newer Caspian API", qPrintable(m.id));
        return false;
    }
    for (const QJsonValue &v : o.value("permissions").toArray())
        m.permissions << v.toString();
    m.dir = dir;
    return true;
}

// ---- Ui: theme and layout unit, follows the shell's settings ----------
class Ui : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool dark MEMBER m_dark NOTIFY changed)
    Q_PROPERTY(QColor accent MEMBER m_accent NOTIFY changed)
    Q_PROPERTY(bool rtl MEMBER m_rtl CONSTANT)
    Q_PROPERTY(qreal unit MEMBER m_unit NOTIFY changed)
public:
    explicit Ui(bool rtl) : m_rtl(rtl)
    {
        QFile f(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                + "/caspian/caspian-shell/settings.json");
        if (f.open(QIODevice::ReadOnly)) {
            const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
            m_dark = o.value("theme").toString() != "light";
            const QColor c(o.value("accent").toString());
            if (c.isValid())
                m_accent = c;
        }
    }
signals:
    void changed();
private:
    bool m_dark = true, m_rtl;
    QColor m_accent{"#0078d7"};
    qreal m_unit = 24;
};

class AppInfo : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString id MEMBER m_id CONSTANT)
    Q_PROPERTY(QString name MEMBER m_name CONSTANT)
    Q_PROPERTY(QString version MEMBER m_version CONSTANT)
    Q_PROPERTY(QString dir MEMBER m_dir CONSTANT)
public:
    explicit AppInfo(const Manifest &m)
        : m_id(m.id), m_name(m.name), m_version(m.version), m_dir(m.dir) {}
private:
    QString m_id, m_name, m_version, m_dir;
};

// ---- Storage: small key/value store, one JSON file per app ------------
class Storage : public QObject
{
    Q_OBJECT
public:
    explicit Storage(const QString &dir) : m_path(dir + "/storage.json")
    {
        QFile f(m_path);
        if (f.open(QIODevice::ReadOnly))
            m_obj = QJsonDocument::fromJson(f.readAll()).object();
    }
    Q_INVOKABLE bool save(const QString &key, const QVariant &value)
    {
        m_obj.insert(key, QJsonValue::fromVariant(plain(value)));
        return flush();
    }
    Q_INVOKABLE QVariant load(const QString &key, const QVariant &fallback = {}) const
    {
        return m_obj.contains(key) ? m_obj.value(key).toVariant() : plain(fallback);
    }
    Q_INVOKABLE bool remove(const QString &key)
    {
        m_obj.remove(key);
        return flush();
    }
    Q_INVOKABLE QStringList keys() const { return m_obj.keys(); }
private:
    bool flush()
    {
        QDir().mkpath(QFileInfo(m_path).absolutePath());
        QSaveFile f(m_path);  // atomic: a power cut never leaves half a file
        if (!f.open(QIODevice::WriteOnly))
            return false;
        f.write(QJsonDocument(m_obj).toJson(QJsonDocument::Compact));
        return f.commit();
    }
    QString m_path;
    QJsonObject m_obj;
};

// ---- Files: the app's own folder is free; the rest needs "files" ------
class Files : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString home READ home CONSTANT)
public:
    Files(const QString &dir, bool anywhere) : m_dir(dir), m_anywhere(anywhere) {}
    QString home() const { return QDir::homePath(); }
    Q_INVOKABLE QVariantList list(const QString &path) const
    {
        QVariantList out;
        const QString p = resolve(path);
        if (p.isEmpty())
            return out;
        const auto entries = QDir(p).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot,
                                                   QDir::DirsFirst | QDir::Name);
        for (const QFileInfo &i : entries)
            out << QVariantMap{{"name", i.fileName()}, {"path", i.absoluteFilePath()},
                               {"isDir", i.isDir()}, {"size", i.size()}};
        return out;
    }
    Q_INVOKABLE QString read(const QString &path) const
    {
        QFile f(resolve(path));
        if (f.fileName().isEmpty() || f.size() > 4 * 1024 * 1024 || !f.open(QIODevice::ReadOnly))
            return {};
        return QString::fromUtf8(f.readAll());
    }
    Q_INVOKABLE bool write(const QString &path, const QString &text) const
    {
        const QString p = resolve(path);
        if (p.isEmpty())
            return false;
        QDir().mkpath(QFileInfo(p).absolutePath());
        QSaveFile f(p);
        if (!f.open(QIODevice::WriteOnly))
            return false;
        f.write(text.toUtf8());
        return f.commit();
    }
    Q_INVOKABLE bool exists(const QString &path) const
    {
        const QString p = resolve(path);
        return !p.isEmpty() && QFileInfo::exists(p);
    }
    Q_INVOKABLE bool remove(const QString &path) const
    {
        const QString p = resolve(path);
        return !p.isEmpty() && QFile::remove(p);
    }
private:
    QString resolve(QString path) const
    {
        if (path.startsWith("~/"))
            path = QDir::homePath() + path.mid(1);
        const QString base = m_dir + "/files";
        const QString full = QDir::cleanPath(QDir::isAbsolutePath(path) ? path : base + '/' + path);
        if (m_anywhere || full == base || full.startsWith(base + '/'))
            return full;
        qWarning("caspian: add \"files\" to permissions in app.json to reach %s", qPrintable(full));
        return {};
    }
    QString m_dir;
    bool m_anywhere;
};

class Notify : public QObject
{
    Q_OBJECT
public:
    Notify(const Manifest &m) : m_name(m.name), m_allowed(m.has("notifications")) {}
    Q_INVOKABLE void show(const QString &title, const QString &body = {})
    {
        if (!m_allowed) {
            qWarning("caspian: add \"notifications\" to permissions in app.json");
            return;
        }
#ifdef CASPIAN_HAVE_DBUS
        QDBusMessage msg = QDBusMessage::createMethodCall(
            "org.freedesktop.Notifications", "/org/freedesktop/Notifications",
            "org.freedesktop.Notifications", "Notify");
        msg << m_name << 0u << QString() << title << body << QStringList() << QVariantMap() << -1;
        QDBusConnection::sessionBus().send(msg);
#else
        qInfo("notification: %s - %s", qPrintable(title), qPrintable(body));
#endif
    }
private:
    QString m_name;
    bool m_allowed;
};

// ---- Db: SQLite database of this app, free for every app --------------
// Db.query("SELECT * FROM notes WHERE done = ?", [0])  -> [{id, text, ...}, ...]
// Db.run("INSERT INTO notes(text) VALUES (?)", ["hi"]) -> rows changed
// Calls are synchronous: keep them short (a few milliseconds).
class Db : public QObject
{
    Q_OBJECT
public:
    explicit Db(const QString &file, QObject *parent = nullptr)
        : QObject(parent), m_file(file)
    {
        m_name = QStringLiteral("caspian-db-") + QString::number(quintptr(this));
    }
    ~Db() override
    {
        if (QSqlDatabase::contains(m_name)) {
            {
                QSqlDatabase d = QSqlDatabase::database(m_name);
                d.close();
            }
            QSqlDatabase::removeDatabase(m_name);
        }
    }
    Q_INVOKABLE QVariantList query(const QString &sql, const QVariantList &params = {})
    {
        QVariantList rows;
        QSqlQuery q(connection());
        if (!prepare(q, sql, params))
            return rows;
        while (q.next()) {
            QVariantMap row;
            const QSqlRecord r = q.record();
            for (int i = 0; i < r.count(); ++i)
                row.insert(r.fieldName(i), r.value(i));
            rows << row;
        }
        return rows;
    }
    Q_INVOKABLE int run(const QString &sql, const QVariantList &params = {})
    {
        QSqlQuery q(connection());
        return prepare(q, sql, params) ? q.numRowsAffected() : -1;
    }
    Q_INVOKABLE qlonglong lastId()
    {
        QSqlQuery q(connection());
        return q.exec("SELECT last_insert_rowid()") && q.next() ? q.value(0).toLongLong() : 0;
    }
private:
    QSqlDatabase connection()
    {
        if (!QSqlDatabase::contains(m_name)) {
            QDir().mkpath(QFileInfo(m_file).absolutePath());
            QSqlDatabase d = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_name);
            d.setDatabaseName(m_file);
            if (!d.open())
                qWarning("caspian db: %s", qPrintable(d.lastError().text()));
        }
        return QSqlDatabase::database(m_name);
    }
    bool prepare(QSqlQuery &q, const QString &sql, const QVariantList &params)
    {
        if (!q.prepare(sql)) {
            qWarning("caspian db: %s", qPrintable(q.lastError().text()));
            return false;
        }
        for (const QVariant &v : params)
            q.addBindValue(plain(v));
        if (!q.exec()) {
            qWarning("caspian db: %s", qPrintable(q.lastError().text()));
            return false;
        }
        return true;
    }
    QString m_file, m_name;
};

// ---- Backend: optional Python or C++ process, one JSON object per line -

// ---- sandbox for backends (bubblewrap) ----------------------------------
// Each Python/C++ backend runs in its own mount, process and network namespace.
// It sees the system files read-only, its own app folder and its own data
// folder. Without "files" it cannot see the home folder; without "network" it
// has no network at all. If bubblewrap cannot run here, the backend runs
// without the sandbox and Backend.sandboxed is false.
static bool bwrapWorks()
{
    static const bool ok = [] {
        const QString bwrap = QStandardPaths::findExecutable("bwrap");
        if (bwrap.isEmpty())
            return false;
        if (qEnvironmentVariableIntValue("CASPIAN_NO_SANDBOX") == 1)
            return false;
        QProcess p;
        p.start(bwrap, { "--ro-bind", "/", "/", "true" });
        return p.waitForFinished(3000) && p.exitCode() == 0;
    }();
    return ok;
}

static QStringList sandboxArgs(const Manifest &m, const QString &sdk, const QString &data)
{
    QStringList a = { "--die-with-parent", "--new-session", "--unshare-pid", "--unshare-ipc",
                      "--unshare-uts", "--unshare-cgroup-try", "--proc", "/proc", "--dev", "/dev",
                      "--tmpfs", "/tmp" };
    for (const char *d : { "/usr", "/bin", "/sbin", "/lib", "/lib64", "/etc" })
        a << "--ro-bind-try" << d << d;
    a << "--ro-bind-try" << "/sys" << "/sys";
    a << "--ro-bind" << m.dir << m.dir;
    a << "--bind" << data << data;
    a << "--ro-bind-try" << sdk << sdk;
    if (m.has("files")) {
        const QString home = QDir::homePath();
        a << "--bind" << home << home;
        a << "--bind-try" << "/media" << "/media";
    }
    if (!m.has("network"))
        a << "--unshare-net";
    return a;
}

class Backend : public QObject
{
    Q_OBJECT
public:
    Backend(const Manifest &m, const QString &sdk, const QString &data)
        : m_app(m), m_sdk(sdk), m_data(data) {}
    ~Backend() override { stop(); }

    Q_PROPERTY(bool sandboxed READ sandboxed CONSTANT)
    bool sandboxed() const { return bwrapWorks(); }

    Q_INVOKABLE void call(const QString &method, const QVariant &args = {},
                          const QJSValue &callback = {})
    {
        if (!m_app.has("backend"))
            return reply(callback, {}, "add \"backend\" to permissions in app.json");
        if (!start())
            return reply(callback, {}, "this app has no backend that runs on this machine");
        const int id = ++m_next;
        m_pending.insert(id, callback);
        const QJsonObject o{{"id", id}, {"method", method},
                            {"args", QJsonValue::fromVariant(plain(args))}};
        m_proc->write(QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n');
    }
    void stop()
    {
        if (!m_proc)
            return;
        QProcess *p = m_proc;
        m_proc = nullptr;
        p->disconnect(this);
        p->closeWriteChannel();          // the backend ends at end of input
        if (!p->waitForFinished(800)) {
            p->kill();
            p->waitForFinished(500);
        }
        delete p;
        m_pending.clear();
    }
signals:
    void event(const QString &name, const QVariant &data);
private:
    bool start()
    {
        if (m_proc)
            return true;
        QString program, arch = QSysInfo::currentCpuArchitecture();
        if (arch == "arm64")
            arch = "aarch64";
        QStringList argv;
        const QString py = m_app.dir + "/backend/main.py";
        const QString native = m_app.dir + "/bin/" + arch + "/backend";
        if (QFileInfo::exists(native)) {
            program = native;
        } else if (QFileInfo::exists(py)) {
            program = QStandardPaths::findExecutable("python3");
            argv << "-u" << "-B" << py;
        }
        if (program.isEmpty())
            return false;
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert("PYTHONPATH", m_sdk + "/python:" + m_app.dir + "/backend/lib");
        env.insert("CASPIAN_APP_DIR", m_app.dir);
        env.insert("CASPIAN_APP_DATA", m_data);
        QDir().mkpath(m_data);
        m_proc = new QProcess(this);
        m_proc->setProcessEnvironment(env);
        m_proc->setWorkingDirectory(m_app.dir);
        if (bwrapWorks()) {
            // The backend program and its arguments run inside the sandbox.
            argv = sandboxArgs(m_app, m_sdk, m_data) << "--chdir" << m_app.dir << "--"
                                                    << program << argv;
            program = QStandardPaths::findExecutable("bwrap");
        }
        m_proc->setProcessChannelMode(QProcess::ForwardedErrorChannel);
        connect(m_proc, &QProcess::readyReadStandardOutput, this, &Backend::onOutput);
        connect(m_proc, &QProcess::finished, this, [this]() {
            const auto pending = m_pending;
            m_pending.clear();
            m_proc->deleteLater();
            m_proc = nullptr;            // the next call starts it again
            for (const QJSValue &cb : pending)
                reply(cb, {}, "the backend stopped");
        });
        m_proc->start(program, argv);
        if (!m_proc->waitForStarted(5000)) {
            delete m_proc;
            m_proc = nullptr;
            return false;
        }
        return true;
    }
    void onOutput()
    {
        while (m_proc && m_proc->canReadLine()) {
            const QJsonObject o = QJsonDocument::fromJson(m_proc->readLine()).object();
            if (o.contains("event")) {
                emit event(o.value("event").toString(), o.value("data").toVariant());
                continue;
            }
            const int id = o.value("id").toInt();
            if (m_pending.contains(id))
                reply(m_pending.take(id), o.value("result").toVariant(),
                      o.value("error").toString());
        }
    }
    void reply(QJSValue cb, const QVariant &result, const QString &error)
    {
        if (!error.isEmpty())
            qWarning("caspian backend: %s", qPrintable(error));
        QJSEngine *js = qjsEngine(this);
        if (!cb.isCallable() || !js)
            return;
        const QJSValue r = cb.call({js->toScriptValue(result),
                                    error.isEmpty() ? QJSValue(QJSValue::NullValue)
                                                    : QJSValue(error)});
        if (r.isError())
            qWarning("caspian: error in callback: %s", qPrintable(r.toString()));
    }
    Manifest m_app;
    QString m_sdk, m_data;
    QProcess *m_proc = nullptr;
    QHash<int, QJSValue> m_pending;
    int m_next = 0;
};

// ---- Audio: sound effects (WAV) and music (any format Qt can play) ----
// Files must live inside the app folder. Without Qt Multimedia, the calls do nothing
// and Audio.available is false.
class Audio : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
public:
    explicit Audio(const Manifest &m) : m_dir(QDir(m.dir).canonicalPath()) {}
    ~Audio() override { stopAll(); }

    bool available() const
    {
#ifdef CASPIAN_HAVE_AUDIO
        return true;
#else
        return false;
#endif
    }

    Q_INVOKABLE bool playSound(const QString &path, double volume = 1.0)
    {
#ifdef CASPIAN_HAVE_AUDIO
        const QString file = resolve(path);
        if (file.isEmpty())
            return false;
        auto &fx = m_sfx[file];
        if (!fx) {
            fx.reset(new QSoundEffect);
            fx->setSource(QUrl::fromLocalFile(file));
        }
        fx->setVolume(qBound(0.0, volume, 1.0));
        fx->play();
        return true;
#else
        Q_UNUSED(path) Q_UNUSED(volume)
        return false;
#endif
    }

    Q_INVOKABLE bool playMusic(const QString &path, bool loop = true, double volume = 0.6)
    {
#ifdef CASPIAN_HAVE_AUDIO
        const QString file = resolve(path);
        if (file.isEmpty())
            return false;
        if (!m_music) {
            m_out = new QAudioOutput(this);
            m_music = new QMediaPlayer(this);
            m_music->setAudioOutput(m_out);
        }
        m_out->setVolume(qBound(0.0, volume, 1.0));
        m_music->setLoops(loop ? QMediaPlayer::Infinite : 1);
        m_music->setSource(QUrl::fromLocalFile(file));
        m_music->play();
        return true;
#else
        Q_UNUSED(path) Q_UNUSED(loop) Q_UNUSED(volume)
        return false;
#endif
    }

    Q_INVOKABLE void stopMusic()
    {
#ifdef CASPIAN_HAVE_AUDIO
        if (m_music)
            m_music->stop();
#endif
    }

    Q_INVOKABLE void stopAll()
    {
#ifdef CASPIAN_HAVE_AUDIO
        for (auto &fx : m_sfx)
            if (fx)
                fx->stop();
        stopMusic();
#endif
    }

private:
    // Only files inside the app folder; no ".." escapes, no links out.
    QString resolve(const QString &rel) const
    {
        if (rel.isEmpty() || rel.startsWith(QLatin1Char('/')))
            return {};
        const QString file = QFileInfo(m_dir + QLatin1Char('/') + rel).canonicalFilePath();
        if (file.isEmpty() || !file.startsWith(m_dir + QLatin1Char('/')))
            return {};
        return file;
    }

    QString m_dir;
#ifdef CASPIAN_HAVE_AUDIO
    QHash<QString, std::shared_ptr<QSoundEffect>> m_sfx;
    QMediaPlayer *m_music = nullptr;
    QAudioOutput *m_out = nullptr;
#endif
};

// ---- Gamepad: Linux joystick devices (/dev/input/js0..3), read directly ----
// Works with USB and Bluetooth pads that the kernel exposes as joysticks.
// Hot-plugging is handled by retrying every two seconds.
class Gamepad : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
public:
    Gamepad()
    {
        m_retry.setInterval(2000);
        connect(&m_retry, &QTimer::timeout, this, &Gamepad::open);
        m_retry.start();
        open();
    }
    ~Gamepad() override { close(); }

    bool connected() const { return m_fd >= 0; }

signals:
    void connectedChanged();
    void button(int number, bool pressed);
    void axis(int number, double value);   // -1.0 .. 1.0

private:
    void open()
    {
#ifdef __linux__
        if (m_fd >= 0)
            return;
        for (int i = 0; i < 4; ++i) {
            const QString path = QStringLiteral("/dev/input/js%1").arg(i);
            const int fd = ::open(qPrintable(path), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
            if (fd < 0)
                continue;
            m_fd = fd;
            m_notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
            connect(m_notifier, &QSocketNotifier::activated, this, &Gamepad::read);
            emit connectedChanged();
            return;
        }
#endif
    }

    void close()
    {
        if (m_fd < 0)
            return;
        delete m_notifier;
        m_notifier = nullptr;
        ::close(m_fd);
        m_fd = -1;
        emit connectedChanged();
    }

    void read()
    {
#ifdef __linux__
        js_event e;
        ssize_t n;
        while ((n = ::read(m_fd, &e, sizeof e)) == static_cast<ssize_t>(sizeof e)) {
            if (e.type & JS_EVENT_INIT)      // the state sent when the device opens
                continue;
            if (e.type & JS_EVENT_BUTTON)
                emit button(e.number, e.value != 0);
            else if (e.type & JS_EVENT_AXIS)
                emit axis(e.number, e.value / 32767.0);
        }
        if (n < 0 && errno != EAGAIN)        // unplugged
            close();
#endif
    }

    int m_fd = -1;
    QSocketNotifier *m_notifier = nullptr;
    QTimer m_retry;
};

// ---- network only with the "network" permission ------------------------
class Nam : public QNetworkAccessManager
{
    Q_OBJECT
public:
    Nam(bool allowed, QObject *parent) : QNetworkAccessManager(parent), m_allowed(allowed) {}
protected:
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &req, QIODevice *body) override
    {
        const QString s = req.url().scheme();
        if (!m_allowed && (s == "http" || s == "https" || s == "ftp")) {
            qWarning("caspian: add \"network\" to permissions in app.json");
            return QNetworkAccessManager::createRequest(op, QNetworkRequest(QUrl("denied:")), body);
        }
        return QNetworkAccessManager::createRequest(op, req, body);
    }
private:
    bool m_allowed;
};
class NamFactory : public QQmlNetworkAccessManagerFactory
{
public:
    explicit NamFactory(bool allowed) : m_allowed(allowed) {}
    QNetworkAccessManager *create(QObject *parent) override { return new Nam(m_allowed, parent); }
private:
    bool m_allowed;
};

// ---- the "install this .capp?" window ----------------------------------
class Installer : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap info MEMBER m_info CONSTANT)
    Q_PROPERTY(QString error MEMBER m_error CONSTANT)
public:
    Installer(const QString &tool, const QString &file) : m_tool(tool), m_file(file)
    {
        QProcess p;
        p.start("python3", {m_tool, "info", "--json", m_file});
        p.waitForFinished(30000);
        m_info = QJsonDocument::fromJson(p.readAllStandardOutput()).object().toVariantMap();
        if (m_info.isEmpty())
            m_error = QString::fromUtf8(p.readAllStandardError()).trimmed();
    }
    Q_INVOKABLE void install(bool allowUnsigned)
    {
        auto *p = new QProcess(this);
        connect(p, &QProcess::finished, this, [this, p](int code, QProcess::ExitStatus st) {
            emit finished(code == 0 && st == QProcess::NormalExit,
                          QString::fromUtf8(p->readAllStandardError()).trimmed());
            p->deleteLater();
        });
        QStringList args{m_tool, "install", m_file};
        if (allowUnsigned)
            args << "--allow-unsigned";
        p->start("python3", args);
    }
signals:
    void finished(bool ok, const QString &message);
private:
    QString m_tool, m_file, m_error;
    QVariantMap m_info;
};

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QStringList args = app.arguments().mid(1);
    const bool watch = args.removeAll("--watch") > 0;
    QString shot;
    const int si = args.indexOf("--screenshot");
    if (si >= 0 && si + 1 < args.size()) {
        shot = args.at(si + 1);
        args.remove(si, 2);
    }
    const bool installing = args.value(0) == "--install";
    if (args.size() != (installing ? 2 : 1)) {
        qWarning("usage: caspian-run <app-id|folder> [--watch] | --install file.capp");
        return 2;
    }

    // <prefix>/bin/caspian-run -> <prefix>/share/caspian/sdk (CASPIAN_SDK overrides)
    QString sdk = qEnvironmentVariable("CASPIAN_SDK");
    if (sdk.isEmpty())
        sdk = QDir::cleanPath(app.applicationDirPath() + "/../share/caspian/sdk");

    Manifest m;
    if (!installing) {
        QString dir = args.at(0);
        if (!QFileInfo(dir + "/app.json").exists())
            dir = dataRoot() + "/caspian-apps/" + args.at(0);
        if (!loadManifest(QDir(dir).absolutePath(), m))
            return 1;
    }
    const QString appId = installing ? QStringLiteral("caspian-installer") : "capp." + m.id;
    QGuiApplication::setApplicationName(appId);
    QGuiApplication::setDesktopFileName(appId);

    const QString data = dataRoot() + "/caspian-data/" + (m.id.isEmpty() ? "installer" : m.id);
    Ui ui(m.rtl);
    AppInfo info(m);
    Storage storage(data);
    Files files(data, m.has("files"));
    Notify notify(m);
    Backend backend(m, sdk, data);
    Db database(data + "/app.db");
    NamFactory nam(m.has("network"));
    std::unique_ptr<Installer> installer;

    QQmlApplicationEngine engine;
    engine.addImportPath(sdk + "/qml");
    engine.setNetworkAccessManagerFactory(&nam);
    QQmlContext *ctx = engine.rootContext();
    ctx->setContextProperty("Ui", &ui);
    ctx->setContextProperty("App", &info);
    ctx->setContextProperty("Storage", &storage);
    ctx->setContextProperty("Files", &files);
    ctx->setContextProperty("Notify", &notify);
    ctx->setContextProperty("Backend", &backend);
    ctx->setContextProperty("Db", &database);
    Audio audio(m);
    Gamepad gamepad;
    ctx->setContextProperty("Audio", &audio);
    ctx->setContextProperty("Gamepad", &gamepad);
    qmlRegisterSingletonInstance("Caspian", 1, 0, "Audio", &audio);
    qmlRegisterSingletonInstance("Caspian", 1, 0, "Gamepad", &gamepad);

    QUrl url;
    if (installing) {
        installer.reset(new Installer(QDir(app.applicationDirPath()).filePath("caspian"),
                                      QFileInfo(args.at(1)).absoluteFilePath()));
        ctx->setContextProperty("Setup", installer.get());
        url = QUrl::fromLocalFile(sdk + "/qml/Installer.qml");
    } else {
        url = QUrl::fromLocalFile(m.dir + "/ui/main.qml");
    }
    engine.load(url);
    if (engine.rootObjects().isEmpty() && !watch)
        return 1;

    // --watch: reload the window (and restart the backend) on every save
    QFileSystemWatcher watcher;
    QTimer reload;
    reload.setSingleShot(true);
    reload.setInterval(250);
    auto rescan = [&]() {
        QDirIterator it(m.dir, QDir::AllEntries | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        QStringList paths{m.dir};
        while (it.hasNext())
            paths << it.next();
        watcher.addPaths(paths);
    };
    if (watch && !installing) {
        rescan();
        QObject::connect(&watcher, &QFileSystemWatcher::fileChanged, &reload,
                         qOverload<>(&QTimer::start));
        QObject::connect(&watcher, &QFileSystemWatcher::directoryChanged, &reload,
                         qOverload<>(&QTimer::start));
        QObject::connect(&reload, &QTimer::timeout, &app, [&]() {
            qInfo("caspian-run: reloading");
            backend.stop();
            const auto roots = engine.rootObjects();
            for (QObject *o : roots)
                delete o;
            engine.clearComponentCache();
            engine.load(url);
            rescan();
        });
    }

    if (!shot.isEmpty()) {
        QTimer::singleShot(qMax(1500, qEnvironmentVariableIntValue("CASPIAN_SCREENSHOT_DELAY")),
                           &app, [&]() {
            for (QWindow *w : QGuiApplication::topLevelWindows())
                if (auto *qw = qobject_cast<QQuickWindow *>(w)) {
                    qw->grabWindow().save(shot);
                    break;
                }
            QCoreApplication::quit();
        });
    }
    return app.exec();
}

#include "main.moc"
