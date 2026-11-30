#pragma once

#include "rds.h"
#include "tuner.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QVariantList>

#include <memory>

// FM radio for the screens (QML singleton "Radio"): tuning, seek, band scan,
// station list, RDS name and text, signal. Works with any Tuner: the TEF6686
// driver or the simulated one.
class Radio : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY statusChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString kind READ kind CONSTANT)
    Q_PROPERTY(double freq READ freq NOTIFY freqChanged)
    Q_PROPERTY(QString ps READ ps NOTIFY rdsChanged)
    Q_PROPERTY(QString radioText READ radioText NOTIFY rdsChanged)
    Q_PROPERTY(double level READ level NOTIFY signalChanged)
    Q_PROPERTY(int bars READ bars NOTIFY signalChanged)
    Q_PROPERTY(bool stereo READ stereo NOTIFY signalChanged)
    Q_PROPERTY(bool seeking READ seeking NOTIFY seekingChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY seekingChanged)
    Q_PROPERTY(QVariantList stations READ stations NOTIFY stationsChanged)
    Q_PROPERTY(bool audioOn READ audioOn WRITE setAudioOn NOTIFY audioOnChanged)

public:
    struct Timing {
        int pollMs = 40;        // RDS is read this often; signal every 10th time
        int settleMs = 40;      // wait after tuning before the signal is measured
        int rdsWaitMs = 1500;   // band scan: how long to listen for a station's name
    };

    // settingsFile: where the frequency and station list are kept (empty: not kept)
    Radio(std::unique_ptr<radio::Tuner> tuner, const QString &kind, const QString &settingsFile,
          Timing timing, QObject *parent = nullptr);
    ~Radio() override;

    bool available() const { return m_available; }
    QString status() const { return m_status; }
    QString kind() const { return m_kind; }
    double freq() const { return m_freq / 100.0; }
    QString ps() const { return m_ps; }
    QString radioText() const { return m_rt; }
    double level() const { return m_level; }
    int bars() const;
    bool stereo() const { return m_stereo; }
    bool seeking() const { return m_mode != Idle; }
    bool scanning() const { return m_mode == Scan; }
    QVariantList stations() const;
    bool audioOn() const { return m_audioOn; }
    void setAudioOn(bool on);

    Q_INVOKABLE void tune(double mhz);
    Q_INVOKABLE void seek(int direction);
    Q_INVOKABLE void scan();
    Q_INVOKABLE void stop();
    Q_INVOKABLE QString stationName(double mhz) const;

    // what counts as a station when seeking or scanning
    static bool isStation(const radio::Quality &q);

signals:
    void statusChanged();
    void freqChanged();
    void rdsChanged();
    void signalChanged();
    void seekingChanged();
    void stationsChanged();
    void audioOnChanged();

private:
    enum Mode { Idle, Seek, Scan };
    struct Station { int freq; QString name; int level = 0; };

    void start();
    void tuneTo(int f10k);
    void poll();
    void readSignal();
    void step();
    void measure();
    void listen();
    void finish(int f10k);
    void applyMute();
    void learnName();
    void load();
    void save() const;

    std::unique_ptr<radio::Tuner> m_tuner;
    QString m_kind;
    QString m_settingsFile;
    Timing m_timing;
    QTimer m_poll;
    QTimer m_stepTimer;
    QTimer m_saveTimer;
    QTimer m_listenTimer;
    QElapsedTimer m_clock;
    qint64 m_listenEnd = 0;
    radio::RdsDecoder m_scanRds;
    int m_pollCount = 0;

    bool m_available = false;
    QString m_status;
    int m_freq = 9620;
    radio::RdsDecoder m_rds;
    QString m_ps;
    QString m_rt;
    double m_level = 0;
    bool m_stereo = false;
    bool m_audioOn = false;
    QList<Station> m_stations;

    Mode m_mode = Idle;
    int m_dir = 1;
    int m_start = 0;
    int m_cur = 0;
    int m_tries = 0;
    QList<Station> m_found;
};
