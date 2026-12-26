#include "SystemControl.h"

#include <QProcess>
#include <QStandardPaths>
#include <QRegularExpression>
#include <QDir>
#include <QDateTime>

SystemControl::SystemControl(QObject *parent) : QObject(parent)
{
    // Phone LED torch: prefer "torch", then "flash" (e.g. white:flash).
    const QStringList leds = QDir(QStringLiteral("/sys/class/leds"))
                                 .entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &name : leds)
        if (name.contains(QLatin1String("torch"), Qt::CaseInsensitive)) { m_flashDevice = name; break; }
    if (m_flashDevice.isEmpty())
        for (const QString &name : leds)
            if (name.contains(QLatin1String("flash"), Qt::CaseInsensitive)) { m_flashDevice = name; break; }
    refresh();
}

bool SystemControl::has(const QString &program)
{
    return !QStandardPaths::findExecutable(program).isEmpty();
}

void SystemControl::query(const QString &program, const QStringList &args,
                          const std::function<void(const QString &)> &callback)
{
    if (!has(program)) { callback({}); return; }
    auto *process = new QProcess(this);
    connect(process, &QProcess::finished, this,
            [process, callback](int exitCode, QProcess::ExitStatus status) {
        const QString result = status == QProcess::NormalExit && exitCode == 0
            ? QString::fromLocal8Bit(process->readAllStandardOutput()).trimmed() : QString();
        process->deleteLater();
        callback(result);
    });
    connect(process, &QProcess::errorOccurred, this,
            [process, callback](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            process->deleteLater();
            callback({});
        }
    });
    process->start(program, args);
}

bool SystemControl::runAsync(const QString &program, const QStringList &args,
                             const QString &failureMessage)
{
    if (!has(program)) { emit operationFailed(failureMessage); return false; }
    auto *process = new QProcess(this);
    connect(process, &QProcess::finished, this,
            [this, process, failureMessage](int exitCode, QProcess::ExitStatus status) {
        const bool ok = status == QProcess::NormalExit && exitCode == 0;
        process->deleteLater();
        if (!ok) emit operationFailed(failureMessage);
        refresh();
    });
    connect(process, &QProcess::errorOccurred, this,
            [this, process, failureMessage](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            process->deleteLater();
            emit operationFailed(failureMessage);
        }
    });
    process->start(program, args);
    return true;
}

bool SystemControl::launch(const QStringList &candidates)
{
    for (const QString &candidate : candidates) {
        const QStringList parts = candidate.split(' ', Qt::SkipEmptyParts);
        if (parts.isEmpty() || !has(parts.first())) continue;
        return QProcess::startDetached(parts.first(), parts.mid(1));
    }
    return false;
}

void SystemControl::refresh()
{
    if (has("nmcli")) {
        query("nmcli", {"-t", "-f", "WIFI", "radio"}, [this](const QString &value) {
            if (!value.isEmpty()) m_wifi = value == "enabled";
            m_airplane = !m_wifi && !m_bluetooth;
            emit stateChanged();
        });
    } else {
        m_wifi = false;
    }

    if (has("bluetoothctl")) {
        query("bluetoothctl", {"show"}, [this](const QString &value) {
            const auto match = QRegularExpression("Powered:\\s*(yes|no)", QRegularExpression::CaseInsensitiveOption).match(value);
            if (match.hasMatch()) m_bluetooth = match.captured(1).toLower() == "yes";
            m_airplane = !m_wifi && !m_bluetooth;
            emit stateChanged();
        });
    } else {
        m_bluetooth = false;
    }

    m_volumeAvailable = false;
    m_volumeBackend.clear();
    if (has("wpctl")) {
        query("wpctl", {"get-volume", "@DEFAULT_AUDIO_SINK@"}, [this](const QString &value) {
            auto match = QRegularExpression("Volume:\\s*([0-9.]+)").match(value);
            if (match.hasMatch()) {
                m_volume = qBound(0, qRound(match.captured(1).toDouble() * 100), 150);
                m_volumeAvailable = true;
                m_volumeBackend = "wpctl";
                emit stateChanged();
            } else if (has("pactl")) {
                query("pactl", {"get-sink-volume", "@DEFAULT_SINK@"}, [this](const QString &pulse) {
                    const auto p = QRegularExpression("([0-9]{1,3})%").match(pulse);
                    if (p.hasMatch()) {
                        m_volume = qBound(0, p.captured(1).toInt(), 150);
                        m_volumeAvailable = true;
                        m_volumeBackend = "pactl";
                    }
                    emit stateChanged();
                });
            } else emit stateChanged();
        });
    } else if (has("pactl")) {
        query("pactl", {"get-sink-volume", "@DEFAULT_SINK@"}, [this](const QString &value) {
            const auto match = QRegularExpression("([0-9]{1,3})%").match(value);
            if (match.hasMatch()) {
                m_volume = qBound(0, match.captured(1).toInt(), 150);
                m_volumeAvailable = true;
                m_volumeBackend = "pactl";
            }
            emit stateChanged();
        });
    }

    m_brightnessAvailable = false;
    if (has("brightnessctl")) {
        query("brightnessctl", {"get"}, [this](const QString &current) {
            query("brightnessctl", {"max"}, [this, current](const QString &maximum) {
                bool okCurrent = false, okMaximum = false;
                const int cur = current.toInt(&okCurrent);
                const int max = maximum.toInt(&okMaximum);
                if (okCurrent && okMaximum && max > 0) {
                    m_brightness = qBound(0, qRound(cur * 100.0 / max), 100);
                    m_brightnessAvailable = true;
                }
                emit stateChanged();
            });
        });
    }
    m_airplane = !m_wifi && !m_bluetooth;
    emit stateChanged();
}

bool SystemControl::toggleWifi()
{
    return runAsync("nmcli", {"radio", "wifi", m_wifi ? "off" : "on"},
                    tr("NetworkManager could not change Wi-Fi state"));
}

bool SystemControl::toggleBluetooth()
{
    return runAsync("bluetoothctl", {"power", m_bluetooth ? "off" : "on"},
                    tr("BlueZ could not change Bluetooth state"));
}

bool SystemControl::toggleAirplaneMode()
{
    if (!has("nmcli")) { emit operationFailed(tr("Airplane mode requires NetworkManager")); return false; }
    const bool enable = !m_airplane;
    const bool wifiStarted = runAsync("nmcli", {"radio", "all", enable ? "off" : "on"},
                                      tr("NetworkManager could not change radio state"));
    if (has("bluetoothctl"))
        runAsync("bluetoothctl", {"power", enable ? "off" : "on"},
                 tr("BlueZ could not change Bluetooth state"));
    return wifiStarted;
}

bool SystemControl::setVolume(int percent)
{
    percent = qBound(0, percent, 150);
    const QString backend = m_volumeBackend.isEmpty() ? (has("wpctl") ? "wpctl" : "pactl") : m_volumeBackend;
    if (backend == "wpctl")
        return runAsync("wpctl", {"set-volume", "@DEFAULT_AUDIO_SINK@", QString::number(percent) + "%"},
                        tr("PipeWire could not change the volume"));
    return runAsync("pactl", {"set-sink-volume", "@DEFAULT_SINK@", QString::number(percent) + "%"},
                    tr("PulseAudio could not change the volume"));
}

bool SystemControl::setBrightness(int percent)
{
    percent = qBound(1, percent, 100);
    return runAsync("brightnessctl", {"set", QString::number(percent) + "%"},
                    tr("Brightness control needs brightnessctl and device permissions"));
}

bool SystemControl::openNetworkSettings()
{
    const bool ok = launch({"nm-connection-editor", "gnome-control-center network", "xfce4-settings-manager"});
    if (!ok) emit operationFailed(tr("No network settings application was found"));
    return ok;
}
bool SystemControl::openBluetoothSettings()
{
    const bool ok = launch({"blueman-manager", "gnome-control-center bluetooth", "kcmshell6 kcm_bluetooth"});
    if (!ok) emit operationFailed(tr("No Bluetooth settings application was found"));
    return ok;
}
bool SystemControl::openSoundSettings()
{
    const bool ok = launch({"pavucontrol", "gnome-control-center sound", "plasma-pa"});
    if (!ok) emit operationFailed(tr("No sound settings application was found"));
    return ok;
}
bool SystemControl::openDisplaySettings()
{
    const bool ok = launch({"xfce4-display-settings", "gnome-control-center display", "kcmshell6 kcm_kscreen"});
    if (!ok) emit operationFailed(tr("No display settings application was found"));
    return ok;
}

bool SystemControl::powerAction(const QString &action)
{
    bool ok = false;
    if (action == "lock") ok = launch({"loginctl lock-session"});
    else if (action == "logout") ok = launch({"xfce4-session-logout --logout", "gnome-session-quit --logout --no-prompt"});
    else if (action == "suspend") ok = launch({"systemctl suspend", "loginctl suspend"});
    else if (action == "reboot") ok = launch({"systemctl reboot", "loginctl reboot"});
    else if (action == "shutdown") ok = launch({"systemctl poweroff", "loginctl poweroff"});
    else { emit operationFailed(tr("Unknown power action")); return false; }
    if (!ok) emit operationFailed(tr("The requested power action is not available in this session"));
    return ok;
}

bool SystemControl::toggleFlashlight()
{
    if (m_flashDevice.isEmpty()) {
        emit operationFailed(tr("This device has no flashlight LED"));
        return false;
    }
    const bool on = !m_flashlight;
    const bool started = runAsync("brightnessctl",
        {"-c", "leds", "-d", m_flashDevice, "set", on ? "100%" : "0"},
        tr("The flashlight needs brightnessctl and permission for the LED"));
    if (started) {
        m_flashlight = on;
        emit stateChanged();
    }
    return started;
}

void SystemControl::screenPower(bool on)
{
    if (!m_brightnessAvailable)
        return;     // the black overlay alone still "turns off" an OLED screen
    if (on)
        runAsync("brightnessctl", {"-r"}, tr("Brightness could not be restored"));
    else
        runAsync("brightnessctl", {"-s", "set", "0"}, tr("The backlight could not be turned off"));
}

QString SystemControl::screenshotPath() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (dir.isEmpty())
        dir = QDir::homePath();
    dir += QStringLiteral("/Screenshots");
    QDir().mkpath(dir);
    return dir + QStringLiteral("/caspian-")
           + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"))
           + QStringLiteral(".png");
}
