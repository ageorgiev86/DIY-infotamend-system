#include "radio.h"

#include <QSettings>

#include <algorithm>
#include <cmath>

using namespace radio;

Radio::Radio(std::unique_ptr<Tuner> tuner, const QString &kind, const QString &settingsFile, Timing timing, QObject *parent)
    : QObject(parent), m_tuner(std::move(tuner)), m_kind(kind), m_settingsFile(settingsFile), m_timing(timing)
{
    m_poll.setInterval(m_timing.pollMs);
    connect(&m_poll, &QTimer::timeout, this, &Radio::poll);
    m_stepTimer.setSingleShot(true);
    connect(&m_stepTimer, &QTimer::timeout, this, &Radio::measure);
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(3000);          // the SD card does not need a write per knob detent
    connect(&m_saveTimer, &QTimer::timeout, this, &Radio::save);
    m_listenTimer.setInterval(m_timing.pollMs);
    connect(&m_listenTimer, &QTimer::timeout, this, &Radio::listen);
    m_clock.start();
    load();
    start();
}

Radio::~Radio()
{
    if (m_saveTimer.isActive())
        save();
}

void Radio::start()
{
    std::string error;
    if (!m_tuner->start(error)) {
        m_status = QString::fromStdString(error);
        qWarning("radio: %s", qPrintable(m_status));
        emit statusChanged();
        return;
    }
    m_available = true;
    m_status = QStringLiteral("ready");
    qInfo("radio: %s tuner ready", qPrintable(m_kind));
    emit statusChanged();
    tuneTo(m_freq);
    applyMute();
    m_poll.start();
    if (m_stations.isEmpty())
        scan();         // first start: find what can be received here
}

// ---------------------------------------------------------------- tuning

void Radio::tuneTo(int f10k)
{
    m_freq = std::clamp(f10k, kFmMin, kFmMax);
    if (m_available)
        m_tuner->tune(m_freq);
    m_rds.reset();
    m_ps.clear();
    m_rt.clear();
    m_pollCount = 0;
    emit freqChanged();
    emit rdsChanged();
}

void Radio::tune(double mhz)
{
    stop();
    const int f = int(std::lround(mhz * 10)) * 10;      // whole 100 kHz steps
    if (f == m_freq)
        return;
    tuneTo(f);
    m_saveTimer.start();
}

void Radio::stop()
{
    if (m_mode == Idle)
        return;
    m_stepTimer.stop();
    m_listenTimer.stop();
    finish(m_mode == Scan ? m_start : m_cur);
}

void Radio::setAudioOn(bool on)
{
    if (on == m_audioOn)
        return;
    m_audioOn = on;
    applyMute();
    emit audioOnChanged();
}

void Radio::applyMute()
{
    if (m_available)
        m_tuner->setMute(!(m_audioOn && m_mode == Idle));
}

// ---------------------------------------------------------------- RDS and signal

void Radio::poll()
{
    if (m_mode != Idle)
        return;
    RdsGroup g;
    for (int n = 0; n < 3 && m_tuner->readRds(g); ++n) {
        if (m_rds.feed(g)) {
            m_ps = QString::fromLatin1(m_rds.ps().c_str());
            m_rt = QString::fromLatin1(m_rds.radioText().c_str());
            emit rdsChanged();
            learnName();
        }
    }
    if (m_pollCount++ % 10 == 0)
        readSignal();
}

void Radio::readSignal()
{
    Quality q;
    if (!m_tuner->quality(q))
        return;
    const double level = q.level / 10.0;
    if (level != m_level || q.stereo != m_stereo) {
        m_level = level;
        m_stereo = q.stereo;
        emit signalChanged();
    }
}

int Radio::bars() const
{
    if (!m_available)
        return 0;
    return std::clamp(int(m_level / 10), 0, 5);      // 5 bars from 50 dBuV
}

bool Radio::isStation(const Quality &q)
{
    return q.level >= 200 && q.usn <= 200 && q.wam <= 230 && std::abs(q.offset) <= 100;
}

// ---------------------------------------------------------------- seek and scan

void Radio::seek(int direction)
{
    if (!m_available)
        return;
    stop();
    m_mode = Seek;
    m_dir = direction >= 0 ? 1 : -1;
    m_start = m_freq;
    m_cur = m_freq;
    applyMute();
    emit seekingChanged();
    step();
}

void Radio::scan()
{
    if (!m_available)
        return;
    stop();
    m_mode = Scan;
    m_dir = 1;
    m_start = m_freq;
    m_cur = kFmMin - kFmStep;
    m_found.clear();
    applyMute();
    emit seekingChanged();
    step();
}

void Radio::step()
{
    m_cur += m_dir * kFmStep;
    if (m_mode == Scan && m_cur > kFmMax) {
        finish(m_start);
        return;
    }
    if (m_cur > kFmMax)
        m_cur = kFmMin;
    if (m_cur < kFmMin)
        m_cur = kFmMax;
    if (m_mode == Seek && m_cur == m_start) {       // all the way round: nothing else
        finish(m_start);
        return;
    }
    m_tuner->tune(m_cur);
    m_freq = m_cur;
    emit freqChanged();             // the display runs along while seeking
    m_tries = 0;
    m_stepTimer.start(m_timing.settleMs);
}

void Radio::measure()
{
    Quality q;
    if (!m_tuner->quality(q) || (!q.valid && m_tries++ < 3)) {
        m_stepTimer.start(10);
        return;
    }
    if (isStation(q)) {
        if (m_mode == Seek) {
            finish(m_cur);
            return;
        }
        // the same station is often heard 100 kHz either side: keep the strongest
        if (!m_found.isEmpty() && m_found.last().freq == m_cur - kFmStep) {
            if (q.level <= m_found.last().level) {
                step();
                return;
            }
            m_found.last() = { m_cur, QString(), q.level };
        } else {
            m_found.append({ m_cur, QString(), q.level });
        }
        // stay a moment to read the station's name for the list
        m_scanRds.reset();
        m_listenEnd = m_clock.elapsed() + m_timing.rdsWaitMs;
        m_listenTimer.start();
        return;
    }
    step();
}

void Radio::listen()
{
    RdsGroup g;
    for (int n = 0; n < 3 && m_tuner->readRds(g); ++n)
        m_scanRds.feed(g);
    if (!m_scanRds.ps().empty())
        m_found.last().name = QString::fromLatin1(m_scanRds.ps().c_str());
    if (m_found.last().name.isEmpty() && m_clock.elapsed() < m_listenEnd)
        return;
    m_listenTimer.stop();
    step();
}

void Radio::finish(int f10k)
{
    const Mode mode = m_mode;
    m_mode = Idle;
    if (mode == Scan) {
        // keep the names already learned for frequencies still found
        for (Station &s : m_found)
            for (const Station &old : std::as_const(m_stations))
                if (old.freq == s.freq && s.name.isEmpty())
                    s.name = old.name;
        m_stations = m_found;
        qInfo("radio: scan found %lld stations", qlonglong(m_stations.size()));
        emit stationsChanged();
    }
    tuneTo(f10k);
    applyMute();
    m_saveTimer.start();
    emit seekingChanged();
}

// ---------------------------------------------------------------- station list

QVariantList Radio::stations() const
{
    QVariantList out;
    for (const Station &s : m_stations)
        out.append(QVariantMap { { QStringLiteral("f"), s.freq / 100.0 }, { QStringLiteral("n"), s.name } });
    return out;
}

QString Radio::stationName(double mhz) const
{
    const int f = int(std::lround(mhz * 10)) * 10;
    if (f == m_freq && !m_ps.isEmpty())
        return m_ps;
    for (const Station &s : m_stations)
        if (s.freq == f)
            return s.name;
    return QString();
}

void Radio::learnName()
{
    if (m_ps.isEmpty())
        return;
    for (Station &s : m_stations) {
        if (s.freq == m_freq) {
            if (s.name != m_ps) {
                s.name = m_ps;
                emit stationsChanged();
                m_saveTimer.start();
            }
            return;
        }
    }
    // a station with RDS that the scan missed (or no scan yet): add it
    m_stations.append({ m_freq, m_ps, int(m_level * 10) });
    std::sort(m_stations.begin(), m_stations.end(), [](const Station &a, const Station &b) { return a.freq < b.freq; });
    emit stationsChanged();
    m_saveTimer.start();
}

void Radio::load()
{
    if (m_settingsFile.isEmpty())
        return;
    QSettings s(m_settingsFile, QSettings::IniFormat);
    m_freq = std::clamp(s.value(QStringLiteral("freq"), m_freq).toInt(), kFmMin, kFmMax);
    const int n = s.beginReadArray(QStringLiteral("stations"));
    for (int i = 0; i < n; ++i) {
        s.setArrayIndex(i);
        m_stations.append({ s.value(QStringLiteral("f")).toInt(), s.value(QStringLiteral("name")).toString() });
    }
    s.endArray();
}

void Radio::save() const
{
    if (m_settingsFile.isEmpty())
        return;
    QSettings s(m_settingsFile, QSettings::IniFormat);
    s.setValue(QStringLiteral("freq"), m_freq);
    s.beginWriteArray(QStringLiteral("stations"), int(m_stations.size()));
    for (int i = 0; i < m_stations.size(); ++i) {
        s.setArrayIndex(i);
        s.setValue(QStringLiteral("f"), m_stations[i].freq);
        s.setValue(QStringLiteral("name"), m_stations[i].name);
    }
    s.endArray();
}
