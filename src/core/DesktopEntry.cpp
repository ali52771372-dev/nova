// DesktopEntry.cpp - see DesktopEntry.h
#include "DesktopEntry.h"

#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QTextStream>

bool DesktopEntry::parse(const QString &path)
{
    m_valid = false;
    m_keys.clear();
    m_desktopPath = path;
    m_noDisplay = m_hidden = m_terminal = false;
    m_type.clear();

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    bool inDesktopEntryGroup = false;
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        if (line.startsWith(QLatin1Char('['))) {
            inDesktopEntryGroup = (line == QLatin1String("[Desktop Entry]"));
            continue;
        }
        if (!inDesktopEntryGroup)
            continue;
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq <= 0)
            continue;
        const QString key = line.left(eq).trimmed().toLower();
        m_keys.insert(key, line.mid(eq + 1).trimmed());
    }
    if (m_keys.isEmpty())
        return false;

    m_type = m_keys.value(QLatin1String("type"));
    m_noDisplay = m_keys.value(QLatin1String("nodisplay")) == QLatin1String("true");
    m_hidden = m_keys.value(QLatin1String("hidden")) == QLatin1String("true");
    m_terminal = m_keys.value(QLatin1String("terminal")) == QLatin1String("true");
    m_valid = true;
    return true;
}

QString DesktopEntry::desktopId() const
{
    return QFileInfo(m_desktopPath).fileName();
}

QString DesktopEntry::name() const
{
    // Try the full locale (Name[de_DE]), then the language (Name[de]),
    // then the unlocalized Name.
    const QString locale = QLocale().name();          // e.g. "de_DE"
    const QString lang = locale.section(QLatin1Char('_'), 0, 0);
    QString v = m_keys.value(QStringLiteral("name[%1]").arg(locale.toLower()));
    if (v.isEmpty())
        v = m_keys.value(QStringLiteral("name[%1]").arg(lang.toLower()));
    if (v.isEmpty())
        v = m_keys.value(QLatin1String("name"));
    return v;
}

QString DesktopEntry::exec() const
{
    return m_keys.value(QLatin1String("exec"));
}

QString DesktopEntry::icon() const
{
    return m_keys.value(QLatin1String("icon"));
}

QString DesktopEntry::tryExec() const
{
    return m_keys.value(QLatin1String("tryexec"));
}

QString DesktopEntry::startupWMClass() const
{
    return m_keys.value(QLatin1String("startupwmclass"));
}

QString DesktopEntry::workingDir() const
{
    return m_keys.value(QLatin1String("path"));
}

// Desktop Entry spec value escaping: \s \n \t \r \\ \" 
QString DesktopEntry::unescapeValue(const QString &raw)
{
    QString out;
    out.reserve(raw.size());
    for (int i = 0; i < raw.size(); ++i) {
        const QChar c = raw.at(i);
        if (c != QLatin1Char('\\') || i + 1 >= raw.size()) {
            out.append(c);
            continue;
        }
        const QChar n = raw.at(++i);
        switch (n.unicode()) {
        case 's':  out.append(QLatin1Char(' ')); break;
        case 'n':  out.append(QLatin1Char('\n')); break;
        case 't':  out.append(QLatin1Char('\t')); break;
        case 'r':  out.append(QLatin1Char('\r')); break;
        case '\\': out.append(QLatin1Char('\\')); break;
        default:   out.append(n); break;
        }
    }
    return out;
}

// Exec splitting per spec: tokens separated by unquoted spaces; the
// backslash escapes inside double quotes are \" \' \\ \` \$  plus
// backslash-newline continuation (rare; ignored here).
QStringList DesktopEntry::splitExec(const QString &exec)
{
    QStringList argv;
    QString current;
    enum { Outside, InDouble } state = Outside;

    for (int i = 0; i < exec.size(); ++i) {
        const QChar c = exec.at(i);
        if (state == Outside) {
            if (c == QLatin1Char(' ')) {
                if (!current.isEmpty())
                    argv.append(unescapeValue(current));
                current.clear();
            } else if (c == QLatin1Char('"')) {
                state = InDouble;
            } else if (c == QLatin1Char('\\') && i + 1 < exec.size()) {
                current.append(c).append(exec.at(++i));
            } else {
                current.append(c);
            }
        } else { // InDouble
            if (c == QLatin1Char('"')) {
                state = Outside;
            } else if (c == QLatin1Char('\\') && i + 1 < exec.size()
                       && QStringLiteral("\\\"'`$\\").contains(exec.at(i + 1))) {
                current.append(c).append(exec.at(++i));
            } else {
                current.append(c);
            }
        }
    }
    if (!current.isEmpty())
        argv.append(unescapeValue(current));
    return argv;
}

QStringList DesktopEntry::execArgv() const
{
    QStringList argv;
    for (const QString &tok : splitExec(exec())) {
        // Field codes we cannot satisfy without a file argument are dropped,
        // per spec behaviour for "a launcher that starts an app empty".
        if (tok == QLatin1String("%f") || tok == QLatin1String("%F")
            || tok == QLatin1String("%u") || tok == QLatin1String("%U")
            || tok == QLatin1String("%d") || tok == QLatin1String("%D")
            || tok == QLatin1String("%n") || tok == QLatin1String("%N"))
            continue;
        if (tok == QLatin1String("%i"))
            argv.append(icon());
        else if (tok == QLatin1String("%c"))
            argv.append(name());
        else if (tok == QLatin1String("%k"))
            argv.append(m_desktopPath);
        else if (tok == QLatin1String("%%"))
            argv.append(QStringLiteral("%"));
        else
            argv.append(tok);
    }
    return argv;
}

QString DesktopEntry::widgetFile() const
{
    return m_keys.value(QLatin1String("x-caspian-widget"));
}

QString DesktopEntry::liveFile() const
{
    return m_keys.value(QLatin1String("x-caspian-live"));
}

QString DesktopEntry::caspianVersion() const
{
    return m_keys.value(QLatin1String("x-caspian-version"));
}

QString DesktopEntry::widgetSize() const
{
    const QString v = m_keys.value(QLatin1String("x-caspian-widget-size"));
    return v.isEmpty() ? QStringLiteral("medium") : v;
}
