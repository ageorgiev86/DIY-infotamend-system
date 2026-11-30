#pragma once

#include "rds.h"
#include "tuner.h"

#include <string>
#include <vector>

// Simulated FM band for testing without the tuner module: a few stations with
// signal levels and RDS (name and text), noise everywhere else.
namespace radio {

class MockTuner : public Tuner
{
public:
    struct Station {
        int freq10k;
        int levelDb;
        uint16_t pi;
        std::string ps;
        std::string rt;
    };

    MockTuner()
        // example stations (names are placeholders, not real broadcasters)
        : stations({ { 8800, 48, 0x2201, "CLASSIC", "Classic music all day" },
                     { 8950, 35, 0x2202, "JAZZ", "Jazz until midnight" },
                     { 9140, 52, 0x2203, "CITY", "City news and traffic" },
                     { 9490, 44, 0x2204, "ROCK", "Rock without breaks" },
                     { 9620, 58, 0x2205, "NEWS FM", "News every hour on the hour" },
                     { 9900, 40, 0x2206, "POP", "Top 40 hits" },
                     { 10160, 33, 0x2207, "RETRO", "Hits from the 80s and 90s" },
                     { 10380, 46, 0x2208, "TALK", "Talk show: drivers ask" },
                     { 10630, 38, 0x2209, "DANCE", "Dance mix" } })
    {
    }

    std::vector<Station> stations;
    int tunes = 0;          // how many times tune() was called
    bool muted = true;

    bool start(std::string &) override { return true; }

    bool tune(int freq10k) override
    {
        m_freq = freq10k;
        m_groupIndex = 0;
        ++tunes;
        return true;
    }

    bool quality(Quality &q) override
    {
        q = Quality();
        q.valid = true;
        const Station *s = find(m_freq);
        const Station *near = find(m_freq - kFmStep) ? find(m_freq - kFmStep) : find(m_freq + kFmStep);
        if (s) {
            q.level = s->levelDb * 10;
            q.usn = 60;
            q.wam = 40;
            q.offset = 4;
            q.stereo = s->levelDb >= 35;
        } else if (near) {          // next to a strong station: some level, but noisy
            q.level = (near->levelDb - 18) * 10;
            q.usn = 320;
            q.wam = 280;
            q.offset = 900;
        } else {
            q.level = 60;
            q.usn = 450;
            q.wam = 300;
        }
        return true;
    }

    bool readRds(RdsGroup &g) override
    {
        const Station *s = find(m_freq);
        if (!s)
            return false;
        // the station repeats: name (4 groups), then a part of the text
        const int rtSegs = rtSegments(s->rt);
        const int cycle = 4 + rtSegs;
        const int i = m_groupIndex++ % cycle;
        g = i < 4 ? psGroup(s->pi, 10, s->ps, i) : rtGroup(s->pi, 10, s->rt, i - 4, false);
        return true;
    }

    bool setMute(bool on) override
    {
        muted = on;
        return true;
    }

private:
    const Station *find(int f) const
    {
        for (const Station &s : stations)
            if (s.freq10k == f)
                return &s;
        return nullptr;
    }

    int m_freq = 0;
    int m_groupIndex = 0;
};

} // namespace radio
