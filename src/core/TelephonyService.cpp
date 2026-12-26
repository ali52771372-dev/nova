#include "TelephonyService.h"

#include <QDateTime>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <algorithm>

namespace {

QJsonValue deepFind(const QJsonValue &v, const QString &key)
{
    if (v.isObject()) {
        const QJsonObject o = v.toObject();
        if (o.contains(key))
            return o.value(key);
        for (auto it = o.begin(); it != o.end(); ++it) {
            const QJsonValue r = deepFind(it.value(), key);
            if (!r.isUndefined())
                return r;
        }
    } else if (v.isArray()) {
        const QJsonArray a = v.toArray();
        for (const QJsonValue &e : a) {
            const QJsonValue r = deepFind(e, key);
            if (!r.isUndefined())
                return r;
        }
    }
    return QJsonValue(QJsonValue::Undefined);
}

QString cleanString(const QJsonValue &v)
{
    QString s = v.isString() ? v.toString() : QString();
    s = s.trimmed();
    return (s == QLatin1String("--")) ? QString() : s;
}

bool hasProgram(const QString &p)
{
    return !QStandardPaths::findExecutable(p).isEmpty();
}

} // namespace

TelephonyService::ModemInfo TelephonyService::parseModem(const QByteArray &json)
{
    ModemInfo info;
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject() || !doc.object().contains(QStringLiteral("modem")))
        return info;
    const QJsonValue root = doc.object().value(QStringLiteral("modem"));
    info.present = true;
    info.state = cleanString(deepFind(root, QStringLiteral("state")));
    info.operatorName = cleanString(deepFind(root, QStringLiteral("operator-name")));

    const QJsonValue sq = deepFind(root, QStringLiteral("signal-quality"));
    QJsonValue val = sq;
    if (sq.isObject())
        val = sq.toObject().value(QStringLiteral("value"));
    if (val.isDouble())
        info.signal = qBound(0, val.toInt(), 100);
    else if (val.isString()) {
        bool ok = false;
        const int n = val.toString().toInt(&ok);
        if (ok)
            info.signal = qBound(0, n, 100);
    }

    const QString unlock = cleanString(deepFind(root, QStringLiteral("unlock-required")));
    info.simLocked = info.state == QLatin1String("locked")
                     || (!unlock.isEmpty() && unlock != QLatin1String("none"));
    info.registered = info.state == QLatin1String("registered")
                      || info.state == QLatin1String("connected")
                      || info.state == QLatin1String("connecting")
                      || info.state == QLatin1String("disconnecting");
    return info;
}

TelephonyService::CallInfo TelephonyService::parseCall(const QByteArray &json)
{
    CallInfo ci;
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return ci;
    const QJsonValue root = doc.object();
    ci.state = cleanString(deepFind(root, QStringLiteral("state")));
    ci.number = cleanString(deepFind(root, QStringLiteral("number")));
    ci.incoming = cleanString(deepFind(root, QStringLiteral("direction")))
                  == QLatin1String("incoming");
    ci.valid = !ci.state.isEmpty();
    return ci;
}

TelephonyService::SmsInfo TelephonyService::parseSms(const QByteArray &json)
{
    SmsInfo s;
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return s;
    const QJsonValue root = doc.object();
    s.number = cleanString(deepFind(root, QStringLiteral("number")));
    s.text = cleanString(deepFind(root, QStringLiteral("text")));
    const QString state = cleanString(deepFind(root, QStringLiteral("state")));
    const QString pdu = cleanString(deepFind(root, QStringLiteral("pdu-type")));
    s.incoming = pdu == QLatin1String("deliver") || state == QLatin1String("received");
    s.valid = !s.number.isEmpty() || !s.text.isEmpty();
    return s;
}

QList<int> TelephonyService::parseCallIds(const QString &text)
{
    QList<int> ids;
    static const QRegularExpression re(QStringLiteral("/Call/(\\d+)"));
    auto it = re.globalMatch(text);
    while (it.hasNext()) {
        const int id = it.next().captured(1).toInt();
        if (!ids.contains(id))
            ids << id;
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

QString TelephonyService::mapState(const QString &s)
{
    if (s == QLatin1String("dialing") || s == QLatin1String("ringing-out"))
        return QStringLiteral("dialing");
    if (s == QLatin1String("ringing-in"))
        return QStringLiteral("ringing");
    if (s == QLatin1String("active") || s == QLatin1String("held")
            || s == QLatin1String("waiting"))
        return QStringLiteral("active");
    return QStringLiteral("idle");
}

QString TelephonyService::sanitizeNumber(const QString &number)
{
    QString out;
    for (int i = 0; i < number.size(); ++i) {
        const QChar c = number.at(i);
        if (c.isDigit() || c == QLatin1Char('*') || c == QLatin1Char('#')
                || (c == QLatin1Char('+') && out.isEmpty()))
            out += c;
        else if (c != QLatin1Char(' ') && c != QLatin1Char('-')
                 && c != QLatin1Char('(') && c != QLatin1Char(')'))
            return {};
    }
    return out;
}

TelephonyService::TelephonyService(QObject *parent) : QObject(parent)
{
    m_tool = hasProgram(QStringLiteral("mmcli"));
    if (!m_tool)
        return;
    m_statusTimer.setInterval(10000);
    connect(&m_statusTimer, &QTimer::timeout, this, &TelephonyService::pollStatus);
    m_callTimer.setInterval(2500);
    connect(&m_callTimer, &QTimer::timeout, this, &TelephonyService::pollCalls);
    m_dialGuard.setSingleShot(true);
    m_dialGuard.setInterval(6000);
    connect(&m_dialGuard, &QTimer::timeout, this, [this]() { m_dialPending = false; });
    m_smsTimer.setInterval(20000);
    connect(&m_smsTimer, &QTimer::timeout, this, &TelephonyService::pollSms);
    m_statusTimer.start();
    m_callTimer.start();
    m_smsTimer.start();
    pollStatus();
}

void TelephonyService::run(const QString &program, const QStringList &args,
                           int timeoutMs, const Callback &cb)
{
    auto *p = new QProcess(this);
    auto *t = new QTimer(p);
    t->setSingleShot(true);
    connect(t, &QTimer::timeout, p, [p]() {
        if (p->state() != QProcess::NotRunning)
            p->kill();
    });
    connect(p, &QProcess::finished, this, [p, cb](int code, QProcess::ExitStatus st) {
        const bool ok = st == QProcess::NormalExit && code == 0;
        const QString out = QString::fromLocal8Bit(p->readAllStandardOutput());
        p->deleteLater();
        cb(ok, out);
    });
    connect(p, &QProcess::errorOccurred, this, [p, cb](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            p->deleteLater();
            cb(false, QString());
        }
    });
    p->start(program, args);
    t->start(timeoutMs);
}

void TelephonyService::refresh()
{
    if (m_tool)
        pollStatus();
}

void TelephonyService::pollStatus()
{
    if (m_statusBusy)
        return;
    m_statusBusy = true;
    run(QStringLiteral("mmcli"), {"-m", "any", "-J"}, 6000,
        [this](bool ok, const QString &out) {
        m_statusBusy = false;
        const ModemInfo info = ok ? parseModem(out.toUtf8()) : ModemInfo();
        if (info.present != m_info.present || info.registered != m_info.registered
                || info.simLocked != m_info.simLocked
                || info.operatorName != m_info.operatorName
                || info.signal != m_info.signal || info.state != m_info.state) {
            m_info = info;
            emit statusChanged();
        }
    });
}

void TelephonyService::pollCalls()
{
    if (m_callBusy || !m_info.present)
        return;
    m_callBusy = true;
    run(QStringLiteral("mmcli"), {"-m", "any", "--voice-list-calls", "-J"}, 4000,
        [this](bool ok, const QString &out) {
        const QList<int> ids = ok ? parseCallIds(out) : QList<int>();
        if (ids.isEmpty()) {
            m_callBusy = false;
            if (m_state != QLatin1String("idle") && !m_dialPending)
                setIdle();
            return;
        }
        const int id = ids.last();
        run(QStringLiteral("mmcli"), {"-o", QString::number(id), "-J"}, 4000,
            [this, id](bool ok2, const QString &out2) {
            m_callBusy = false;
            if (ok2)
                applyCall(id, parseCall(out2.toUtf8()));
        });
    });
}

// New text messages: the first poll only remembers what is already stored,
// later polls announce messages that were not there before.
void TelephonyService::pollSms()
{
    if (m_smsBusy || !m_info.present)
        return;
    m_smsBusy = true;
    run(QStringLiteral("mmcli"), {"-m", "any", "--messaging-list-sms", "-J"}, 8000,
        [this](bool ok, const QString &out) {
        static const QRegularExpression re(QStringLiteral("/SMS/(\\d+)"));
        QList<int> fresh;
        if (ok) {
            auto it = re.globalMatch(out);
            while (it.hasNext()) {
                const int id = it.next().captured(1).toInt();
                if (!m_knownSms.contains(id)) {
                    m_knownSms.insert(id);
                    fresh << id;
                }
            }
        }
        const bool announce = m_smsPrimed;
        m_smsPrimed = ok ? true : m_smsPrimed;
        m_smsBusy = false;
        if (!announce)
            return;
        for (int id : std::as_const(fresh)) {
            run(QStringLiteral("mmcli"), {"-s", QString::number(id), "-J"}, 5000,
                [this](bool ok2, const QString &out2) {
                if (!ok2)
                    return;
                const SmsInfo s = parseSms(out2.toUtf8());
                if (s.valid && s.incoming)
                    emit smsReceived(s.number, s.text);
            });
        }
    });
}

void TelephonyService::applyCall(int id, const CallInfo &ci)
{
    if (!ci.valid || ci.state == QLatin1String("unknown"))
        return;
    if (ci.state == QLatin1String("terminated")) {
        deleteCall(id);
        if (m_state != QLatin1String("idle"))
            setIdle();
        return;
    }
    const QString mapped = mapState(ci.state);
    if (mapped == QLatin1String("idle"))
        return;
    m_dialPending = false;
    m_callId = id;

    const QString previous = m_state;
    const bool changed = previous != mapped || m_number != ci.number
                         || m_incoming != ci.incoming;
    m_state = mapped;
    if (!ci.number.isEmpty())
        m_number = ci.number;
    m_incoming = ci.incoming;

    if (mapped == QLatin1String("active") && m_activeSince == 0) {
        m_activeSince = QDateTime::currentMSecsSinceEpoch();
        stopRingtone();
        callAudio(true);
    }
    if (mapped == QLatin1String("ringing") && previous != mapped) {
        startRingtone();
        emit incomingCall(m_number);
    }
    if (changed)
        emit callChanged();
}

void TelephonyService::setIdle()
{
    const QString number = m_number;
    stopRingtone();
    if (m_activeSince != 0 || m_state != QLatin1String("idle"))
        callAudio(false);
    m_state = QStringLiteral("idle");
    m_number.clear();
    m_incoming = false;
    m_activeSince = 0;
    m_callId = -1;
    emit callChanged();
    emit callEnded(number);
}

void TelephonyService::deleteCall(int id)
{
    run(QStringLiteral("mmcli"),
        {"-m", "any",
         QStringLiteral("--voice-delete-call=/org/freedesktop/ModemManager1/Call/%1").arg(id)},
        4000, [](bool, const QString &) {});
}

bool TelephonyService::dial(const QString &number)
{
    if (!m_tool || !m_info.present) {
        emit operationFailed(tr("No modem available"));
        return false;
    }
    if (m_state != QLatin1String("idle"))
        return false;
    const QString n = sanitizeNumber(number);
    if (n.isEmpty()) {
        emit operationFailed(tr("Invalid phone number"));
        return false;
    }
    m_dialPending = true;
    m_dialGuard.start();
    m_state = QStringLiteral("dialing");
    m_number = n;
    m_incoming = false;
    m_activeSince = 0;
    emit callChanged();

    run(QStringLiteral("mmcli"),
        {"-m", "any", QStringLiteral("--voice-create-call=number=%1").arg(n)}, 8000,
        [this](bool ok, const QString &out) {
        const QList<int> ids = ok ? parseCallIds(out) : QList<int>();
        if (ids.isEmpty()) {
            m_dialPending = false;
            emit operationFailed(tr("The modem could not create the call"));
            setIdle();
            return;
        }
        const int id = ids.last();
        m_callId = id;
        run(QStringLiteral("mmcli"), {"-o", QString::number(id), "--start"}, 15000,
            [this](bool ok2, const QString &) {
            if (!ok2) {
                m_dialPending = false;
                emit operationFailed(tr("The call could not be started"));
                setIdle();
            }
        });
    });
    return true;
}

void TelephonyService::answer()
{
    if (m_callId < 0)
        return;
    stopRingtone();
    run(QStringLiteral("mmcli"), {"-o", QString::number(m_callId), "--accept"}, 10000,
        [this](bool ok, const QString &) {
        if (!ok)
            emit operationFailed(tr("The call could not be answered"));
    });
}

void TelephonyService::hangup()
{
    stopRingtone();
    if (m_callId < 0) {
        if (m_state != QLatin1String("idle"))
            setIdle();
        return;
    }
    const int id = m_callId;
    run(QStringLiteral("mmcli"), {"-o", QString::number(id), "--hangup"}, 10000,
        [this, id](bool ok, const QString &) {
        if (!ok)
            emit operationFailed(tr("The call could not be ended"));
        deleteCall(id);
        if (m_state != QLatin1String("idle"))
            setIdle();
    });
}

void TelephonyService::callAudio(bool on)
{
    if (!hasProgram(QStringLiteral("callaudiocli")))
        return;
    QProcess::startDetached(QStringLiteral("callaudiocli"),
                            {QStringLiteral("-m"), on ? QStringLiteral("1") : QStringLiteral("0")});
}

void TelephonyService::startRingtone()
{
    if (m_ringing)
        return;
    m_ringing = true;
    playRingOnce();
}

void TelephonyService::playRingOnce()
{
    if (!m_ringing || m_ringProc)
        return;
    QString file = qEnvironmentVariable("CASPIAN_RINGTONE");
    if (file.isEmpty())
        file = QStringLiteral("/usr/share/sounds/freedesktop/stereo/phone-incoming-call.oga");
    if (!QFileInfo::exists(file))
        return;
    QString player;
    for (const QString &c : {QStringLiteral("pw-play"), QStringLiteral("paplay")}) {
        if (hasProgram(c)) { player = c; break; }
    }
    if (player.isEmpty())
        return;
    m_ringProc = new QProcess(this);
    connect(m_ringProc, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
        m_ringProc->deleteLater();
        m_ringProc = nullptr;
        if (m_ringing)
            QTimer::singleShot(800, this, &TelephonyService::playRingOnce);
    });
    connect(m_ringProc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart && m_ringProc) {
            m_ringProc->deleteLater();
            m_ringProc = nullptr;
        }
    });
    m_ringProc->start(player, {file});
}

void TelephonyService::stopRingtone()
{
    m_ringing = false;
    if (m_ringProc && m_ringProc->state() != QProcess::NotRunning)
        m_ringProc->kill();
}
