#include "NotificationServer.h"

#ifdef CASPIAN_HAVE_DBUS
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMetaType>

class FreedesktopNotificationsAdaptor final : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")
public:
    explicit FreedesktopNotificationsAdaptor(NotificationServer *server)
        : QDBusAbstractAdaptor(server), m_server(server) {}

public slots:
    QStringList GetCapabilities() const
    { return {"body", "body-markup", "actions", "icon-static"}; }

    void GetServerInformation(QString &name, QString &vendor,
                              QString &version, QString &specVersion) const
    {
        name = "CASPIAN Shell"; vendor = "caspian";
        version = "0.8.0"; specVersion = "1.2";
    }

    uint Notify(const QString &appName, uint replacesId, const QString &appIcon,
                const QString &summary, const QString &body,
                const QStringList &actions, const QVariantMap &hints,
                int expireTimeout)
    {
        Q_UNUSED(appIcon); Q_UNUSED(actions); Q_UNUSED(hints); Q_UNUSED(expireTimeout);
        const uint id = replacesId ? replacesId : m_server->nextId();
        emit m_server->notificationReceived(id, appName, summary, body);
        return id;
    }

    void CloseNotification(uint id)
    {
        emit m_server->notificationDismissed(id);
        emit NotificationClosed(id, 3);
    }

signals:
    void NotificationClosed(uint id, uint reason);
    void ActionInvoked(uint id, const QString &actionKey);

private:
    NotificationServer *m_server;
};
#endif

NotificationServer::NotificationServer(QObject *parent) : QObject(parent)
{
#ifdef CASPIAN_HAVE_DBUS
    auto *adaptor = new FreedesktopNotificationsAdaptor(this);
    Q_UNUSED(adaptor);
    auto bus = QDBusConnection::sessionBus();
    if (bus.isConnected() && bus.registerObject("/org/freedesktop/Notifications", this,
                                                  QDBusConnection::ExportAdaptors))
        m_active = bus.registerService("org.freedesktop.Notifications");
#endif
}

#ifdef CASPIAN_HAVE_DBUS
#include "NotificationServer.moc"
#endif

uint NotificationServer::nextId()
{
    if (m_nextId == 0) m_nextId = 1;
    return m_nextId++;
}
