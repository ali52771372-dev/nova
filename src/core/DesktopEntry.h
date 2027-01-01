// DesktopEntry.h - minimal parser for the freedesktop Desktop Entry spec
//
// Parses only what a shell launcher needs from the [Desktop Entry] group:
//   Type, Name (+ Name[locale]), Exec, Icon, NoDisplay, Hidden, TryExec,
//   Terminal, Path. Localized keys are matched against LC_MESSAGES/LANG.
#pragma once

#include <QHash>
#include <QString>

class DesktopEntry
{
public:
    // Parses `path`. Returns false if the file has no usable
    // [Desktop Entry] group, is Type != Application, or is marked
    // NoDisplay/Hidden (the caller decides whether to keep it).
    bool parse(const QString &path);

    bool isValid() const { return m_valid; }
    bool isApplication() const { return m_type == QLatin1String("Application"); }
    bool isDisplayable() const { return !m_noDisplay && !m_hidden; }

    QString desktopId() const;   // e.g. "org.gnome.Calculator.desktop"
    QString name() const;        // localized display name
    QString exec() const;        // raw Exec value (with % field codes)
    QString icon() const;        // icon name or absolute path
    QString tryExec() const;
    // StartupWMClass: the window class an app sets; the one stable identity a
    // launcher can key on when two entries describe the same program.
    QString startupWMClass() const;
    QString workingDir() const;
    // App widget (optional): absolute path of the widget QML and its size
    // ("small", "medium" or "wide"). Empty when the app has no widget.
    QString widgetFile() const;
    QString liveFile() const;
    QString widgetSize() const;
    // X-Caspian-Version written by `caspian install`; empty for older entries
    QString caspianVersion() const;
    bool runsInTerminal() const { return m_terminal; }

    // Expands Exec %f/%F/%u/%U/%i/%c/%k field codes for the no-argument
    // case (returns argv without any file argument). This is what a shell
    // launcher needs when starting an app by itself.
    QStringList execArgv() const;

private:
    static QString unescapeValue(const QString &raw);
    static QStringList splitExec(const QString &exec);

    QHash<QString, QString> m_keys;   // lowercased key -> raw value
    QString m_desktopPath;
    QString m_type;
    bool m_valid = false;
    bool m_noDisplay = false;
    bool m_hidden = false;
    bool m_terminal = false;
};
