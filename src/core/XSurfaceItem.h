// XSurfaceItem.h - QML item that renders one tracked X11 window's pixels and
// forwards pointer/keyboard input to it through the Xwm.
//
// Registered as the `XSurfaceItem` QML type via qmlRegisterType() in main.cpp
// (NOT QML_ELEMENT): a QQuickItem subclass declared with QML_ELEMENT was
// tripping Qt6's AUTOMOC JSON-extraction step with a shell syntax error,
// whereas runtime registration into the same `caspian.shell` URI is robust and
// avoids that step entirely. Used by Main.qml to embed an X11 toplevel inside
// appArea exactly like a Wayland WaylandQuickItem, so X11 apps share the task
// switcher, focus, and RAM manager with native apps.
#pragma once

#include <QtQuick/QQuickPaintedItem>
#include <QtQml/QQmlEngine> // QML_ELEMENT macro
#include <QImage>

#include "Xwm.h"   // Xwm must be COMPLETE here, not forward-declared: the
                   // Q_PROPERTY(Xwm *xwm ...) below makes moc register the Xwm*
                   // metatype, which force-completes Xwm via static_assert(sizeof(Xwm))
                   // inside moc_XSurfaceItem.cpp. A forward decl trips that assert.

class XSurfaceItem : public QQuickPaintedItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(quint32 windowId READ windowId WRITE setWindowId NOTIFY windowIdChanged)
    Q_PROPERTY(Xwm *xwm READ xwm WRITE setXwm NOTIFY xwmChanged)

public:
    explicit XSurfaceItem(QQuickItem *parent = nullptr);

    void paint(QPainter *p) override;

    quint32 windowId() const { return m_win; }
    void setWindowId(quint32 w);
    Xwm *xwm() const { return m_xwm; }
    void setXwm(Xwm *x);

signals:
    void windowIdChanged();
    void xwmChanged();

protected:
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void keyReleaseEvent(QKeyEvent *) override;
    void focusInEvent(QFocusEvent *) override;

private:
    void onFrame(quint32 win, const QImage &img);
    int xButtonMask() const;        // X button-mask for currently-held buttons
    static int qtToXButton(Qt::MouseButton b);

    quint32 m_win = 0;
    Xwm *m_xwm = nullptr;
    QImage m_frame;
    int m_heldButtons = 0;          // bitmask: bit0=left bit1=middle bit2=right
};
