#include "NetworkService.h"

#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <algorithm>

NetworkService::NetworkService(QObject *parent) : QObject(parent)
{
    m_available = !QStandardPaths::findExecutable(QStringLiteral("nmcli")).isEmpty();
}

QString NetworkService::activeSsid() const
{
    for (const QVariant &v : m_networks) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("active")).toBool())
            return m.value(QStringLiteral("ssid")).toString();
    }
    return {};
}

void NetworkService::setBusy(bool on)
{
    if (on == m_busy)
        return;
    m_busy = on;
    emit busyChanged();
}

QStringList NetworkService::splitTerse(const QString &line)
{
    QStringList fields;
    QString cur;
    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (c == QLatin1Char('\\') && i + 1 < line.size()) {
            cur += line.at(++i);
        } else if (c == QLatin1Char(':')) {
            fields << cur;
            cur.clear();
        } else {
            cur += c;
        }
    }
    fields << cur;
    return fields;
}

QVariantList NetworkService::parseWifiList(const QString &terse, const QStringList &known)
{
    QList<QVariantMap> found;
    const QStringList lines = terse.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        const QStringList f = splitTerse(line);
        if (f.size() < 4)
            continue;
        const QString ssid = f.at(1);
        if (ssid.trimmed().isEmpty())
            continue;                       // hidden network
        const int signal = qBound(0, f.at(2).toInt(), 100);
        const QString sec = f.at(3).trimmed();
        QVariantMap m;
        m.insert(QStringLiteral("ssid"), ssid);
        m.insert(QStringLiteral("signal"), signal);
        m.insert(QStringLiteral("bars"), signal <= 0 ? 0 : qMin(4, (signal + 24) / 25));
        m.insert(QStringLiteral("secure"), !(sec.isEmpty() || sec == QLatin1String("--")));
        m.insert(QStringLiteral("security"), sec == QLatin1String("--") ? QString() : sec);
        m.insert(QStringLiteral("active"), f.at(0).trimmed() == QLatin1String("*"));
        m.insert(QStringLiteral("known"), known.contains(ssid));

        bool merged = false;
        for (QVariantMap &e : found) {
            if (e.value(QStringLiteral("ssid")).toString() != ssid)
                continue;
            merged = true;
            const bool eActive = e.value(QStringLiteral("active")).toBool();
            const bool mActive = m.value(QStringLiteral("active")).toBool();
            if (mActive || (!eActive && signal > e.value(QStringLiteral("signal")).toInt()))
                e = m;
            break;
        }
        if (!merged)
            found.append(m);
    }
    std::sort(found.begin(), found.end(), [](const QVariantMap &a, const QVariantMap &b) {
        const bool aa = a.value(QStringLiteral("active")).toBool();
        const bool ba = b.value(QStringLiteral("active")).toBool();
        if (aa != ba) return aa;
        const int as = a.value(QStringLiteral("signal")).toInt();
        const int bs = b.value(QStringLiteral("signal")).toInt();
        if (as != bs) return as > bs;
        return a.value(QStringLiteral("ssid")).toString().compare(
                   b.value(QStringLiteral("ssid")).toString(), Qt::CaseInsensitive) < 0;
    });
    QVariantList out;
    for (const QVariantMap &m : found)
        out.append(m);
    return out;
}

void NetworkService::runNmcli(const QStringList &args, int timeoutMs, const Callback &cb)
{
    auto *p = new QProcess(this);
    auto *t = new QTimer(p);
    t->setSingleShot(true);
    connect(t, &QTimer::timeout, p, [p]() {
        if (p->state() != QProcess::NotRunning)
            p->kill();
    });
    connect(p, &QProcess::finished, this,
            [p, cb](int code, QProcess::ExitStatus st) {
        const bool ok = st == QProcess::NormalExit && code == 0;
        const QString out = QString::fromLocal8Bit(p->readAllStandardOutput());
        const QString err = QString::fromLocal8Bit(p->readAllStandardError()).trimmed();
        p->deleteLater();
        cb(ok, out, err);
    });
    connect(p, &QProcess::errorOccurred, this,
            [p, cb](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            p->deleteLater();
            cb(false, QString(), QObject::tr("nmcli could not be started"));
        }
    });
    p->start(QStringLiteral("nmcli"), args);
    t->start(timeoutMs);
}

void NetworkService::scan()
{
    if (!m_available || m_scanning)
        return;
    m_scanning = true;
    emit scanningChanged();
    runNmcli({"-t", "-f", "NAME,TYPE", "connection", "show"}, 8000,
             [this](bool ok, const QString &out, const QString &) {
        m_known.clear();
        if (ok) {
            const QStringList lines = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            for (const QString &line : lines) {
                const QStringList f = splitTerse(line);
                if (f.size() >= 2 && (f.at(1).contains(QLatin1String("wireless"))
                                      || f.at(1) == QLatin1String("wifi")))
                    m_known << f.at(0);
            }
        }
        runNmcli({"-t", "-f", "IN-USE,SSID,SIGNAL,SECURITY", "device", "wifi", "list",
                  "--rescan", "yes"}, 20000,
                 [this](bool ok2, const QString &out2, const QString &) {
            if (ok2) {
                m_networks = parseWifiList(out2, m_known);
                emit networksChanged();
            }
            m_scanning = false;
            emit scanningChanged();
        });
    });
}

void NetworkService::refreshActive()
{
    // Same list query as scan() but WITHOUT `--rescan yes`, so nmcli returns
    // its cached scan results in milliseconds instead of kicking off a 2-4 s
    // hardware scan. This is what the status bar polls every ~20 s.
    if (!m_available || m_scanning)
        return;
    runNmcli({"-t", "-f", "IN-USE,SSID,SIGNAL,SECURITY", "device", "wifi", "list"},
             5000, [this](bool ok, const QString &out, const QString &) {
        if (!ok)
            return;
        m_networks = parseWifiList(out, m_known);
        emit networksChanged();
    });
}

void NetworkService::connectTo(const QString &ssid, const QString &password)
{
    if (!m_available || m_busy || ssid.isEmpty())
        return;
    setBusy(true);
    QStringList args;
    if (password.isEmpty() && m_known.contains(ssid)) {
        args = {"-w", "30", "connection", "up", "id", ssid};
    } else {
        args = {"-w", "30", "device", "wifi", "connect", ssid};
        if (!password.isEmpty())
            args << "password" << password;
    }
    runNmcli(args, 45000, [this, ssid](bool ok, const QString &, const QString &err) {
        setBusy(false);
        emit connectFinished(ok, ssid,
                             ok ? QString() : (err.isEmpty() ? tr("Could not connect") : err));
        m_scanning = false;
        scan();
    });
}

void NetworkService::disconnectActive()
{
    const QString ssid = activeSsid();
    if (!m_available || m_busy || ssid.isEmpty())
        return;
    setBusy(true);
    runNmcli({"connection", "down", "id", ssid}, 15000,
             [this](bool, const QString &, const QString &) {
        setBusy(false);
        m_scanning = false;
        scan();
    });
}

void NetworkService::forget(const QString &ssid)
{
    if (!m_available || m_busy || ssid.isEmpty())
        return;
    setBusy(true);
    runNmcli({"connection", "delete", "id", ssid}, 15000,
             [this](bool, const QString &, const QString &) {
        setBusy(false);
        m_scanning = false;
        scan();
    });
}
