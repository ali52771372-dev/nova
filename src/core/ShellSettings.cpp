// ShellSettings.cpp - see ShellSettings.h
#include "ShellSettings.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QMetaObject>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <thread>

QUrl ShellSettings::customStartIcon() const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    for (const char *name : { "/start-icon.svg", "/start-icon.png" }) {
        const QString path = dir + QLatin1String(name);
        if (QFileInfo::exists(path))
            return QUrl::fromLocalFile(path);
    }
    return {};
}

QString ShellSettings::ensureConfigDir()
{
    const QString dir = QStandardPaths::writableLocation(
                            QStandardPaths::AppConfigLocation);
    QDir().mkpath(dir);
    return dir;
}

ShellSettings::ShellSettings(QObject *parent)
    : QObject(parent)
{
    const QString dir = ensureConfigDir();
    m_settingsPath = dir + QStringLiteral("/settings.json");
    m_layoutPath = dir + QStringLiteral("/layout.json");

    // Debounced save: QML accent pickers emit dozens of changes per second
    // while a color slider is dragged; only the last one hits the disk.
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(400);
    connect(&m_saveTimer, &QTimer::timeout, this, &ShellSettings::saveNow);

    load();
}

void ShellSettings::load()
{
    QFile f(m_settingsPath);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    const QString t = o.value(QLatin1String("theme")).toString();
    if (t == QLatin1String("dark") || t == QLatin1String("light"))
        m_theme = t;
    const QColor c(o.value(QLatin1String("accent")).toString());
    if (c.isValid())
        m_accent = c;
    const QString wallpaperPath = o.value(QLatin1String("wallpaper")).toString();
    if (!wallpaperPath.isEmpty() && QFileInfo::exists(wallpaperPath))
        m_wallpaper = wallpaperPath;
    if (o.contains(QLatin1String("wallpaperDim")))
        m_wallpaperDim = qBound(0.0, o.value(QLatin1String("wallpaperDim")).toDouble(), 0.8);
    m_moreTiles = o.value(QLatin1String("moreTiles")).toBool(false);
    {
        const QString lm = o.value(QLatin1String("layoutMode")).toString();
        if (lm == QLatin1String("phone") || lm == QLatin1String("desktop"))
            m_layoutMode = lm;
    }
    {
        const QString cs = o.value(QLatin1String("cornerStyle")).toString();
        if (cs == QLatin1String("square"))
            m_cornerStyle = cs;
    }
    m_transparentTiles = o.value(QLatin1String("transparentTiles")).toBool(true);
    m_dnd = o.value(QLatin1String("dnd")).toBool(false);
    m_appsOffered = o.value(QLatin1String("appsOffered")).toInt(0);
    m_screenOffSeconds = qBound(0, o.value(QLatin1String("screenOffSeconds")).toInt(60), 3600);
    m_lockDelaySeconds = qBound(-1, o.value(QLatin1String("lockDelaySeconds")).toInt(0), 3600);
    QStringList layouts;
    const QJsonArray la = o.value(QLatin1String("keyboardLayouts")).toArray();
    for (const QJsonValue &v : la) {
        const QString l = v.toString();
        if ((l == QLatin1String("en") || l == QLatin1String("fa")) && !layouts.contains(l))
            layouts << l;
    }
    if (!layouts.isEmpty())
        m_keyboardLayouts = layouts;
    m_pinSalt = QByteArray::fromBase64(o.value(QLatin1String("pinSalt")).toString().toLatin1());
    m_pinHash = QByteArray::fromBase64(o.value(QLatin1String("pinHash")).toString().toLatin1());
    if (m_pinSalt.isEmpty() || m_pinHash.isEmpty()) {
        m_pinSalt.clear();
        m_pinHash.clear();
    }
}

void ShellSettings::setLayoutMode(const QString &mode)
{
    const QString m = (mode == QLatin1String("phone") || mode == QLatin1String("desktop"))
                          ? mode : QStringLiteral("auto");
    if (m == m_layoutMode)
        return;
    m_layoutMode = m;
    m_saveTimer.start();
    emit layoutModeChanged();
}

void ShellSettings::setCornerStyle(const QString &style)
{
    const QString c = style == QLatin1String("square") ? style : QStringLiteral("rounded");
    if (c == m_cornerStyle)
        return;
    m_cornerStyle = c;
    m_saveTimer.start();
    emit cornerStyleChanged();
}

void ShellSettings::setMoreTiles(bool on)
{
    if (on == m_moreTiles)
        return;
    m_moreTiles = on;
    m_saveTimer.start();
    emit moreTilesChanged();
}

void ShellSettings::setTransparentTiles(bool on)
{
    if (on == m_transparentTiles)
        return;
    m_transparentTiles = on;
    m_saveTimer.start();
    emit transparentTilesChanged();
}

void ShellSettings::setTheme(const QString &theme)
{
    if (theme != QLatin1String("dark") && theme != QLatin1String("light"))
        return;
    if (theme == m_theme)
        return;
    m_theme = theme;
    m_saveTimer.start();
    emit themeChanged();
}

void ShellSettings::setAccentColor(const QColor &c)
{
    if (!c.isValid() || c == m_accent)
        return;
    m_accent = c;
    m_saveTimer.start();
    emit accentColorChanged();
}

void ShellSettings::saveNow()
{
    QJsonObject o;
    o.insert(QLatin1String("theme"), m_theme);
    o.insert(QLatin1String("accent"), m_accent.name(QColor::HexRgb));
    o.insert(QLatin1String("wallpaper"), m_wallpaper);
    o.insert(QLatin1String("wallpaperDim"), m_wallpaperDim);
    o.insert(QLatin1String("moreTiles"), m_moreTiles);
    o.insert(QLatin1String("layoutMode"), m_layoutMode);
    o.insert(QLatin1String("cornerStyle"), m_cornerStyle);
    o.insert(QLatin1String("transparentTiles"), m_transparentTiles);
    o.insert(QLatin1String("dnd"), m_dnd);
    o.insert(QLatin1String("appsOffered"), m_appsOffered);
    o.insert(QLatin1String("screenOffSeconds"), m_screenOffSeconds);
    o.insert(QLatin1String("lockDelaySeconds"), m_lockDelaySeconds);
    o.insert(QLatin1String("keyboardLayouts"), QJsonArray::fromStringList(m_keyboardLayouts));
    o.insert(QLatin1String("pinSalt"), QString::fromLatin1(m_pinSalt.toBase64()));
    o.insert(QLatin1String("pinHash"), QString::fromLatin1(m_pinHash.toBase64()));

    QSaveFile f(m_settingsPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    f.write(QJsonDocument(o).toJson(QJsonDocument::Compact));
    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    f.commit();
}

void ShellSettings::setWallpaper(const QString &path)
{
    // "" clears it; anything else must be an existing file
    if (!path.isEmpty() && !QFileInfo::exists(path))
        return;
    const QString abs = path.isEmpty() ? path : QFileInfo(path).absoluteFilePath();
    if (abs == m_wallpaper)
        return;
    m_wallpaper = abs;
    m_saveTimer.start();
    emit wallpaperChanged();
}

QUrl ShellSettings::wallpaperUrl() const
{
    return m_wallpaper.isEmpty() ? QUrl() : QUrl::fromLocalFile(m_wallpaper);
}

void ShellSettings::setWallpaperDim(qreal dim)
{
    dim = qBound<qreal>(0.0, dim, 0.8);
    if (qFuzzyCompare(dim, m_wallpaperDim))
        return;
    m_wallpaperDim = dim;
    m_saveTimer.start();
    emit wallpaperDimChanged();
}

QStringList ShellSettings::listWallpapers() const
{
    QStringList dirs;
    dirs << QStandardPaths::standardLocations(QStandardPaths::PicturesLocation);
    const QString home = qEnvironmentVariable("XDG_DATA_HOME").isEmpty()
        ? QDir::homePath() + QStringLiteral("/.local/share")
        : qEnvironmentVariable("XDG_DATA_HOME");
    dirs << home + QStringLiteral("/backgrounds")
         << QStringLiteral("/usr/share/backgrounds")
         << QStringLiteral("/usr/share/wallpapers")
         << QStringLiteral("/usr/local/share/backgrounds");

    static const QStringList filters = { "*.png", "*.jpg", "*.jpeg", "*.webp", "*.bmp" };
    QStringList out;
    for (const QString &d : dirs) {
        if (!QDir(d).exists())
            continue;
        QDirIterator it(d, filters, QDir::Files, QDirIterator::Subdirectories
                                                    | QDirIterator::FollowSymlinks);
        while (it.hasNext() && out.size() < 200) {
            const QString f = it.next();
            if (!out.contains(f))
                out << f;
        }
    }
    out.sort(Qt::CaseInsensitive);
    return out;
}

// ---------------------------------------------------------------- phone options

void ShellSettings::setDnd(bool on)
{
    if (on == m_dnd) return;
    m_dnd = on;
    m_saveTimer.start();
    emit dndChanged();
}

void ShellSettings::setScreenOffSeconds(int seconds)
{
    seconds = qBound(0, seconds, 3600);
    if (seconds == m_screenOffSeconds) return;
    m_screenOffSeconds = seconds;
    m_saveTimer.start();
    emit powerChanged();
}

void ShellSettings::setLockDelaySeconds(int seconds)
{
    seconds = qBound(-1, seconds, 3600);
    if (seconds == m_lockDelaySeconds) return;
    m_lockDelaySeconds = seconds;
    m_saveTimer.start();
    emit powerChanged();
}

void ShellSettings::setKeyboardLayouts(const QStringList &layouts)
{
    QStringList clean;
    for (const QString &l : layouts)
        if ((l == QLatin1String("en") || l == QLatin1String("fa")) && !clean.contains(l))
            clean << l;
    if (clean.isEmpty() || clean == m_keyboardLayouts) return;
    m_keyboardLayouts = clean;
    m_saveTimer.start();
    emit keyboardLayoutsChanged();
}

// ---------------------------------------------------------------- PIN

namespace {

QByteArray hashPin(const QString &pin, const QByteArray &salt)
{
    QByteArray h = pin.toUtf8() + salt;
    for (int i = 0; i < 20000; ++i)
        h = QCryptographicHash::hash(h + salt, QCryptographicHash::Sha256);
    return h;
}

bool constantTimeEqual(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != b.size()) return false;
    unsigned char diff = 0;
    for (int i = 0; i < a.size(); ++i)
        diff |= static_cast<unsigned char>(a.at(i)) ^ static_cast<unsigned char>(b.at(i));
    return diff == 0;
}

} // namespace

bool ShellSettings::validPinFormat(const QString &pin)
{
    static const QRegularExpression re(QStringLiteral("^[0-9]{4,8}$"));
    return re.match(pin).hasMatch();
}

int ShellSettings::pinLockoutRemaining() const
{
    const qint64 left = m_pinLockedUntilMs - QDateTime::currentMSecsSinceEpoch();
    return left > 0 ? int((left + 999) / 1000) : 0;
}

bool ShellSettings::checkPin(const QString &pin)
{
    if (!hasPin())
        return true;
    if (pinLockoutRemaining() > 0)
        return false;
    if (constantTimeEqual(hashPin(pin, m_pinSalt), m_pinHash)) {
        m_pinFailures = 0;
        m_pinLockedUntilMs = 0;
        return true;
    }
    ++m_pinFailures;
    if (m_pinFailures >= 5) {
        const int step = qMin(m_pinFailures - 5, 5);          // 0..5
        const int seconds = qMin(600, 30 << step);            // 30,60,...,600
        m_pinLockedUntilMs = QDateTime::currentMSecsSinceEpoch() + qint64(seconds) * 1000;
    }
    return false;
}

void ShellSettings::checkPinAsync(const QString &pin)
{
    // Fast paths stay on the UI thread (no hash needed).
    if (!hasPin()) {
        emit pinChecked(true);
        return;
    }
    if (pinLockoutRemaining() > 0) {
        emit pinChecked(false);
        return;
    }
    // The 20 000-round SHA-256 takes 200-600 ms on a slow ARM core; doing it on
    // the UI thread froze the lock screen (animations stalled, OSK unresponsive).
    // Compute the hash on a worker thread, then return to the UI thread to
    // update the failure counter / lockout and emit the result.
    const QByteArray salt = m_pinSalt;
    const QByteArray expected = m_pinHash;
    const QString pinCopy = pin;
    std::thread([this, pinCopy, salt, expected]() {
        const QByteArray candidate = hashPin(pinCopy, salt);
        const bool ok = constantTimeEqual(candidate, expected);
        QMetaObject::invokeMethod(this, [this, ok]() {
            if (ok) {
                m_pinFailures = 0;
                m_pinLockedUntilMs = 0;
            } else {
                ++m_pinFailures;
                if (m_pinFailures >= 5) {
                    const int step = qMin(m_pinFailures - 5, 5);
                    const int seconds = qMin(600, 30 << step);
                    m_pinLockedUntilMs = QDateTime::currentMSecsSinceEpoch()
                                         + qint64(seconds) * 1000;
                }
            }
            emit pinChecked(ok);
        }, Qt::QueuedConnection);
    }).detach();
}

bool ShellSettings::setPin(const QString &oldPin, const QString &newPin)
{
    if (!validPinFormat(newPin))
        return false;
    if (hasPin() && !checkPin(oldPin))
        return false;
    QByteArray salt(16, 0);
    for (int i = 0; i < salt.size(); ++i)
        salt[i] = char(QRandomGenerator::system()->bounded(256));
    m_pinSalt = salt;
    m_pinHash = hashPin(newPin, salt);
    m_pinFailures = 0;
    m_pinLockedUntilMs = 0;
    saveNow();
    emit pinChanged();
    return true;
}

bool ShellSettings::clearPin(const QString &pin)
{
    if (!hasPin())
        return true;
    if (!checkPin(pin))
        return false;
    m_pinSalt.clear();
    m_pinHash.clear();
    saveNow();
    emit pinChanged();
    return true;
}

void ShellSettings::setAppsOffered(int v)
{
    if (v == m_appsOffered) return;
    m_appsOffered = v;
    m_saveTimer.start();
    emit appsOfferedChanged();
}
