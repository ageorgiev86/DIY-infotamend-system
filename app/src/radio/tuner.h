#pragma once

#include <cstdint>
#include <string>

// What the radio logic needs from an FM tuner chip. The TEF6686 driver and the
// simulated tuner implement it. Frequencies are in 10 kHz steps (96.2 MHz = 9620).
namespace radio {

struct Quality {
    bool valid = false;     // measured long enough after tuning
    int level = 0;          // 0.1 dBuV
    int usn = 0;            // ultrasonic noise, 0.1 %
    int wam = 0;            // multipath, 0.1 %
    int offset = 0;         // frequency offset, 0.1 kHz (signed)
    int bandwidth = 0;      // 0.1 kHz
    bool stereo = false;
};

// One RDS group: blocks A-D and the decoder's error level per block
// (0 none, 1 small corrected, 2 large corrected, 3 uncorrectable).
struct RdsGroup {
    uint16_t block[4] = { 0, 0, 0, 0 };
    uint8_t errors[4] = { 0, 0, 0, 0 };
};

class Tuner
{
public:
    virtual ~Tuner() = default;
    virtual bool start(std::string &error) = 0;     // boot the chip, ready to tune
    virtual bool tune(int freq10k) = 0;
    virtual bool quality(Quality &q) = 0;
    virtual bool readRds(RdsGroup &g) = 0;           // true when a new group was read
    virtual bool setMute(bool on) = 0;
};

constexpr int kFmMin = 8750;
constexpr int kFmMax = 10800;
constexpr int kFmStep = 10;     // 100 kHz

} // namespace radio
