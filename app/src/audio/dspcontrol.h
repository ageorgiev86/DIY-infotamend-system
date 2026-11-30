#pragma once

#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>
#include <QWebSocket>

// Drives CamillaDSP over its websocket: the sound settings from the UI
// (10-band equalizer, loudness, balance, front/rear fader) become a new
// processing config, and the volume and mute go to CamillaDSP's main fader.
//
// The audio devices are not ours to choose: they are read from the config
// CamillaDSP was started with, so the same app works with a stereo DAC on
// the Zero 2 W and with the 8-channel PCM3168A on the CM4.
// QML sees one instance as the singleton "Dsp".
class DspControl : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool connected READ connected NOTIFY stateChanged)
    Q_PROPERTY(QString status READ status NOTIFY stateChanged)
    Q_PROPERTY(int outputs READ outputs NOTIFY stateChanged)

public:
    struct Sound {
        QList<int> eq = QList<int>(10, 0);  // dB per band, -12..12
        int balance = 0;                    // -9 left .. 9 right
        int fader = 0;                      // -9 rear .. 9 front
        bool loudness = false;
        int loudnessLevel = 1;              // 0 low, 1 medium, 2 high
    };

    explicit DspControl(const QUrl &url, QObject *parent = nullptr);
    ~DspControl() override;

    bool connected() const { return m_ready; }
    QString status() const { return m_status; }
    int outputs() const;

    // From QML: { eq: [10 x dB], balance, fader, loudness, loudnessLevel }
    Q_INVOKABLE void setSound(const QVariantMap &sound);
    // Volume step 0..30 as in the UI, and mute.
    Q_INVOKABLE void setVolume(int step, bool muted);
    // Speed-dependent volume: km/h and level 0 (off) .. 3 (high).
    Q_INVOKABLE void setSpeed(double kmh, int level);

    // The processing config for the given devices section. Public for tests.
    static QJsonObject buildConfig(const QJsonObject &devices, const Sound &sound);
    // Main volume in dB for a UI step and the speed boost.
    static double volumeDb(int step, double kmh, int speedLevel);

signals:
    void stateChanged();

private:
    void send(const QJsonObject &command);
    void sendCommand(const QString &name);
    void pushConfig();
    void pushVolume();
    void onMessage(const QString &text);
    void setStatus(const QString &status);

    QUrl m_url;
    QWebSocket m_socket;
    QTimer m_reconnect;
    QTimer m_debounce;
    QJsonObject m_devices;      // from CamillaDSP's running config
    bool m_ready = false;       // connected and devices known
    QString m_status;

    Sound m_sound;
    int m_volume = 12;
    bool m_muted = false;
    double m_speed = 0;
    int m_speedLevel = 0;
    double m_sentVolume = 1e9;
};
