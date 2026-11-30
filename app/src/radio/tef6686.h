#pragma once

#include "tuner.h"

#include <functional>
#include <string>
#include <vector>

// NXP TEF6686 (TEF668x) FM tuner over I2C.
//
// Commands are [module, command, index=1, 16-bit parameters big-endian...];
// a read writes the same three bytes and then reads 16-bit results.
// On power-up the chip is in its boot state and needs NXP's firmware patch and
// look-up table loaded before it works. They are not part of this project:
// the user supplies them as files (docs/radio.md).
namespace radio {

// One I2C transaction: write wn bytes, then (repeated start) read rn bytes.
class I2cBus
{
public:
    virtual ~I2cBus() = default;
    virtual bool transfer(const uint8_t *w, size_t wn, uint8_t *r, size_t rn) = 0;
};

// /dev/i2c-N on Linux.
class LinuxI2c : public I2cBus
{
public:
    LinuxI2c(const std::string &device, int address);
    ~LinuxI2c() override;
    bool isOpen() const { return m_fd >= 0; }
    const std::string &error() const { return m_error; }
    bool transfer(const uint8_t *w, size_t wn, uint8_t *r, size_t rn) override;

private:
    int m_fd = -1;
    int m_address;
    std::string m_error;
};

class Tef6686 : public Tuner
{
public:
    static constexpr int kAddress = 0x64;

    enum Module : uint8_t { FM = 32, AM = 33, AUDIO = 48, APPL = 64 };
    enum Command : uint8_t {
        FM_Tune_To = 1, FM_Set_RDS = 81,
        FM_Get_Quality_Status = 128, FM_Get_RDS_Status = 130, FM_Get_RDS_Data = 131, FM_Get_Signal_Status = 133,
        AUDIO_Set_Volume = 10, AUDIO_Set_Mute = 11,
        APPL_Set_OperationMode = 1, APPL_Set_ReferenceClock = 4, APPL_Activate = 5,
        APPL_Get_Operation_Status = 128, APPL_Get_Identification = 130
    };

    struct Config {
        std::vector<uint8_t> patch;     // firmware patch from NXP
        std::vector<uint8_t> lut;       // its look-up table
        uint32_t clockHz = 12000000;    // crystal on the module (often 12 MHz; check yours)
        bool externalClock = false;
        std::function<void(int)> sleepMs;   // waits; replaced in tests
    };

    Tef6686(I2cBus &bus, Config config);

    bool start(std::string &error) override;
    bool tune(int freq10k) override;
    bool quality(Quality &q) override;
    bool readRds(RdsGroup &g) override;
    bool setMute(bool on) override;

    bool command(Module module, Command cmd, std::initializer_list<uint16_t> params);
    bool get(Module module, Command cmd, uint16_t *out, size_t count);
    int operationState();       // 0 boot, 1 idle, 2+ active; -1 no answer

private:
    bool loadPatch(std::string &error);
    bool raw(std::initializer_list<uint8_t> bytes);
    bool sendBlock(uint8_t tag, const std::vector<uint8_t> &data);

    I2cBus &m_bus;
    Config m_config;
};

} // namespace radio
