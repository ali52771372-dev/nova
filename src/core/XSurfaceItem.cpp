// XSurfaceItem.cpp - see header.
#include "XSurfaceItem.h"
#include "Xwm.h"

#include <QPainter>
#include <QHoverEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QFocusEvent>

// X button masks (state field of button/motion events): Button1Mask=1<<8, etc.
static constexpr int XButton1Mask = 1 << 8;
static constexpr int XButton2Mask = 1 << 9;
static constexpr int XButton3Mask = 1 << 10;

XSurfaceItem::XSurfaceItem(QQuickItem *parent) : QQuickPaintedItem(parent)
{
    // We deliver synthesized X input ourselves; let Qt hand us pointer + keys.
    // (Qt::AllMouseButtons is not a Qt6 enum member; accept the standard set we
    //  actually forward to X — left/middle/right/back/forward. Wheel events are
    //  delivered via wheelEvent regardless of this set.)
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton | Qt::MiddleButton
                             | Qt::BackButton | Qt::ForwardButton);
    setAcceptHoverEvents(true);
    setFlag(ItemAcceptsInputMethod, false);
    setFlag(ItemIsFocusScope, false);
}

void XSurfaceItem::paint(QPainter *p)
{
    if (m_frame.isNull()) {
        // No frame yet: paint a flat placeholder so the item isn't invisible.
        p->fillRect(boundingRect(), QColor(0, 0, 0));
        return;
    }
    // Scale the captured frame to the item rect. The frame is the X window's
    // own pixel buffer at its native size; QML sizes the item to match.
    p->setRenderHint(QPainter::SmoothPixmapTransform, false); // keep it cheap
    p->drawImage(boundingRect(), m_frame);
}

// windowId() and xwm() are defined inline in XSurfaceItem.h — do not redefine
// them here. Only the setters (which emit change signals + side effects) are
// out-of-line below.

void XSurfaceItem::setWindowId(quint32 w)
{
    if (w == m_win) return;
    m_win = w;
    emit windowIdChanged();
    m_frame = QImage();
    update();
    if (m_xwm && m_win)
        m_xwm->focusWindow(m_win);
}

void XSurfaceItem::setXwm(Xwm *x)
{
    if (x == m_xwm) return;
    if (m_xwm)
        disconnect(m_xwm, &Xwm::frameReady, this, &XSurfaceItem::onFrame);
    m_xwm = x;
    emit xwmChanged();
    if (m_xwm)
        connect(m_xwm, &Xwm::frameReady, this, &XSurfaceItem::onFrame);
}

void XSurfaceItem::onFrame(quint32 win, const QImage &img)
{
    if (win != m_win)
        return;
    m_frame = img;
    update();
}

int XSurfaceItem::qtToXButton(Qt::MouseButton b)
{
    switch (b) {
    case Qt::LeftButton:   return 1;
    case Qt::MiddleButton: return 2;
    case Qt::RightButton:  return 3;
    default:               return 0;
    }
}

int XSurfaceItem::xButtonMask() const
{
    int m = 0;
    if (m_heldButtons & 1) m |= XButton1Mask;
    if (m_heldButtons & 2) m |= XButton2Mask;
    if (m_heldButtons & 4) m |= XButton3Mask;
    return m;
}

static inline int heldBit(int xbutton)
{
    switch (xbutton) {
    case 1: return 1;
    case 2: return 2;
    case 3: return 4;
    default: return 0;
    }
}

void XSurfaceItem::mousePressEvent(QMouseEvent *e)
{
    if (!m_xwm || !m_win) return;
    forceActiveFocus();
    const int xb = qtToXButton(e->button());
    if (xb == 0) return;
    m_heldButtons |= heldBit(xb);
    const QPointF p = e->position();
    m_xwm->sendPointer(m_win, int(p.x()), int(p.y()), xButtonMask(), xb);
}

void XSurfaceItem::mouseReleaseEvent(QMouseEvent *e)
{
    if (!m_xwm || !m_win) return;
    const int xb = qtToXButton(e->button());
    if (xb == 0) return;
    const int maskBeforeRelease = xButtonMask();
    m_heldButtons &= ~heldBit(xb);
    const QPointF p = e->position();
    // X convention: a ButtonRelease carries the state BEFORE the release.
    m_xwm->sendPointer(m_win, int(p.x()), int(p.y()), maskBeforeRelease, -xb);
}

void XSurfaceItem::mouseMoveEvent(QMouseEvent *e)
{
    if (!m_xwm || !m_win) return;
    const QPointF p = e->position();
    m_xwm->sendPointer(m_win, int(p.x()), int(p.y()), xButtonMask(), 0);
}

void XSurfaceItem::wheelEvent(QWheelEvent *e)
{
    if (!m_xwm || !m_win) return;
    const QPointF p = e->position();
    const int delta = e->angleDelta().y();
    const int xb = delta > 0 ? 4 : 5;
    // wheel = a press immediately followed by a release of button 4/5
    m_xwm->sendPointer(m_win, int(p.x()), int(p.y()), xButtonMask(), xb);
    m_xwm->sendPointer(m_win, int(p.x()), int(p.y()), xButtonMask(), -xb);
}

void XSurfaceItem::keyPressEvent(QKeyEvent *e)
{
    if (!m_xwm || !m_win) return;
    m_xwm->sendKey(m_win, e->key(), true);
}

void XSurfaceItem::keyReleaseEvent(QKeyEvent *e)
{
    if (!m_xwm || !m_win) return;
    m_xwm->sendKey(m_win, e->key(), false);
}

void XSurfaceItem::focusInEvent(QFocusEvent *)
{
    if (m_xwm && m_win)
        m_xwm->focusWindow(m_win);
}
