// NetworkService.h - in-shell Wi-Fi picker backed by NetworkManager (nmcli).
#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QtQml/QQmlEngine>
#include <functional>

class NetworkService : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // [{ ssid, signal(0-100), bars(0-4), secure, security, active, known }]
    Q_PROPERTY(QVariantList networks READ networks NOTIFY networksChanged)
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString activeSsid READ activeSsid NOTIFY networksChanged)

public:
    explicit NetworkService(QObject *parent = nullptr);

    QVariantList networks() const { return m_networks; }
    bool available() const { return m_available; }
    bool scanning() const { return m_scanning; }
    bool busy() const { return m_busy; }
    QString activeSsid() const;

    Q_INVOKABLE void scan();
    // Cheap poll of the current Wi-Fi list WITHOUT triggering a hardware
    // rescan (uses nmcli's cached scan results). Intended for the status bar,
    // which needs to refresh the active network's signal bars every few
    // seconds without the 2-4 s cost of a real scan(). Updates `networks`
    // and emits networksChanged(). No-op if a full scan() is in flight.
    Q_INVOKABLE void refreshActive();
    // password may be empty for open or already saved networks
    Q_INVOKABLE void connectTo(const QString &ssid, const QString &password);
    Q_INVOKABLE void disconnectActive();
    Q_INVOKABLE void forget(const QString &ssid);

    // `nmcli -t` field splitter (handles \: and \\ escapes). Public for tests.
    static QStringList splitTerse(const QString &line);
    // Parses `nmcli -t -f IN-USE,SSID,SIGNAL,SECURITY dev wifi list`.
    static QVariantList parseWifiList(const QString &terse, const QStringList &known);

signals:
    void networksChanged();
    void scanningChanged();
    void busyChanged();
    void connectFinished(bool ok, const QString &ssid, const QString &message);

private:
    using Callback = std::function<void(bool ok, const QString &out, const QString &err)>;
    void runNmcli(const QStringList &args, int timeoutMs, const Callback &cb);
    void setBusy(bool on);

    bool m_available = false;
    bool m_scanning = false;
    bool m_busy = false;
    QVariantList m_networks;
    QStringList m_known;
};
