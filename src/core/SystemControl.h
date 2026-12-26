#pragma once

#include <QObject>
#include <QtQml/QQmlEngine>
#include <QStringList>
#include <functional>

class SystemControl : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool wifiEnabled READ wifiEnabled NOTIFY stateChanged)
    Q_PROPERTY(bool bluetoothEnabled READ bluetoothEnabled NOTIFY stateChanged)
    Q_PROPERTY(bool airplaneMode READ airplaneMode NOTIFY stateChanged)
    Q_PROPERTY(int volume READ volume NOTIFY stateChanged)
    Q_PROPERTY(int brightness READ brightness NOTIFY stateChanged)
    Q_PROPERTY(bool volumeAvailable READ volumeAvailable NOTIFY stateChanged)
    Q_PROPERTY(bool brightnessAvailable READ brightnessAvailable NOTIFY stateChanged)
    Q_PROPERTY(bool flashlightAvailable READ flashlightAvailable CONSTANT)
    Q_PROPERTY(bool flashlight READ flashlight NOTIFY stateChanged)

public:
    explicit SystemControl(QObject *parent = nullptr);
    bool wifiEnabled() const { return m_wifi; }
    bool bluetoothEnabled() const { return m_bluetooth; }
    bool airplaneMode() const { return m_airplane; }
    int volume() const { return m_volume; }
    int brightness() const { return m_brightness; }
    bool volumeAvailable() const { return m_volumeAvailable; }
    bool brightnessAvailable() const { return m_brightnessAvailable; }
    bool flashlightAvailable() const { return !m_flashDevice.isEmpty(); }
    bool flashlight() const { return m_flashlight; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool toggleWifi();
    Q_INVOKABLE bool toggleBluetooth();
    Q_INVOKABLE bool toggleAirplaneMode();
    Q_INVOKABLE bool setVolume(int percent);
    Q_INVOKABLE bool setBrightness(int percent);
    Q_INVOKABLE bool openNetworkSettings();
    Q_INVOKABLE bool openBluetoothSettings();
    Q_INVOKABLE bool openSoundSettings();
    Q_INVOKABLE bool openDisplaySettings();
    Q_INVOKABLE bool powerAction(const QString &action);
    // LED torch (/sys/class/leds/*torch*|*flash*) through brightnessctl
    Q_INVOKABLE bool toggleFlashlight();
    // Backlight off/on around the black "screen off" overlay (brightnessctl -s / -r)
    Q_INVOKABLE void screenPower(bool on);
    // ~/Pictures/Screenshots/caspian-<date>.png (directory is created)
    Q_INVOKABLE QString screenshotPath() const;

signals:
    void stateChanged();
    void operationFailed(const QString &message);

private:
    static bool has(const QString &program);
    static bool launch(const QStringList &candidates);
    void query(const QString &program, const QStringList &args,
               const std::function<void(const QString &)> &callback);
    bool runAsync(const QString &program, const QStringList &args,
                  const QString &failureMessage);

    bool m_wifi = false;
    bool m_bluetooth = false;
    bool m_airplane = false;
    int m_volume = 50;
    int m_brightness = 50;
    bool m_volumeAvailable = false;
    bool m_brightnessAvailable = false;
    QString m_volumeBackend;
    QString m_flashDevice;
    bool m_flashlight = false;
};
