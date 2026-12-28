// Browser state for the QML shell: downloads a page, runs the caspian engine on it,
// keeps history, and exposes the display list to QML as plain lists and maps.
#pragma once

#include <QByteArray>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>

#include <memory>
#include <string>

namespace caspian {
class Page;
}

class Browser : public QObject
{
    Q_OBJECT
    // The display list split by kind, drawn in this order: boxes, images, text.
    Q_PROPERTY(QVariantList rects READ rects NOTIFY pageChanged)
    Q_PROPERTY(QVariantList images READ images NOTIFY pageChanged)
    Q_PROPERTY(QVariantList texts READ texts NOTIFY pageChanged)
    Q_PROPERTY(int pageHeight READ pageHeight NOTIFY pageChanged)
    Q_PROPERTY(QString title READ title NOTIFY pageChanged)
    Q_PROPERTY(QString address READ address NOTIFY pageChanged)
    Q_PROPERTY(QString error READ error NOTIFY pageChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY pageChanged)
    Q_PROPERTY(bool canBack READ canBack NOTIFY pageChanged)
    Q_PROPERTY(bool canForward READ canForward NOTIFY pageChanged)
    Q_PROPERTY(QString fontUrl READ fontUrl CONSTANT)

public:
    Browser(const QString &fontRegular, const QString &fontBold, QObject *parent = nullptr);
    ~Browser() override;

    QVariantList rects() const { return m_rects; }
    QVariantList images() const { return m_images; }
    QVariantList texts() const { return m_texts; }
    int pageHeight() const { return m_pageHeight; }
    QString title() const { return m_title; }
    QString address() const { return m_current.toString(QUrl::PrettyDecoded); }
    QString error() const { return m_error; }
    bool loading() const { return m_loading; }
    bool canBack() const { return m_index > 0; }
    bool canForward() const { return m_index >= 0 && m_index + 1 < m_history.size(); }
    QString fontUrl() const;

    // Turns what the user typed into a URL (a search when it is not an address).
    Q_INVOKABLE void navigate(const QString &input);
    Q_INVOKABLE void back();
    Q_INVOKABLE void forward();
    Q_INVOKABLE void reload();
    // Called by QML with a tap inside the page (page coordinates).
    Q_INVOKABLE void clickAt(double x, double y);
    // Called by QML when the viewport width changes.
    Q_INVOKABLE void relayout(int width);

signals:
    void pageChanged();

private:
    void load(const QUrl &url, bool pushHistory);
    void show(const QByteArray &body);
    void rebuildItems();
    bool fetchSync(const QString &url, std::string &out);
    static bool isAllowed(const QUrl &url);

    QNetworkAccessManager m_nam;
    std::unique_ptr<caspian::Page> m_page;
    QString m_fontRegular;
    QString m_fontBold;
    QUrl m_current;
    QList<QUrl> m_history;
    int m_index = -1;
    int m_width = 480;
    QVariantList m_rects;
    QVariantList m_images;
    QVariantList m_texts;
    int m_pageHeight = 0;
    QString m_title;
    QString m_error;
    bool m_loading = false;
    quint64 m_generation = 0;   // ignores replies from loads that were superseded
};
