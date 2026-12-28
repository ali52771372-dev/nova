#include "browser.h"

#include "caspian/engine.h"

#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrlQuery>

namespace {
const char kUserAgent[] = "Mozilla/5.0 (X11; Linux aarch64) Caspian-Browser/0.1";
}

Browser::Browser(const QString &fontRegular, const QString &fontBold, QObject *parent)
    : QObject(parent), m_fontRegular(fontRegular), m_fontBold(fontBold)
{
}

Browser::~Browser() = default;

QString Browser::fontUrl() const
{
    return QUrl::fromLocalFile(m_fontRegular).toString();
}

bool Browser::isAllowed(const QUrl &url)
{
    // file:// is accepted so local pages can be tested without a server.
    return url.isValid() && (url.scheme() == "http" || url.scheme() == "https" || url.scheme() == "file");
}

void Browser::navigate(const QString &input)
{
    const QString text = input.trimmed();
    if (text.isEmpty())
        return;

    QUrl url;
    if (text.contains("://") || text.startsWith("about:")) {
        url = QUrl(text);
    } else if (!text.contains(' ') && text.contains('.')) {
        url = QUrl("https://" + text);
    } else {
        url = QUrl("https://duckduckgo.com/html/?q=" +
                   QString::fromUtf8(QUrl::toPercentEncoding(text)));
    }
    load(url, true);
}

void Browser::back()
{
    if (!canBack())
        return;
    --m_index;
    load(m_history[m_index], false);
}

void Browser::forward()
{
    if (!canForward())
        return;
    ++m_index;
    load(m_history[m_index], false);
}

void Browser::reload()
{
    if (m_current.isValid())
        load(m_current, false);
}

void Browser::clickAt(double x, double y)
{
    if (!m_page)
        return;
    const QString link = QString::fromStdString(m_page->linkAt(static_cast<int>(x), static_cast<int>(y)));
    if (link.isEmpty())
        return;
    // A link to a place on the same page would reload it; scrolling to anchors comes later.
    QUrl target(link);
    QUrl here = m_current;
    target.setFragment(QString());
    here.setFragment(QString());
    if (target == here)
        return;
    load(QUrl(link), true);
}

void Browser::relayout(int width)
{
    if (width <= 0 || width == m_width || !m_page)
        return;
    m_width = width;
    rebuildItems();
    emit pageChanged();
}

void Browser::load(const QUrl &url, bool pushHistory)
{
    if (!isAllowed(url)) {
        m_error = tr("Only http, https and file addresses are supported.");
        emit pageChanged();
        return;
    }

    if (pushHistory) {
        // Going somewhere new drops the forward history, as in every browser.
        while (m_history.size() > m_index + 1)
            m_history.removeLast();
        m_history.append(url);
        m_index = m_history.size() - 1;
    }

    m_current = url;
    m_error.clear();
    m_loading = true;
    const quint64 generation = ++m_generation;
    emit pageChanged();

    if (url.scheme() == "file") {
        // Local files are read directly; no network request is needed.
        QFile file(url.toLocalFile());
        m_loading = false;
        if (!file.open(QIODevice::ReadOnly)) {
            m_error = tr("The file could not be opened.");
            emit pageChanged();
            return;
        }
        show(file.readAll());
        return;
    }

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, kUserAgent);
    request.setRawHeader("Accept", "text/html,application/xhtml+xml;q=0.9,*/*;q=0.5");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(20000);

    QNetworkReply *reply = m_nam.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation]() {
        reply->deleteLater();
        if (generation != m_generation)
            return;   // the user already went somewhere else
        m_loading = false;
        if (reply->error() != QNetworkReply::NoError) {
            m_error = reply->errorString();
            emit pageChanged();
            return;
        }
        m_current = reply->url();   // after redirects
        const QString type = reply->header(QNetworkRequest::ContentTypeHeader).toString();
        if (!type.isEmpty() && !type.contains("html", Qt::CaseInsensitive) &&
            !type.contains("text/plain", Qt::CaseInsensitive)) {
            m_error = tr("This kind of file is not supported: %1").arg(type);
            emit pageChanged();
            return;
        }
        show(reply->readAll());
    });
}

void Browser::show(const QByteArray &body)
{
    caspian::PageOptions opt;
    opt.fontRegular = m_fontRegular.toStdString();
    opt.fontBold = m_fontBold.toStdString();
    opt.baseUrl = m_current.toString(QUrl::FullyEncoded).toStdString();
    opt.fetchText = [this](const std::string &url, std::string &out) {
        return fetchSync(QString::fromStdString(url), out);
    };

    m_page = std::make_unique<caspian::Page>();
    const std::string err = m_page->load(body.toStdString(), opt);
    if (!err.empty()) {
        m_page.reset();
        m_rects.clear();
        m_images.clear();
        m_texts.clear();
        m_pageHeight = 0;
        m_error = QString::fromStdString(err);
        emit pageChanged();
        return;
    }
    rebuildItems();
    emit pageChanged();
}

void Browser::rebuildItems()
{
    m_pageHeight = m_page->layout(m_width, 800);
    const QJsonObject dl = QJsonDocument::fromJson(
                               QByteArray::fromStdString(m_page->displayListJson())).object();
    m_rects.clear();
    m_images.clear();
    m_texts.clear();
    for (const QJsonValue &v : dl.value("items").toArray()) {
        QVariantMap item = v.toObject().toVariantMap();
        const QString t = item.value("t").toString();
        // The engine writes #rrggbbaa; Qt reads #aarrggbb.
        const QString c = item.value("c").toString();
        if (c.size() == 9)
            item["c"] = "#" + c.right(2) + c.mid(1, 6);
        if (t == "rect")
            m_rects.append(item);
        else if (t == "img")
            m_images.append(item);
        else if (t == "text")
            m_texts.append(item);
    }
    m_title = dl.value("title").toString();
}

// Blocks until the stylesheet arrives (or 10 s pass). The engine's callback is synchronous.
bool Browser::fetchSync(const QString &url, std::string &out)
{
    const QUrl target(url);
    if (!isAllowed(target))
        return false;
    if (target.scheme() == "file") {
        QFile file(target.toLocalFile());
        if (!file.open(QIODevice::ReadOnly))
            return false;
        out = file.readAll().toStdString();
        return true;
    }

    QNetworkRequest request(target);
    request.setHeader(QNetworkRequest::UserAgentHeader, kUserAgent);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(10000);
    QNetworkReply *reply = m_nam.get(request);

    QEventLoop loop;
    connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    const bool ok = reply->error() == QNetworkReply::NoError;
    if (ok)
        out = reply->readAll().toStdString();
    reply->deleteLater();
    return ok;
}
