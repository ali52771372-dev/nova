// LiveTileService.h - lightweight, real system data for Caspian tiles.
#pragma once

#include <QObject>
#include <QHash>
#include <QSet>
#include <QVariantMap>
#include <QTimer>
#include <QtQml/QQmlEngine>

class LiveTileService : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString timeText READ timeText NOTIFY dataChanged FINAL)
    Q_PROPERTY(QString dateText READ dateText NOTIFY dataChanged FINAL)
    Q_PROPERTY(int batteryPercent READ batteryPercent NOTIFY dataChanged FINAL)
    Q_PROPERTY(bool batteryAvailable READ batteryAvailable NOTIFY dataChanged FINAL)
    // ---- desktop/tablet widget panel data (updated every refresh)
    Q_PROPERTY(int cpuPercent READ cpuPercent NOTIFY dataChanged FINAL)
    Q_PROPERTY(int memPercent READ memPercent NOTIFY dataChanged FINAL)
    Q_PROPERTY(QString memText READ memText NOTIFY dataChanged FINAL)
    Q_PROPERTY(int diskPercent READ diskPercent NOTIFY dataChanged FINAL)
    Q_PROPERTY(QString diskText READ diskText NOTIFY dataChanged FINAL)
    Q_PROPERTY(QString uptimeText READ uptimeText NOTIFY dataChanged FINAL)
    Q_PROPERTY(QString temperatureText READ temperatureText NOTIFY dataChanged FINAL)
    Q_PROPERTY(QString networkText READ networkText NOTIFY dataChanged FINAL)

public:
    explicit LiveTileService(QObject *parent = nullptr);

    QString timeText() const;
    QString dateText() const;
    int batteryPercent() const { return m_batteryPercent; }
    bool batteryAvailable() const { return m_batteryAvailable; }
    int cpuPercent() const { return m_cpuPercent; }
    int memPercent() const { return m_memPercent; }
    QString memText() const { return m_memText; }
    int diskPercent() const { return m_diskPercent; }
    QString diskText() const { return m_diskText; }
    QString uptimeText() const { return m_uptimeText; }
    QString temperatureText() const { return m_tempText; }
    QString networkText() const { return m_netText; }

    // Quick-note widget: one plain text file under ~/.local/share/caspian/
    Q_INVOKABLE QString loadQuickNote() const;
    Q_INVOKABLE bool saveQuickNote(const QString &text) const;

    // Returns an empty map for ordinary application tiles. Recognized tile
    // categories are clock/calendar, battery/power, network and system.
    Q_INVOKABLE QVariantMap tileInfo(const QString &appId, const QString &name) const;

    // Per-app live content channel (Phase 4): apps (or the caspiand daemon) push a
    // {value, subtitle, heading, kind} map for their tile; tileInfo() returns
    // it in preference to the built-in system kinds, so third-party app tiles
    // can show live content (message counts, weather, now-playing, ...).
    Q_INVOKABLE void setLiveContent(const QString &appId, const QVariantMap &content);
    Q_INVOKABLE QVariantMap liveContent(const QString &appId) const;
    Q_INVOKABLE void clearLiveContent(const QString &appId);

    // Pause the 2 s system poll when no consumer (WidgetPanel, system tile) is
    // visible. The shell calls setActive(false) when Start is hidden and no
    // widget panel is shown, cutting ~0.25% steady CPU and stopping the
    // per-tick QStorageInfo statvfs that wakes the storage device.
    Q_INVOKABLE void setActive(bool on);
    Q_INVOKABLE void setSlowInterval(int ms);

signals:
    void dataChanged();

private slots:
    void refresh();

private:
    void readBattery();
    void readLiveDrops();
    void readSystem();
    void readStorage();   // only when a consumer needs disk stats (lazy)
    int m_cpuPercent = 0;
    int m_memPercent = 0;
    QString m_memText;
    int m_diskPercent = 0;
    QString m_diskText;
    QString m_uptimeText;
    QString m_tempText;
    QString m_netText;
    qint64 m_prevTotal = 0;
    qint64 m_prevIdle = 0;
    int m_batteryPercent = -1;
    bool m_batteryAvailable = false;
    QTimer m_timer;
    bool m_active = true;
    int m_intervalMs = 2000;
    // Cached meminfo from the last readSystem() so tileInfo() does not re-read
    // /proc/meminfo (the old code read it again per system tile, per paint).
    double m_memTotalKb = 0;
    double m_memAvailKb = 0;
    // Per-app live content pushed via setLiveContent() (Phase 4).
    QHash<QString, QVariantMap> m_liveContent;
    QSet<QString> m_dropApps;   // apps whose content came from a drop file
};
