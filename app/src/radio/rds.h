#pragma once

#include "tuner.h"

#include <algorithm>
#include <string>

// RDS decoder for what the screen shows: station name (PS, groups 0A/0B),
// radio text (RT, groups 2A/2B), programme type and traffic flags.
// A PS or RT character is accepted only after it arrives twice the same, so a
// single bad block does not reach the screen.
namespace radio {

class RdsDecoder
{
public:
    uint16_t pi = 0;
    int pty = -1;
    bool tp = false;
    bool ta = false;

    void reset() { *this = RdsDecoder(); }

    const std::string &ps() const { return m_ps; }
    const std::string &radioText() const { return m_rt; }

    // Returns true when the PS or the radio text changed.
    bool feed(const RdsGroup &g)
    {
        if (g.errors[1] > 1)                       // block B tells what the group is
            return false;
        const uint16_t b = g.block[1];
        const int type = b >> 12;
        const bool versionB = (b >> 11) & 1;
        if (g.errors[0] <= 1)
            pi = g.block[0];
        pty = (b >> 5) & 0x1F;
        tp = (b >> 10) & 1;

        if (type == 0) {
            ta = (b >> 4) & 1;
            if (g.errors[3] > 1)
                return false;
            const int seg = b & 3;
            return putPs(seg * 2, char(g.block[3] >> 8)) | putPs(seg * 2 + 1, char(g.block[3] & 0xFF));
        }
        if (type == 2) {
            const bool ab = (b >> 4) & 1;
            if (m_rtStarted && ab != m_rtAb)        // the station started a new text
                clearRt();
            m_rtAb = ab;
            m_rtStarted = true;
            const int seg = b & 0xF;
            bool changed = false;
            if (!versionB) {
                if (g.errors[2] <= 1) {
                    changed |= putRt(seg * 4, char(g.block[2] >> 8));
                    changed |= putRt(seg * 4 + 1, char(g.block[2] & 0xFF));
                }
                if (g.errors[3] <= 1) {
                    changed |= putRt(seg * 4 + 2, char(g.block[3] >> 8));
                    changed |= putRt(seg * 4 + 3, char(g.block[3] & 0xFF));
                }
            } else if (g.errors[3] <= 1) {
                changed |= putRt(seg * 2, char(g.block[3] >> 8));
                changed |= putRt(seg * 2 + 1, char(g.block[3] & 0xFF));
            }
            return changed;
        }
        return false;
    }

private:
    static char clean(char c) { return (c >= 0x20 && c < 0x7F) ? c : ' '; }

    bool putPs(int pos, char c)
    {
        c = clean(c);
        if (m_psCand[pos] == c && m_psConf[pos] < 2)
            ++m_psConf[pos];
        else if (m_psCand[pos] != c) {
            m_psCand[pos] = c;
            m_psConf[pos] = 1;
        }
        for (int i = 0; i < 8; ++i)
            if (m_psConf[i] < 2)
                return false;
        std::string ps(m_psCand, 8);
        while (!ps.empty() && ps.back() == ' ')
            ps.pop_back();
        while (!ps.empty() && ps.front() == ' ')
            ps.erase(ps.begin());
        if (ps == m_ps)
            return false;
        m_ps = ps;
        return true;
    }

    void clearRt()
    {
        for (int i = 0; i < 64; ++i) {
            m_rtCand[i] = 0;
            m_rtConf[i] = 0;
        }
    }

    bool putRt(int pos, char raw)
    {
        const char c = raw == 0x0D ? '\r' : clean(raw);
        if (m_rtCand[pos] == c && m_rtConf[pos] < 2)
            ++m_rtConf[pos];
        else if (m_rtCand[pos] != c) {
            m_rtCand[pos] = c;
            m_rtConf[pos] = 1;
        }
        // complete when every character up to the end mark (or 64) is confirmed
        std::string rt;
        for (int i = 0; i < 64; ++i) {
            if (m_rtConf[i] < 2)
                return false;
            if (m_rtCand[i] == '\r')
                break;
            rt += m_rtCand[i];
        }
        while (!rt.empty() && rt.back() == ' ')
            rt.pop_back();
        if (rt == m_rt)
            return false;
        m_rt = rt;
        return true;
    }

    char m_psCand[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    int m_psConf[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    char m_rtCand[64] = {};
    int m_rtConf[64] = {};
    bool m_rtAb = false;
    bool m_rtStarted = false;
    std::string m_ps;
    std::string m_rt;
};

// Builds groups as a station sends them: for the simulated tuner and the tests.
inline RdsGroup psGroup(uint16_t pi, int pty, const std::string &ps, int seg)
{
    std::string s = ps;
    s.resize(8, ' ');
    RdsGroup g;
    g.block[0] = pi;
    g.block[1] = uint16_t((0 << 12) | (1 << 10) | (pty << 5) | (seg & 3));
    g.block[2] = 0xE0CD;    // no alternative frequencies
    g.block[3] = uint16_t((uint8_t(s[seg * 2]) << 8) | uint8_t(s[seg * 2 + 1]));
    return g;
}

inline RdsGroup rtGroup(uint16_t pi, int pty, const std::string &text, int seg, bool ab)
{
    std::string s = text;
    if (s.size() < 64)
        s += '\r';
    s.resize(((s.size() + 3) / 4) * 4, ' ');
    RdsGroup g;
    g.block[0] = pi;
    g.block[1] = uint16_t((2 << 12) | (1 << 10) | (pty << 5) | (ab ? 0x10 : 0) | (seg & 0xF));
    g.block[2] = uint16_t((uint8_t(s[seg * 4]) << 8) | uint8_t(s[seg * 4 + 1]));
    g.block[3] = uint16_t((uint8_t(s[seg * 4 + 2]) << 8) | uint8_t(s[seg * 4 + 3]));
    return g;
}

inline int rtSegments(const std::string &text) { return int((std::min<size_t>(text.size() + 1, 64) + 3) / 4); }

} // namespace radio
