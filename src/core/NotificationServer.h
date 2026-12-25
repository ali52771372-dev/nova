#pragma once

#include <QObject>
#include <QtQml/QQmlEngine>

class NotificationServer : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active CONSTANT)
public:
    explicit NotificationServer(QObject *parent = nullptr);
    bool active() const { return m_active; }
    uint nextId();

signals:
    void notificationReceived(uint id, const QString &appName,
                              const QString &summary, const QString &body);
    void notificationDismissed(uint id);

private:
    bool m_active = false;
    uint m_nextId = 1;
};
