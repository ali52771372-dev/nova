// TelephonyService.h - voice calls and cellular status through ModemManager.
//
// Uses the `mmcli` command line tool (no extra Qt modules, no D-Bus code):
//   status  : mmcli -m any -J                      every 10 s
//   calls   : mmcli -m any --voice-list-calls -J   every 2.5 s (modem present)
//   dial    : --voice-create-call=number=N, then mmcli -o ID --start
//   answer  : mmcli -o ID --accept        hang up / reject: --hangup
// Ringtone: pw-play / paplay on CASPIAN_RINGTONE or the freedesktop sound theme.
// Call audio routing is device specific; if `callaudiocli` (callaudiod) is
// installed it is switched to call mode while a call is active.
#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QtQml/QQmlEngine>
#include <functional>

class QProcess;

class TelephonyService : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Telephony)
    QML_SINGLETON
    Q_PROPERTY(bool toolInstalled READ toolInstalled CONSTANT)
    Q_PROPERTY(bool available READ available NOTIFY statusChanged)
    Q_PROPERTY(bool registered READ registered NOTIFY statusChanged)
    Q_PROPERTY(bool simLocked READ simLocked NOTIFY statusChanged)
    Q_PROPERTY(QString operatorName READ operatorName NOTIFY statusChanged)
    Q_PROPERTY(int signalQuality READ signalQuality NOTIFY statusChanged)  // 0-100, -1 unknown
    // "idle", "dialing", "ringing", "active"
    Q_PROPERTY(QString callState READ callState NOTIFY callChanged)
    Q_PROPERTY(QString callNumber READ callNumber NOTIFY callChanged)
    Q_PROPERTY(bool callIncoming READ callIncoming NOTIFY callChanged)
    Q_PROPERTY(qint64 activeSince READ activeSince NOTIFY callChanged)  // ms since epoch, 0 = not active

public:
    explicit TelephonyService(QObject *parent = nullptr);

    struct ModemInfo {
        bool present = false;
        bool registered = false;
        bool simLocked = false;
        QString state;
        QString operatorName;
        int signal = -1;
    };
    struct CallInfo {
        bool valid = false;
        bool incoming = false;
        QString state;     // raw ModemManager state
        QString number;
    };
    struct SmsInfo {
        bool valid = false;
        bool incoming = false;
        QString number;
        QString text;
    };
    static SmsInfo parseSms(const QByteArray &json);
    static ModemInfo parseModem(const QByteArray &json);
    static CallInfo parseCall(const QByteArray &json);
    static QList<int> parseCallIds(const QString &text);
    static QString mapState(const QString &mmState);
    static QString sanitizeNumber(const QString &number);

    bool toolInstalled() const { return m_tool; }
    bool available() const { return m_info.present; }
    bool registered() const { return m_info.registered; }
    bool simLocked() const { return m_info.simLocked; }
    QString operatorName() const { return m_info.operatorName; }
    int signalQuality() const { return m_info.signal; }
    QString callState() const { return m_state; }
    QString callNumber() const { return m_number; }
    bool callIncoming() const { return m_incoming; }
    qint64 activeSince() const { return m_activeSince; }

    Q_INVOKABLE bool dial(const QString &number);
    Q_INVOKABLE void answer();
    Q_INVOKABLE void hangup();
    Q_INVOKABLE void refresh();

signals:
    void statusChanged();
    void callChanged();
    void incomingCall(const QString &number);
    void callEnded(const QString &number);
    void operationFailed(const QString &message);
    void smsReceived(const QString &number, const QString &text);

private:
    using Callback = std::function<void(bool ok, const QString &out)>;
    void run(const QString &program, const QStringList &args, int timeoutMs, const Callback &cb);
    void pollStatus();
    void pollCalls();
    void pollSms();
    void applyCall(int id, const CallInfo &ci);
    void setIdle();
    void deleteCall(int id);
    void startRingtone();
    void stopRingtone();
    void playRingOnce();
    void callAudio(bool on);

    bool m_tool = false;
    ModemInfo m_info;
    QString m_state = QStringLiteral("idle");
    QString m_number;
    bool m_incoming = false;
    qint64 m_activeSince = 0;
    int m_callId = -1;
    bool m_statusBusy = false;
    bool m_callBusy = false;
    bool m_dialPending = false;
    bool m_ringing = false;
    QProcess *m_ringProc = nullptr;
    QTimer m_statusTimer;
    QTimer m_callTimer;
    QTimer m_dialGuard;
    QTimer m_smsTimer;
    QSet<int> m_knownSms;
    bool m_smsPrimed = false;
    bool m_smsBusy = false;
};
