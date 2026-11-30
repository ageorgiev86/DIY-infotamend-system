#include "radio/mocktuner.h"
#include "radio/radio.h"
#include "radio/rds.h"
#include "radio/tef6686.h"

#include <QTemporaryDir>
#include <QTest>

#include <map>

using namespace radio;

// I2C bus that records writes and answers reads from a table keyed by [module, command].
class FakeBus : public I2cBus
{
public:
    std::vector<std::vector<uint8_t>> writes;
    std::map<std::pair<int, int>, std::vector<std::vector<uint16_t>>> answers;   // consumed in order, last one repeats
    bool present = true;

    void answer(int module, int cmd, std::vector<uint16_t> words) { answers[{ module, cmd }].push_back(std::move(words)); }

    bool transfer(const uint8_t *w, size_t wn, uint8_t *r, size_t rn) override
    {
        if (!present)
            return false;
        if (!rn) {
            writes.emplace_back(w, w + wn);
            return true;
        }
        auto it = answers.find({ w[0], w[1] });
        std::vector<uint16_t> words;
        if (it != answers.end() && !it->second.empty()) {
            words = it->second.front();
            if (it->second.size() > 1)
                it->second.erase(it->second.begin());
        }
        words.resize(rn / 2);
        for (size_t i = 0; i < rn / 2; ++i) {
            r[i * 2] = uint8_t(words[i] >> 8);
            r[i * 2 + 1] = uint8_t(words[i]);
        }
        return true;
    }
};

static std::vector<uint8_t> bytes(std::initializer_list<int> list)
{
    std::vector<uint8_t> v;
    for (int b : list)
        v.push_back(uint8_t(b));
    return v;
}

class TestRadio : public QObject
{
    Q_OBJECT

private slots:
    // ------------------------------------------------------------ RDS

    void rdsNeedsEachCharacterTwice()
    {
        RdsDecoder d;
        for (int seg = 0; seg < 4; ++seg)
            QVERIFY(!d.feed(psGroup(0x2205, 10, "NEWS FM", seg)));
        QCOMPARE(d.ps(), std::string());
        bool changed = false;
        for (int seg = 0; seg < 4; ++seg)
            changed |= d.feed(psGroup(0x2205, 10, "NEWS FM", seg));
        QVERIFY(changed);
        QCOMPARE(d.ps(), std::string("NEWS FM"));
        QCOMPARE(d.pi, uint16_t(0x2205));
        QCOMPARE(d.pty, 10);
        QVERIFY(d.tp);
    }

    void rdsIgnoresBadBlocks()
    {
        RdsDecoder d;
        for (int pass = 0; pass < 2; ++pass)
            for (int seg = 0; seg < 4; ++seg)
                d.feed(psGroup(1, 0, "RADIO 1", seg));
        QCOMPARE(d.ps(), std::string("RADIO 1"));
        // a corrupted name segment (uncorrectable block D) must not change it
        RdsGroup bad = psGroup(1, 0, "XXXXXXXX", 0);
        bad.errors[3] = 3;
        QVERIFY(!d.feed(bad));
        QCOMPARE(d.ps(), std::string("RADIO 1"));
        // nor a group whose block B is unreadable
        bad = psGroup(1, 0, "XXXXXXXX", 1);
        bad.errors[1] = 2;
        QVERIFY(!d.feed(bad));
        QCOMPARE(d.ps(), std::string("RADIO 1"));
    }

    void rdsRadioText()
    {
        RdsDecoder d;
        const std::string text = "News every hour on the hour";
        for (int pass = 0; pass < 2; ++pass)
            for (int seg = 0; seg < rtSegments(text); ++seg)
                d.feed(rtGroup(1, 0, text, seg, false));
        QCOMPARE(d.radioText(), text);
        // A/B flag flips: the station sends a new text, the old one is replaced once complete
        const std::string next = "Traffic: A1 clear";
        for (int pass = 0; pass < 2; ++pass)
            for (int seg = 0; seg < rtSegments(next); ++seg)
                d.feed(rtGroup(1, 0, next, seg, true));
        QCOMPARE(d.radioText(), next);
    }

    // ------------------------------------------------------------ TEF6686 commands

    void tefBootLoadsPatch()
    {
        FakeBus bus;
        bus.answer(64, 128, { 0 });     // boot state
        bus.answer(64, 128, { 2 });     // active after the patch
        Tef6686::Config cfg;
        cfg.patch.assign(50, 0xAA);     // 3 blocks: 24 + 24 + 2
        cfg.lut.assign(10, 0xBB);
        cfg.sleepMs = [](int) {};
        Tef6686 tef(bus, cfg);
        std::string error;
        QVERIFY2(tef.start(error), error.c_str());

        const auto &w = bus.writes;
        QCOMPARE(w[0], bytes({ 0x1E, 0x5A, 0x01, 0x5A, 0x5A }));
        QCOMPARE(w[1], bytes({ 0x1C, 0x00, 0x00 }));
        QCOMPARE(w[2], bytes({ 0x1C, 0x00, 0x74 }));
        QCOMPARE(w[3].size(), size_t(25));
        QCOMPARE(w[3][0], uint8_t(0x1B));
        QCOMPARE(w[5].size(), size_t(3));            // last patch block: tag + 2 bytes
        QCOMPARE(w[6], bytes({ 0x1C, 0x00, 0x00 }));
        QCOMPARE(w[7], bytes({ 0x1C, 0x00, 0x75 }));
        QCOMPARE(w[8].size(), size_t(11));
        QCOMPARE(w[9], bytes({ 0x1C, 0x00, 0x00 }));
        QCOMPARE(w[10], bytes({ 0x14, 0x00, 0x01 }));
        // 12 MHz crystal = 0x00B71B00
        QCOMPARE(w[11], bytes({ 64, 4, 1, 0x00, 0xB7, 0x1B, 0x00, 0x00, 0x00 }));
        QCOMPARE(w[12], bytes({ 64, 5, 1, 0x00, 0x01 }));
        QCOMPARE(w[13], bytes({ 32, 81, 1, 0, 1, 0, 2, 0, 0 }));     // RDS on
    }

    void tefAlreadyRunningSkipsPatch()
    {
        FakeBus bus;
        bus.answer(64, 128, { 2 });
        Tef6686::Config cfg;
        cfg.sleepMs = [](int) {};
        Tef6686 tef(bus, cfg);
        std::string error;
        QVERIFY(tef.start(error));
        QCOMPARE(bus.writes[0][0], uint8_t(32));     // straight to the RDS setting
    }

    void tefErrors()
    {
        std::string error;
        FakeBus none;
        none.present = false;
        Tef6686::Config cfg;
        cfg.sleepMs = [](int) {};
        Tef6686 a(none, cfg);
        QVERIFY(!a.start(error));
        QVERIFY(error.find("no answer") != std::string::npos);

        FakeBus boot;
        boot.answer(64, 128, { 0 });
        Tef6686 b(boot, cfg);
        QVERIFY(!b.start(error));
        QVERIFY(error.find("patch") != std::string::npos);
        QVERIFY(boot.writes.empty());                // nothing written without the patch
    }

    void tefTuneQualityRds()
    {
        FakeBus bus;
        Tef6686::Config cfg;
        cfg.sleepMs = [](int) {};
        Tef6686 tef(bus, cfg);
        QVERIFY(tef.tune(9620));
        QCOMPARE(bus.writes.back(), bytes({ 32, 1, 1, 0, 1, 0x25, 0x94 }));
        QVERIFY(tef.setMute(true));
        QCOMPARE(bus.writes.back(), bytes({ 48, 11, 1, 0, 1 }));

        bus.answer(32, 128, { 40, 512, 80, 30, uint16_t(-25), 1500, 900 });
        bus.answer(32, 133, { 0x8000 });
        Quality q;
        QVERIFY(tef.quality(q));
        QVERIFY(q.valid);
        QCOMPARE(q.level, 512);
        QCOMPARE(q.usn, 80);
        QCOMPARE(q.offset, -25);
        QVERIFY(q.stereo);
        QVERIFY(Radio::isStation(q));

        bus.answer(32, 131, { 0x8000, 0x2205, 0x0548, 0xE0CD, 0x4E45, 0b0001110000000000 });
        RdsGroup g;
        QVERIFY(tef.readRds(g));
        QCOMPARE(g.block[0], uint16_t(0x2205));
        QCOMPARE(g.block[3], uint16_t(0x4E45));
        QCOMPARE(int(g.errors[0]), 0);
        QCOMPARE(int(g.errors[1]), 1);
        QCOMPARE(int(g.errors[2]), 3);
        QCOMPARE(int(g.errors[3]), 0);
        bus.answers[{ 32, 131 }] = { { 0x0000 } };
        QVERIFY(!tef.readRds(g));                    // nothing new
    }

    // ------------------------------------------------------------ Radio with the simulated tuner

    void scanSeekAndRds()
    {
        auto tuner = std::make_unique<MockTuner>();
        MockTuner *mock = tuner.get();
        Radio r(std::move(tuner), QStringLiteral("simulated"), QString(), { 5, 1 });
        QVERIFY(r.available());
        QVERIFY(r.scanning());                       // no station list yet: scans first
        QTRY_VERIFY_WITH_TIMEOUT(!r.seeking(), 10000);
        QCOMPARE(r.stations().size(), 9);
        QCOMPARE(r.freq(), 96.2);                    // back where it was
        // the scan read every station's name from RDS
        const QVariantMap first = r.stations().first().toMap();
        QCOMPARE(first.value(QStringLiteral("f")).toDouble(), 88.0);
        QCOMPARE(first.value(QStringLiteral("n")).toString(), QStringLiteral("CLASSIC"));
        QCOMPARE(r.stations().last().toMap().value(QStringLiteral("n")).toString(), QStringLiteral("DANCE"));

        QTRY_COMPARE_WITH_TIMEOUT(r.ps(), QStringLiteral("NEWS FM"), 3000);
        QTRY_COMPARE_WITH_TIMEOUT(r.radioText(), QStringLiteral("News every hour on the hour"), 5000);
        QCOMPARE(r.stationName(96.2), QStringLiteral("NEWS FM"));
        QTRY_VERIFY(r.bars() >= 4);

        QVERIFY(mock->muted);                        // not the selected source
        r.setAudioOn(true);
        QVERIFY(!mock->muted);

        r.seek(1);
        QVERIFY(mock->muted);                        // quiet while seeking
        QTRY_VERIFY(!r.seeking());
        QCOMPARE(r.freq(), 99.0);
        QVERIFY(!mock->muted);
        r.seek(-1);
        QTRY_VERIFY(!r.seeking());
        QCOMPARE(r.freq(), 96.2);

        r.tune(106.3);
        r.seek(1);                                   // wraps round the band
        QTRY_VERIFY(!r.seeking());
        QCOMPARE(r.freq(), 88.0);

        r.tune(150);                                 // out of the band: clamped
        QCOMPARE(r.freq(), 108.0);
    }

    void keepsFrequencyAndStations()
    {
        QTemporaryDir dir;
        const QString file = dir.filePath(QStringLiteral("radio.ini"));
        {
            Radio r(std::make_unique<MockTuner>(), QStringLiteral("simulated"), file, { 5, 1 });
            QTRY_VERIFY_WITH_TIMEOUT(!r.seeking(), 10000);
            r.tune(99.0);
            QTRY_COMPARE_WITH_TIMEOUT(r.ps(), QStringLiteral("POP"), 3000);
        }
        auto tuner = std::make_unique<MockTuner>();
        MockTuner *mock = tuner.get();
        Radio r(std::move(tuner), QStringLiteral("simulated"), file, { 5, 1 });
        QVERIFY(!r.scanning());                      // the list was kept: no new scan
        QCOMPARE(mock->tunes, 1);
        QCOMPARE(r.freq(), 99.0);
        QCOMPARE(r.stations().size(), 9);
        QCOMPARE(r.stationName(99.0), QStringLiteral("POP"));
    }

    void noTuner()
    {
        class Dead : public Tuner
        {
        public:
            bool start(std::string &e) override { e = "no answer from the tuner"; return false; }
            bool tune(int) override { return false; }
            bool quality(Quality &) override { return false; }
            bool readRds(RdsGroup &) override { return false; }
            bool setMute(bool) override { return false; }
        };
        Radio r(std::make_unique<Dead>(), QStringLiteral("tef6686"), QString(), {});
        QVERIFY(!r.available());
        QCOMPARE(r.status(), QStringLiteral("no answer from the tuner"));
        r.seek(1);
        QVERIFY(!r.seeking());
        QCOMPARE(r.bars(), 0);
    }
};

QTEST_GUILESS_MAIN(TestRadio)
#include "tst_radio.moc"
