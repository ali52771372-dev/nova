// IconProvider.h - image://appicon/<name>[?mono] for XDG icon names/paths.
//
// <name> is whatever the .desktop file's Icon= key holds: either an
// absolute path or a theme icon name. Lookup order: absolute path,
// QIcon theme, hicolor theme directories, /usr/share/pixmaps.
//
// "?mono" gives the Caspian look: icons that have a transparent
// background are turned into flat white silhouettes (alpha kept), full-bleed
// icons are returned unchanged because a white square would be useless.
#pragma once

#include <QQuickImageProvider>

class IconProvider : public QQuickImageProvider
{
public:
    IconProvider();
    QImage requestImage(const QString &id, QSize *size,
                        const QSize &requestedSize) override;

    // Exposed for tests.
    static QString findIconFile(const QString &name);
    static QImage toSilhouette(const QImage &src);
    static bool hasTransparentBackground(const QImage &img);
    // Full-bleed icon (solid background square): make the background
    // transparent so the glyph can become a silhouette. Returns a null
    // image if there is no usable flat background.
    static QImage removeFlatBackground(const QImage &src);
};
