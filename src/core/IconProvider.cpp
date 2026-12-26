// IconProvider.cpp - see IconProvider.h
#include "IconProvider.h"

#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QImage>
#include <QImageReader>
#include <QStandardPaths>

namespace {

QStringList iconBaseDirs()
{
    QStringList dirs;
    QString home = qEnvironmentVariable("XDG_DATA_HOME");
    if (home.isEmpty())
        home = QDir::homePath() + QStringLiteral("/.local/share");
    dirs << home;
    const QString xdg = qEnvironmentVariableIsSet("XDG_DATA_DIRS")
        ? qEnvironmentVariable("XDG_DATA_DIRS")
        : QStringLiteral("/usr/local/share:/usr/share");
    dirs << xdg.split(QLatin1Char(':'), Qt::SkipEmptyParts);
    return dirs;
}

QImage loadFile(const QString &path, int px)
{
    QImageReader reader(path);
    if (!reader.canRead())
        return {};
    // vector icons render crisply at the requested size
    if (reader.format() == "svg" || reader.format() == "svgz")
        reader.setScaledSize(QSize(px, px));
    QImage img = reader.read();
    if (img.isNull())
        return {};
    if (img.width() > px * 2 || img.height() > px * 2)
        img = img.scaled(px, px, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return img.convertToFormat(QImage::Format_ARGB32);
}



// True when `path` exists AND this build can actually decode it. Directories
// on a device image are full of icons in formats the Qt image readers do not
// ship (xpm, icns, svg without qt6-svg); reporting those as available made QML
// request an unloadable image and log a warning for every tile.
bool iconFileLoads(const QString &path)
{
    if (path.isEmpty() || !QFileInfo(path).isFile())
        return false;
    static const QSet<QByteArray> readable = [] {
        QSet<QByteArray> out;
        const auto formats = QImageReader::supportedImageFormats();
        for (const QByteArray &f : formats)
            out.insert(f.toLower());
        return out;
    }();
    QByteArray suffix = QFileInfo(path).suffix().toLower().toLatin1();
    if (suffix == "svgz")
        suffix = "svg";
    return readable.contains(suffix);
}

// Fallback lookup across every icon context (apps, actions, mimetypes, ...)
// and both common directory layouts (<theme>/<size>/<context>/ as in hicolor
// and Papirus, <theme>/<context>/<size>/ as in Breeze). Needed on a device
// image, where only Breeze/Papirus are installed and many of the names the
// shell asks for (accessories-calculator, mail-message, ...) are not in
// <theme>/<size>/apps/.
QString findIconExtended(const QString &name)
{
    static const char *themes[] = { "breeze", "Papirus", "hicolor", "Adwaita" };
    static const char *contexts[] = { "apps", "actions", "mimetypes", "places",
                                      "devices", "status", "categories", "panel" };
    static const char *sizes[] = { "scalable", "64", "48", "32", "128", "96", "256", "24", "22" };
    static const char *exts[] = { ".svg", ".png", ".svgz" };
    for (const QString &b : iconBaseDirs()) {
        for (const char *theme : themes) {
            const QString root = b + QStringLiteral("/icons/") + QLatin1String(theme)
                                 + QLatin1Char('/');
            if (!QFileInfo(root).isDir())
                continue;
            for (const char *ctx : contexts) {
                for (const char *sz : sizes) {
                    const QString s1 = QLatin1String(sz);
                    const QString s2 = s1 == QLatin1String("scalable") ? s1 : s1 + QLatin1Char('x') + s1;
                    for (const char *ext : exts) {
                        for (const QString &dir : { s2 + QLatin1Char('/') + QLatin1String(ctx),
                                                    s1 + QLatin1Char('/') + QLatin1String(ctx),
                                                    QLatin1String(ctx) + QLatin1Char('/') + s1 }) {
                            const QString p = root + dir + QLatin1Char('/') + name + QLatin1String(ext);
                            if (iconFileLoads(p))
                                return p;
                        }
                    }
                }
            }
        }
    }
    return {};
}

} // namespace

IconProvider::IconProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QString IconProvider::findIconFile(const QString &name)
{
    if (name.isEmpty())
        return {};
    if (QDir::isAbsolutePath(name))
        return iconFileLoads(name) ? name : QString();

    // CASPIAN's own app icons travel inside the shell binary. Without this the
    // tiles and the app list fall back to a letter on any device that has not
    // run `cmake --install` yet (or installed an older icon set).
    if (name.startsWith(QLatin1String("caspian-"))) {
        for (const char *ext : { ".png", ".svg" }) {
            const QString bundled = QStringLiteral(":/caspian-icons/") + name
                                    + QLatin1String(ext);
            if (QFile::exists(bundled))
                return bundled;
        }
    }

    static const char *sizes[] = { "scalable", "512x512", "256x256", "192x192",
                                   "128x128", "96x96", "64x64", "48x48", "32x32" };
    static const char *themes[] = { "hicolor", "Adwaita", "breeze", "Papirus" };
    static const char *exts[] = { ".png", ".svg", ".svgz", ".xpm" };

    const QStringList bases = iconBaseDirs();
    for (const char *theme : themes) {
        for (const char *sz : sizes) {
            for (const QString &b : bases) {
                for (const char *ext : exts) {
                    const QString p = b + QStringLiteral("/icons/") + QLatin1String(theme)
                        + QLatin1Char('/') + QLatin1String(sz)
                        + QStringLiteral("/apps/") + name + QLatin1String(ext);
                    if (iconFileLoads(p))
                        return p;
                }
            }
        }
    }
    for (const QString &b : bases) {
        for (const char *ext : exts) {
            const QString p = b + QStringLiteral("/pixmaps/") + name + QLatin1String(ext);
            if (iconFileLoads(p))
                return p;
        }
    }
    {
        const QString extra = findIconExtended(name);
        if (!extra.isEmpty())
            return extra;
    }
    static const QString pix = QStringLiteral("/usr/share/pixmaps/");
    for (const char *ext : exts) {
        if (iconFileLoads(pix + name + QLatin1String(ext)))
            return pix + name + QLatin1String(ext);
    }
    return {};
}

bool IconProvider::hasTransparentBackground(const QImage &img)
{
    if (img.isNull() || !img.hasAlphaChannel())
        return false;
    const QImage a = img.convertToFormat(QImage::Format_ARGB32);
    qint64 clear = 0;
    const qint64 total = qint64(a.width()) * a.height();
    for (int y = 0; y < a.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(a.constScanLine(y));
        for (int x = 0; x < a.width(); ++x)
            if (qAlpha(line[x]) < 40)
                ++clear;
    }
    // A round/squircle icon already leaves ~20% of the box empty.
    return total > 0 && clear * 100 / total >= 15;
}

QImage IconProvider::removeFlatBackground(const QImage &src)
{
    QImage img = src.convertToFormat(QImage::Format_ARGB32);
    const int w = img.width(), h = img.height();
    if (w < 8 || h < 8)
        return {};
    auto dist = [](QRgb a, QRgb b) {
        return qAbs(qRed(a) - qRed(b)) + qAbs(qGreen(a) - qGreen(b))
             + qAbs(qBlue(a) - qBlue(b));
    };
    // the four corners must agree, otherwise there is no flat background
    const QRgb bg = img.pixel(1, 1);
    if (dist(bg, img.pixel(w - 2, 1)) > 40 || dist(bg, img.pixel(1, h - 2)) > 40
        || dist(bg, img.pixel(w - 2, h - 2)) > 40 || qAlpha(bg) < 200)
        return {};
    qint64 kept = 0;
    for (int y = 0; y < h; ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < w; ++x) {
            if (dist(line[x], bg) < 60)
                line[x] = qRgba(0, 0, 0, 0);
            else
                ++kept;
        }
    }
    // need a visible glyph, but not almost everything (gradient icons)
    const qint64 total = qint64(w) * h;
    if (kept * 100 < total * 3 || kept * 100 > total * 75)
        return {};
    return img;
}

QImage IconProvider::toSilhouette(const QImage &src)
{
    QImage out = src.convertToFormat(QImage::Format_ARGB32);

    // Mean luminance of the (mostly) opaque body of the icon.
    auto lum = [](QRgb c) { return 0.299 * qRed(c) + 0.587 * qGreen(c) + 0.114 * qBlue(c); };
    double sum = 0;
    qint64 n = 0;
    for (int y = 0; y < out.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(out.constScanLine(y));
        for (int x = 0; x < out.width(); ++x) {
            if (qAlpha(line[x]) > 200) {
                sum += lum(line[x]);
                ++n;
            }
        }
    }
    const double ref = n > 0 ? sum / double(n) : 0.0;

    // White glyph, alpha kept. Details much darker than the body (the keys
    // of a calculator, the lens of a camera) become transparent cut-outs, so
    // the silhouette keeps its inner structure like a Caspian icon.
    for (int y = 0; y < out.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < out.width(); ++x) {
            double a = qAlpha(line[x]);
            if (ref > 24 && a > 0) {
                const double t = lum(line[x]) / ref;
                const double f = qBound(0.0, (t - 0.3) / 0.4, 1.0);
                a *= f;
            }
            line[x] = qRgba(255, 255, 255, qRound(a));
        }
    }
    return out;
}

QImage IconProvider::requestImage(const QString &id, QSize *size,
                                  const QSize &requestedSize)
{
    QString name = id;
    bool mono = false;
    const int q = name.indexOf(QLatin1Char('?'));
    if (q >= 0) {
        mono = name.mid(q + 1).contains(QLatin1String("mono"));
        name = name.left(q);
    }
    const int px = requestedSize.width() > 0
        ? qMin(requestedSize.width(), 512) : 128;

    QImage img;
    const QString file = findIconFile(name);
    if (!file.isEmpty())
        img = loadFile(file, px);
    if (img.isNull() && !QDir::isAbsolutePath(name)) {
        // last resort: whatever the Qt platform theme knows
        const QIcon icon = QIcon::fromTheme(name);
        if (!icon.isNull())
            img = icon.pixmap(px, px).toImage();
    }
    if (img.isNull())
        return {};              // QML falls back to the letter glyph

    if (mono) {
        if (hasTransparentBackground(img)) {
            img = toSilhouette(img);
        } else {
            const QImage glyph = removeFlatBackground(img);
            if (!glyph.isNull())
                img = toSilhouette(glyph);
        }
    }
    if (size)
        *size = img.size();
    return img;
}
