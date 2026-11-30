#include "dspcontrol.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QtMath>

namespace {

const int kEqFreqs[10] = { 31, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 };
const double kEqQ = 1.41;                         // one-octave bands
const double kLoudnessBoost[3] = { 5.0, 8.0, 11.0 };
const double kSpeedDbPerKmh[4] = { 0.0, 0.03, 0.05, 0.08 };
const double kSpeedMaxDb = 8.0;

// Same attenuation as the balance screen shows: each step takes 10 % off the far side.
double channelGainDb(int channel, int outputs, const DspControl::Sound &s)
{
    const bool left = channel % 2 == 0;
    const bool front = outputs < 4 || channel < 2;   // stereo: no rear channels, fader has no effect
    double level = 1.0;
    if (left && s.balance > 0) level *= 1.0 - s.balance / 10.0;
    if (!left && s.balance < 0) level *= 1.0 + s.balance / 10.0;
    if (outputs >= 4) {
        if (front && s.fader < 0) level *= 1.0 + s.fader / 10.0;
        if (!front && s.fader > 0) level *= 1.0 - s.fader / 10.0;
    }
    return 20.0 * std::log10(qMax(level, 0.01));
}

QJsonArray range(int n)
{
    QJsonArray a;
    for (int i = 0; i < n; ++i)
        a.append(i);
    return a;
}

} // namespace

DspControl::DspControl(const QUrl &url, QObject *parent)
    : QObject(parent), m_url(url)
{
    m_reconnect.setInterval(3000);
    connect(&m_reconnect, &QTimer::timeout, this, [this] {
        if (m_socket.state() == QAbstractSocket::UnconnectedState)
            m_socket.open(m_url);
    });
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(80);                   // knob turns arrive in bursts
    connect(&m_debounce, &QTimer::timeout, this, &DspControl::pushConfig);

    connect(&m_socket, &QWebSocket::connected, this, [this] {
        setStatus(QStringLiteral("Свързване с CamillaDSP…"));
        sendCommand(QStringLiteral("GetConfigJson"));
    });
    connect(&m_socket, &QWebSocket::disconnected, this, [this] {
        const bool was = m_ready;
        m_ready = false;
        m_sentVolume = 1e9;
        setStatus(QStringLiteral("CamillaDSP не работи"));
        if (was)
            emit stateChanged();
    });
    connect(&m_socket, &QWebSocket::textMessageReceived, this, &DspControl::onMessage);

    if (m_url.isEmpty()) {
        m_status = QStringLiteral("звуковата обработка е изключена");
        return;
    }
    setStatus(QStringLiteral("CamillaDSP не работи"));
    m_socket.open(m_url);
    m_reconnect.start();
}

DspControl::~DspControl()
{
    m_reconnect.stop();
    m_socket.disconnect(this);
    m_socket.close();       // a proper close frame, so CamillaDSP drops the client at once
}

int DspControl::outputs() const
{
    return m_devices.value(QStringLiteral("playback")).toObject().value(QStringLiteral("channels")).toInt(0);
}

void DspControl::setStatus(const QString &status)
{
    if (status == m_status)
        return;
    m_status = status;
    emit stateChanged();
}

void DspControl::send(const QJsonObject &command)
{
    if (m_socket.state() == QAbstractSocket::ConnectedState)
        m_socket.sendTextMessage(QString::fromUtf8(QJsonDocument(command).toJson(QJsonDocument::Compact)));
}

void DspControl::sendCommand(const QString &name)
{
    // commands without arguments are sent as a bare JSON string
    if (m_socket.state() == QAbstractSocket::ConnectedState)
        m_socket.sendTextMessage(QLatin1Char('"') + name + QLatin1Char('"'));
}

void DspControl::onMessage(const QString &text)
{
    const QJsonObject reply = QJsonDocument::fromJson(text.toUtf8()).object();
    for (auto it = reply.begin(); it != reply.end(); ++it) {
        const QJsonObject body = it.value().toObject();
        const bool ok = body.value(QStringLiteral("result")).toString() == QLatin1String("Ok");
        if (it.key() == QLatin1String("GetConfigJson")) {
            const QJsonObject config = QJsonDocument::fromJson(body.value(QStringLiteral("value")).toString().toUtf8()).object();
            if (!ok || !config.contains(QStringLiteral("devices"))) {
                setStatus(QStringLiteral("CamillaDSP няма конфигурация с устройства"));
                return;
            }
            m_devices = config.value(QStringLiteral("devices")).toObject();
            m_ready = true;
            setStatus(QString());
            pushConfig();
            pushVolume();
        } else if (!ok) {
            setStatus(QStringLiteral("CamillaDSP отказа %1: %2").arg(it.key(), body.value(QStringLiteral("result")).toString()));
            qWarning("dsp: %s refused: %s", qPrintable(it.key()), qPrintable(text));
        } else if (it.key() == QLatin1String("SetConfigJson")) {
            setStatus(QString());
        }
    }
}

void DspControl::setSound(const QVariantMap &sound)
{
    Sound s;
    const QVariantList eq = sound.value(QStringLiteral("eq")).toList();
    for (int i = 0; i < 10 && i < eq.size(); ++i)
        s.eq[i] = qBound(-12, eq.at(i).toInt(), 12);
    s.balance = qBound(-9, sound.value(QStringLiteral("balance")).toInt(), 9);
    s.fader = qBound(-9, sound.value(QStringLiteral("fader")).toInt(), 9);
    s.loudness = sound.value(QStringLiteral("loudness")).toBool();
    s.loudnessLevel = qBound(0, sound.value(QStringLiteral("loudnessLevel")).toInt(), 2);
    m_sound = s;
    m_debounce.start();
}

void DspControl::setVolume(int step, bool muted)
{
    m_volume = qBound(0, step, 30);
    m_muted = muted;
    pushVolume();
}

void DspControl::setSpeed(double kmh, int level)
{
    m_speed = qMax(0.0, kmh);
    m_speedLevel = qBound(0, level, 3);
    pushVolume();
}

double DspControl::volumeDb(int step, double kmh, int speedLevel)
{
    if (step <= 0)
        return -100.0;
    const double base = -60.0 + 2.0 * qBound(0, step, 30);          // step 30 = 0 dB
    const double boost = qMin(kSpeedMaxDb, qMax(0.0, kmh) * kSpeedDbPerKmh[qBound(0, speedLevel, 3)]);
    return qMin(0.0, base + boost);                                   // never above 0 dB: no clipping
}

void DspControl::pushVolume()
{
    if (!m_ready)
        return;
    const double db = volumeDb(m_volume, m_speed, m_speedLevel);
    if (qAbs(db - m_sentVolume) > 0.05) {
        send({ { QStringLiteral("SetVolume"), db } });
        m_sentVolume = db;
    }
    send({ { QStringLiteral("SetMute"), m_muted } });
}

void DspControl::pushConfig()
{
    if (!m_ready)
        return;
    const QJsonObject config = buildConfig(m_devices, m_sound);
    send({ { QStringLiteral("SetConfigJson"),
             QString::fromUtf8(QJsonDocument(config).toJson(QJsonDocument::Compact)) } });
}

QJsonObject DspControl::buildConfig(const QJsonObject &devices, const Sound &sound)
{
    const int in = devices.value(QStringLiteral("capture")).toObject().value(QStringLiteral("channels")).toInt(2);
    const int out = devices.value(QStringLiteral("playback")).toObject().value(QStringLiteral("channels")).toInt(2);

    QJsonObject filters;
    QJsonArray tone;
    for (int i = 0; i < 10; ++i) {
        const QString name = QStringLiteral("eq_%1").arg(kEqFreqs[i]);
        filters.insert(name, QJsonObject{
            { QStringLiteral("type"), QStringLiteral("Biquad") },
            { QStringLiteral("parameters"), QJsonObject{
                { QStringLiteral("type"), QStringLiteral("Peaking") },
                { QStringLiteral("freq"), kEqFreqs[i] },
                { QStringLiteral("gain"), sound.eq.value(i) },
                { QStringLiteral("q"), kEqQ } } } });
        tone.append(name);
    }
    if (sound.loudness) {
        const double boost = kLoudnessBoost[qBound(0, sound.loudnessLevel, 2)];
        filters.insert(QStringLiteral("loudness"), QJsonObject{
            { QStringLiteral("type"), QStringLiteral("Loudness") },
            { QStringLiteral("parameters"), QJsonObject{
                { QStringLiteral("fader"), QStringLiteral("Main") },
                { QStringLiteral("reference_level"), -25.0 },
                { QStringLiteral("high_boost"), boost },
                { QStringLiteral("low_boost"), boost } } } });
        tone.append(QStringLiteral("loudness"));
    }

    QJsonArray pipeline;
    QJsonObject mixers;
    if (out != in) {
        // stereo source to every output: even outputs get left, odd get right
        QJsonArray mapping;
        for (int dest = 0; dest < out; ++dest) {
            mapping.append(QJsonObject{
                { QStringLiteral("dest"), dest },
                { QStringLiteral("sources"), QJsonArray{ QJsonObject{
                    { QStringLiteral("channel"), dest % qMax(1, in) },
                    { QStringLiteral("gain"), 0 },
                    { QStringLiteral("inverted"), false } } } } });
        }
        mixers.insert(QStringLiteral("to_outputs"), QJsonObject{
            { QStringLiteral("channels"), QJsonObject{ { QStringLiteral("in"), in }, { QStringLiteral("out"), out } } },
            { QStringLiteral("mapping"), mapping } });
        pipeline.append(QJsonObject{ { QStringLiteral("type"), QStringLiteral("Mixer") },
                                     { QStringLiteral("name"), QStringLiteral("to_outputs") } });
    }

    pipeline.append(QJsonObject{ { QStringLiteral("type"), QStringLiteral("Filter") },
                                 { QStringLiteral("channels"), range(out) },
                                 { QStringLiteral("names"), tone } });

    for (int ch = 0; ch < out; ++ch) {
        const QString name = QStringLiteral("level_%1").arg(ch);
        filters.insert(name, QJsonObject{
            { QStringLiteral("type"), QStringLiteral("Gain") },
            { QStringLiteral("parameters"), QJsonObject{
                { QStringLiteral("gain"), std::round(channelGainDb(ch, out, sound) * 100.0) / 100.0 },
                { QStringLiteral("inverted"), false } } } });
        pipeline.append(QJsonObject{ { QStringLiteral("type"), QStringLiteral("Filter") },
                                     { QStringLiteral("channels"), QJsonArray{ ch } },
                                     { QStringLiteral("names"), QJsonArray{ name } } });
    }

    QJsonObject config{
        { QStringLiteral("devices"), devices },
        { QStringLiteral("filters"), filters },
        { QStringLiteral("pipeline"), pipeline },
    };
    if (!mixers.isEmpty())
        config.insert(QStringLiteral("mixers"), mixers);
    return config;
}
