#include "audio/dspcontrol.h"

#include <QJsonArray>
#include <QtTest>

namespace {

QJsonObject devices(int in, int out)
{
    return {
        { QStringLiteral("samplerate"), 48000 },
        { QStringLiteral("chunksize"), 1024 },
        { QStringLiteral("capture"), QJsonObject{ { QStringLiteral("type"), QStringLiteral("Alsa") }, { QStringLiteral("channels"), in } } },
        { QStringLiteral("playback"), QJsonObject{ { QStringLiteral("type"), QStringLiteral("Alsa") }, { QStringLiteral("channels"), out } } },
    };
}

double levelGain(const QJsonObject &config, int ch)
{
    return config.value(QStringLiteral("filters")).toObject().value(QStringLiteral("level_%1").arg(ch)).toObject()
        .value(QStringLiteral("parameters")).toObject().value(QStringLiteral("gain")).toDouble();
}

} // namespace

class TestDsp : public QObject
{
    Q_OBJECT

private slots:
    void stereoFlat()
    {
        const QJsonObject c = DspControl::buildConfig(devices(2, 2), DspControl::Sound());
        QCOMPARE(c.value(QStringLiteral("devices")).toObject(), devices(2, 2));   // devices kept as they were
        QVERIFY(!c.contains(QStringLiteral("mixers")));                           // 2 in, 2 out: no mixer
        const QJsonObject filters = c.value(QStringLiteral("filters")).toObject();
        QCOMPARE(filters.size(), 10 + 2);                                          // 10 bands + 2 levels, no loudness
        const QJsonObject band = filters.value(QStringLiteral("eq_1000")).toObject();
        QCOMPARE(band.value(QStringLiteral("type")).toString(), QStringLiteral("Biquad"));
        QCOMPARE(band.value(QStringLiteral("parameters")).toObject().value(QStringLiteral("type")).toString(), QStringLiteral("Peaking"));
        QCOMPARE(levelGain(c, 0), 0.0);
        QCOMPARE(levelGain(c, 1), 0.0);
        // tone filters on both channels, then one level step per channel
        const QJsonArray pipeline = c.value(QStringLiteral("pipeline")).toArray();
        QCOMPARE(pipeline.size(), 3);
        QCOMPARE(pipeline.at(0).toObject().value(QStringLiteral("channels")).toArray(), QJsonArray({ 0, 1 }));
        QCOMPARE(pipeline.at(0).toObject().value(QStringLiteral("names")).toArray().size(), 10);
    }

    void eqLoudnessBalance()
    {
        DspControl::Sound s;
        s.eq[0] = 6;
        s.eq[9] = -3;
        s.loudness = true;
        s.loudnessLevel = 2;
        s.balance = 5;          // to the right: left channel down by 50 %
        const QJsonObject c = DspControl::buildConfig(devices(2, 2), s);
        const QJsonObject filters = c.value(QStringLiteral("filters")).toObject();
        QCOMPARE(filters.value(QStringLiteral("eq_31")).toObject().value(QStringLiteral("parameters")).toObject().value(QStringLiteral("gain")).toInt(), 6);
        QCOMPARE(filters.value(QStringLiteral("eq_16000")).toObject().value(QStringLiteral("parameters")).toObject().value(QStringLiteral("gain")).toInt(), -3);
        const QJsonObject loud = filters.value(QStringLiteral("loudness")).toObject().value(QStringLiteral("parameters")).toObject();
        QCOMPARE(loud.value(QStringLiteral("fader")).toString(), QStringLiteral("Main"));
        QCOMPARE(loud.value(QStringLiteral("high_boost")).toDouble(), 11.0);
        QVERIFY(c.value(QStringLiteral("pipeline")).toArray().at(0).toObject().value(QStringLiteral("names")).toArray().contains(QStringLiteral("loudness")));
        QCOMPARE(levelGain(c, 0), -6.02);       // 20 log10(0.5)
        QCOMPARE(levelGain(c, 1), 0.0);
    }

    void fourOutputsFader()
    {
        DspControl::Sound s;
        s.fader = -9;           // to the rear: front at 10 %
        const QJsonObject c = DspControl::buildConfig(devices(2, 4), s);
        const QJsonObject mixer = c.value(QStringLiteral("mixers")).toObject().value(QStringLiteral("to_outputs")).toObject();
        QCOMPARE(mixer.value(QStringLiteral("channels")).toObject().value(QStringLiteral("out")).toInt(), 4);
        const QJsonArray mapping = mixer.value(QStringLiteral("mapping")).toArray();
        QCOMPARE(mapping.size(), 4);
        // rear left (2) gets the left input, rear right (3) the right one
        QCOMPARE(mapping.at(2).toObject().value(QStringLiteral("sources")).toArray().at(0).toObject().value(QStringLiteral("channel")).toInt(), 0);
        QCOMPARE(mapping.at(3).toObject().value(QStringLiteral("sources")).toArray().at(0).toObject().value(QStringLiteral("channel")).toInt(), 1);
        QCOMPARE(c.value(QStringLiteral("pipeline")).toArray().at(0).toObject().value(QStringLiteral("type")).toString(), QStringLiteral("Mixer"));
        QCOMPARE(levelGain(c, 0), -20.0);
        QCOMPARE(levelGain(c, 1), -20.0);
        QCOMPARE(levelGain(c, 2), 0.0);
        QCOMPARE(levelGain(c, 3), 0.0);
    }

    void faderIgnoredOnStereo()
    {
        DspControl::Sound s;
        s.fader = 9;
        const QJsonObject c = DspControl::buildConfig(devices(2, 2), s);
        QCOMPARE(levelGain(c, 0), 0.0);
        QCOMPARE(levelGain(c, 1), 0.0);
    }

    void volume()
    {
        QCOMPARE(DspControl::volumeDb(0, 0, 0), -100.0);     // step 0 is silence
        QCOMPARE(DspControl::volumeDb(30, 0, 0), 0.0);
        QCOMPARE(DspControl::volumeDb(15, 0, 0), -30.0);
        QCOMPARE(DspControl::volumeDb(15, 100, 0), -30.0);   // speed volume off
        QCOMPARE(DspControl::volumeDb(15, 100, 2), -25.0);   // 0.05 dB per km/h
        QCOMPARE(DspControl::volumeDb(15, 200, 3), -22.0);   // boost capped at 8 dB
        QCOMPARE(DspControl::volumeDb(29, 130, 3), 0.0);     // never above 0 dB
    }
};

QTEST_GUILESS_MAIN(TestDsp)
#include "tst_dsp.moc"
