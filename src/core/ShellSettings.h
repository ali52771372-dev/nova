// ShellSettings.h - theme (dark/light), accent color, persisted settings
//
// Backing store: ~/.config/caspian-shell/settings.json. Written atomically and
// debounced - the QML color picker changes accentColor on every drag tick.
#pragma once

#include <QObject>
#include <QtQml/QQmlEngine> // QML_ELEMENT macro
#include <QColor>
#include <QTimer>
#include <QUrl>
#include <QStringList>
#include <QByteArray>

class ShellSettings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // "dark" or "light". CASPIAN shipped dark as default; dark also saves OLED
    // power and looks correct on the near-black tile background.
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged FINAL)
    Q_PROPERTY(bool dark READ isDark WRITE setDark NOTIFY themeChanged FINAL)
    // Default accent (default #0078d7, CASPIAN "phone blue").
    Q_PROPERTY(QColor accentColor READ accentColor WRITE setAccentColor
               NOTIFY accentColorChanged FINAL)
    // Start-screen wallpaper: absolute image path ("" = none) and how much
    // it is darkened (0..0.8) so white tile text stays readable.
    Q_PROPERTY(QString wallpaper READ wallpaper WRITE setWallpaper
               NOTIFY wallpaperChanged FINAL)
    Q_PROPERTY(QUrl wallpaperUrl READ wallpaperUrl NOTIFY wallpaperChanged FINAL)
    Q_PROPERTY(bool hasWallpaper READ hasWallpaper NOTIFY wallpaperChanged FINAL)
    Q_PROPERTY(qreal wallpaperDim READ wallpaperDim WRITE setWallpaperDim
               NOTIFY wallpaperDimChanged FINAL)
    // Start options (same names as Caspian's Settings > Start)
    Q_PROPERTY(bool moreTiles READ moreTiles WRITE setMoreTiles
               NOTIFY moreTilesChanged FINAL)
    Q_PROPERTY(bool transparentTiles READ transparentTiles WRITE setTransparentTiles
               NOTIFY transparentTilesChanged FINAL)
    // Start layout: "auto" (by screen size), "phone" or "desktop" (tiles left,
    // widgets right)
    Q_PROPERTY(QString layoutMode READ layoutMode WRITE setLayoutMode
               NOTIFY layoutModeChanged FINAL)
    // "rounded" (default) or "square": corner shape for tiles, cards and buttons
    Q_PROPERTY(QString cornerStyle READ cornerStyle WRITE setCornerStyle
               NOTIFY cornerStyleChanged FINAL)
    // ---- phone behaviour (v0.8)
    Q_PROPERTY(bool dnd READ dnd WRITE setDnd NOTIFY dndChanged FINAL)
    // seconds of inactivity until the screen turns off (0 = never)
    Q_PROPERTY(int screenOffSeconds READ screenOffSeconds WRITE setScreenOffSeconds
               NOTIFY powerChanged FINAL)
    // seconds after screen-off until the lock screen (0 = at once, -1 = never)
    Q_PROPERTY(int lockDelaySeconds READ lockDelaySeconds WRITE setLockDelaySeconds
               NOTIFY powerChanged FINAL)
    // enabled on-screen keyboard layouts: "en", "fa"
    Q_PROPERTY(QStringList keyboardLayouts READ keyboardLayouts WRITE setKeyboardLayouts
               NOTIFY keyboardLayoutsChanged FINAL)
    // set to 1 once the system apps were pinned to an existing Start layout
    Q_PROPERTY(int appsOffered READ appsOffered WRITE setAppsOffered NOTIFY appsOfferedChanged FINAL)
    Q_PROPERTY(bool hasPin READ hasPin NOTIFY pinChanged FINAL)
    Q_PROPERTY(QString layoutPath READ layoutPath CONSTANT FINAL)
    Q_PROPERTY(QString settingsPath READ settingsPath CONSTANT FINAL)
    // A user-supplied Start button icon in the config folder (svg wins over
    // png). Empty when there is none, so QML does not probe missing files
    // (which logged a QML warning on every start).
    Q_PROPERTY(QUrl customStartIcon READ customStartIcon NOTIFY customStartIconChanged FINAL)

public:
    explicit ShellSettings(QObject *parent = nullptr);

    QString theme() const { return m_theme; }
    void setTheme(const QString &theme);
    bool isDark() const { return m_theme == QLatin1String("dark"); }
    void setDark(bool dark) { setTheme(dark ? QStringLiteral("dark")
                                            : QStringLiteral("light")); }
    QColor accentColor() const { return m_accent; }
    void setAccentColor(const QColor &c);

    QString wallpaper() const { return m_wallpaper; }
    void setWallpaper(const QString &path);
    QUrl wallpaperUrl() const;
    QUrl customStartIcon() const;
    bool hasWallpaper() const { return !m_wallpaper.isEmpty(); }
    qreal wallpaperDim() const { return m_wallpaperDim; }
    void setWallpaperDim(qreal dim);

    bool moreTiles() const { return m_moreTiles; }
    void setMoreTiles(bool on);
    QString layoutMode() const { return m_layoutMode; }
    void setLayoutMode(const QString &mode);
    QString cornerStyle() const { return m_cornerStyle; }
    void setCornerStyle(const QString &style);
    bool transparentTiles() const { return m_transparentTiles; }
    void setTransparentTiles(bool on);

    int appsOffered() const { return m_appsOffered; }
    void setAppsOffered(int v);
    bool dnd() const { return m_dnd; }
    void setDnd(bool on);
    int screenOffSeconds() const { return m_screenOffSeconds; }
    void setScreenOffSeconds(int seconds);
    int lockDelaySeconds() const { return m_lockDelaySeconds; }
    void setLockDelaySeconds(int seconds);
    QStringList keyboardLayouts() const { return m_keyboardLayouts; }
    void setKeyboardLayouts(const QStringList &layouts);

    // ---- PIN lock. The PIN (4-8 digits) is stored salted and iterated-hashed,
    // never in clear text. Wrong guesses are throttled: after 5 failures the
    // lock-out grows 30 s, 60 s, 120 s ... up to 10 min (kept in memory).
    bool hasPin() const { return !m_pinHash.isEmpty(); }
    Q_INVOKABLE bool checkPin(const QString &pin);
    // Non-blocking PIN check: runs the 20 000-round hash off the UI thread and
    // emits pinChecked(ok). The synchronous checkPin() froze the UI for
    // 200-600 ms on slow ARM cores; the lock screen should use this instead.
    Q_INVOKABLE void checkPinAsync(const QString &pin);
    Q_INVOKABLE bool setPin(const QString &oldPin, const QString &newPin);
    Q_INVOKABLE bool clearPin(const QString &pin);
    Q_INVOKABLE int pinLockoutRemaining() const;   // seconds, 0 = not locked out
    static bool validPinFormat(const QString &pin);

    // Image files found in the usual wallpaper folders (Pictures,
    // ~/.local/share/backgrounds, /usr/share/backgrounds, ...). Capped.
    Q_INVOKABLE QStringList listWallpapers() const;

    QString layoutPath() const { return m_layoutPath; }
    QString settingsPath() const { return m_settingsPath; }

    Q_INVOKABLE void saveNow();

signals:
    void customStartIconChanged();
    void themeChanged();
    void accentColorChanged();
    void wallpaperChanged();
    void wallpaperDimChanged();
    void moreTilesChanged();
    void layoutModeChanged();
    void cornerStyleChanged();
    void transparentTilesChanged();
    void dndChanged();
    void appsOfferedChanged();
    void powerChanged();
    void keyboardLayoutsChanged();
    void pinChanged();
    // Result of checkPinAsync(): whether the entered PIN matched. Emitted on
    // the UI thread after the hash computation completes off-thread.
    void pinChecked(bool ok);

private:
    void load();
    static QString ensureConfigDir();

    QString m_theme = QStringLiteral("dark");
    QColor m_accent = QColor(0x00, 0x78, 0xd7);
    QString m_wallpaper;
    qreal m_wallpaperDim = 0.25;
    bool m_moreTiles = false;
    QString m_layoutMode = QStringLiteral("auto");
    QString m_cornerStyle = QStringLiteral("rounded");
    bool m_transparentTiles = true;
    int m_appsOffered = 0;
    bool m_dnd = false;
    int m_screenOffSeconds = 60;
    int m_lockDelaySeconds = 0;
    QStringList m_keyboardLayouts = { QStringLiteral("en") };
    QByteArray m_pinSalt;
    QByteArray m_pinHash;
    int m_pinFailures = 0;
    qint64 m_pinLockedUntilMs = 0;
    QString m_settingsPath;
    QString m_layoutPath;
    QTimer m_saveTimer;
};
