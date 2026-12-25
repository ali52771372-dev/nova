// ThumbStore.h - last picture of each open app, for the task switcher.
//
// QML grabs an app's WaylandQuickItem to an image and hands it to
// ThumbStore.put(taskId, image); TaskView then shows
// image://thumb/<taskId>?<version>. Kept in C++ because the JS-owned
// ItemGrabResult objects were garbage-collected and the pictures vanished.
#pragma once

#include <QImage>
#include <QObject>
#include <QQuickImageProvider>
#include <QtQml/QQmlEngine> // QML_ELEMENT macro

class ThumbProvider : public QQuickImageProvider
{
public:
    ThumbProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

    static void put(int taskId, const QImage &image);
    static void remove(int taskId);
};

class ThumbStore : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit ThumbStore(QObject *parent = nullptr) : QObject(parent) {}
    Q_INVOKABLE void put(int taskId, const QImage &image) { ThumbProvider::put(taskId, image); }
    Q_INVOKABLE void remove(int taskId) { ThumbProvider::remove(taskId); }
};
