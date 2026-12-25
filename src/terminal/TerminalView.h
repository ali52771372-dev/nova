#pragma once

#include <QQuickPaintedItem>
#include <QPainter>
#include <QSocketNotifier>
#include <QTimer>
#include <QFont>
#include <QColor>
#include <QByteArray>
#include <QString>

#include <vterm.h>

class QKeyEvent;
class QMouseEvent;

class TerminalView : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(QString shellName READ shellName CONSTANT)

public:
    explicit TerminalView(QQuickItem *parent = nullptr);
    ~TerminalView() override;

    bool running() const { return m_pid > 0 && !m_exited; }
    QString shellName() const { return m_shellName; }

    void paint(QPainter *painter) override;

    Q_INVOKABLE void restart();
    Q_INVOKABLE void pasteFromClipboard();
    Q_INVOKABLE void clearScreen();
    void writeVTermReply(const QByteArray &data);

signals:
    void runningChanged();
    void terminalExited(int exitCode);

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;

private:
    bool startPty();
    void stopPty();
    void readPty();
    void writePty(const QByteArray &data);
    void updatePtySize();
    void sendKeySequence(const QByteArray &sequence);
    QColor terminalColor(const VTermColor &color, const QColor &fallback) const;
    QString cellText(const VTermScreenCell &cell) const;

    VTerm *m_vterm = nullptr;
    VTermScreen *m_screen = nullptr;
    int m_masterFd = -1;
    int m_pid = -1;
    bool m_exited = false;
    QString m_shellName;
    QSocketNotifier *m_notifier = nullptr;
    QTimer m_reaper;
    QFont m_font;
    QColor m_defaultForeground = QColor("#e8edf2");
    QColor m_defaultBackground = QColor("#101418");
    int m_rows = 24;
    int m_columns = 80;
    qreal m_cellWidth = 9.0;
    qreal m_cellHeight = 18.0;
};
