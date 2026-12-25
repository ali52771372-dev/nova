// ThumbStore.cpp - see ThumbStore.h
//
// Stores the last snapshot of each open app for the task switcher. Two fixes
// over the original:
//   1. CAP: an unbounded QHash<int,QImage> held ~900 KB per task switcher
//      thumbnail (raw RGBA at half-screen). With maxBackground=6 that is
//      ~5.4 MB of stale thumbnails resident in shell RAM at all times. Now
//      capped to the last MaxEntries, evicting least-recently-used on insert.
//   2. COMPRESS: store JPEG-compressed QByteArray (~50 KB each at quality 60)
//      instead of raw QImage. The image is decoded lazily on request, which is
//      fine because the task switcher shows at most a handful at once.
#include "ThumbStore.h"

#include <QBuffer>
#include <QDateTime>
#include <QHash>
#include <QImage>
#include <QMutex>
#include <QMutexLocker>
#include <limits>

namespace {
QMutex g_mutex;

struct Entry {
    QByteArray jpeg;          // compressed at quality 60
    QSize size;               // original (pre-scale) size
    qint64 lastUsed = 0;      // for LRU eviction
};

constexpr int MaxEntries = 4;   // task switcher rarely shows more
QHash<int, Entry> g_store;

QByteArray encode(const QImage &img)
{
    QByteArray out;
    QBuffer buf(&out);
    if (buf.open(QIODevice::WriteOnly)) {
        // ARGB -> RGB for smaller JPEGs; quality 60 is visually fine for a thumb.
        img.convertToFormat(QImage::Format_RGB32).save(&buf, "JPEG", 60);
    }
    return out;
}
}

void ThumbProvider::put(int taskId, const QImage &image)
{
    if (image.isNull())
        return;
    QMutexLocker lock(&g_mutex);
    Entry e;
    e.jpeg = encode(image);
    e.size = image.size();
    e.lastUsed = QDateTime::currentMSecsSinceEpoch();
    g_store.insert(taskId, e);
    // Evict least-recently-used beyond the cap.
    while (g_store.size() > MaxEntries) {
        int oldestKey = -1;
        qint64 oldest = std::numeric_limits<qint64>::max();
        for (auto it = g_store.begin(); it != g_store.end(); ++it) {
            if (it.value().lastUsed < oldest) { oldest = it.value().lastUsed; oldestKey = it.key(); }
        }
        if (oldestKey < 0) break;
        g_store.remove(oldestKey);
    }
}

void ThumbProvider::remove(int taskId)
{
    QMutexLocker lock(&g_mutex);
    g_store.remove(taskId);
}

QImage ThumbProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    bool ok = false;
    const int taskId = id.section(QLatin1Char('?'), 0, 0).toInt(&ok);
    QImage img;
    QByteArray jpeg;
    QSize srcSize;
    if (ok) {
        QMutexLocker lock(&g_mutex);
        auto it = g_store.find(taskId);
        if (it != g_store.end()) {
            jpeg = it.value().jpeg;
            srcSize = it.value().size;
            it.value().lastUsed = QDateTime::currentMSecsSinceEpoch();  // touch
        }
    }
    if (!jpeg.isEmpty()) {
        img.loadFromData(jpeg, "JPEG");
        if (srcSize.isValid() && img.size() != srcSize)
            ; // aspect preserved by JPEG itself; size hint not authoritative
    }
    if (size)
        *size = img.size();
    if (!img.isNull() && requestedSize.isValid() && requestedSize.width() > 0
        && requestedSize.height() > 0 && requestedSize.width() < img.width())
        img = img.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return img;
}
