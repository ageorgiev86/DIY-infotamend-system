#include "tef6686.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <thread>

#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace radio {

// ---------------------------------------------------------------- Linux I2C

LinuxI2c::LinuxI2c(const std::string &device, int address)
    : m_address(address)
{
    m_fd = ::open(device.c_str(), O_RDWR | O_CLOEXEC);
    if (m_fd < 0)
        m_error = device + ": " + std::strerror(errno);
}

LinuxI2c::~LinuxI2c()
{
    if (m_fd >= 0)
        ::close(m_fd);
}

bool LinuxI2c::transfer(const uint8_t *w, size_t wn, uint8_t *r, size_t rn)
{
    if (m_fd < 0)
        return false;
    i2c_msg msgs[2];
    int n = 0;
    if (wn) {
        msgs[n].addr = uint16_t(m_address);
        msgs[n].flags = 0;
        msgs[n].len = uint16_t(wn);
        msgs[n].buf = const_cast<uint8_t *>(w);
        ++n;
    }
    if (rn) {
        msgs[n].addr = uint16_t(m_address);
        msgs[n].flags = I2C_M_RD;
        msgs[n].len = uint16_t(rn);
        msgs[n].buf = r;
        ++n;
    }
    i2c_rdwr_ioctl_data data { msgs, uint32_t(n) };
    if (::ioctl(m_fd, I2C_RDWR, &data) < 0) {
        m_error = std::strerror(errno);
        return false;
    }
    return true;
}

// ---------------------------------------------------------------- TEF6686

Tef6686::Tef6686(I2cBus &bus, Config config)
    : m_bus(bus), m_config(std::move(config))
{
    if (!m_config.sleepMs)
        m_config.sleepMs = [](int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); };
}

bool Tef6686::raw(std::initializer_list<uint8_t> bytes)
{
    std::vector<uint8_t> b(bytes);
    return m_bus.transfer(b.data(), b.size(), nullptr, 0);
}

bool Tef6686::command(Module module, Command cmd, std::initializer_list<uint16_t> params)
{
    std::vector<uint8_t> b { module, cmd, 1 };
    for (uint16_t p : params) {
        b.push_back(uint8_t(p >> 8));
        b.push_back(uint8_t(p & 0xFF));
    }
    return m_bus.transfer(b.data(), b.size(), nullptr, 0);
}

bool Tef6686::get(Module module, Command cmd, uint16_t *out, size_t count)
{
    const uint8_t w[3] = { module, cmd, 1 };
    std::vector<uint8_t> r(count * 2);
    if (!m_bus.transfer(w, 3, r.data(), r.size()))
        return false;
    for (size_t i = 0; i < count; ++i)
        out[i] = uint16_t((r[i * 2] << 8) | r[i * 2 + 1]);
    return true;
}

int Tef6686::operationState()
{
    uint16_t state = 0;
    if (!get(APPL, APPL_Get_Operation_Status, &state, 1))
        return -1;
    return state;
}

// Patch and table go in blocks of at most 24 bytes, each prefixed with the tag 0x1B.
bool Tef6686::sendBlock(uint8_t tag, const std::vector<uint8_t> &data)
{
    constexpr size_t kChunk = 24;
    for (size_t pos = 0; pos < data.size(); pos += kChunk) {
        const size_t n = std::min(kChunk, data.size() - pos);
        std::vector<uint8_t> b { tag };
        b.insert(b.end(), data.begin() + long(pos), data.begin() + long(pos + n));
        if (!m_bus.transfer(b.data(), b.size(), nullptr, 0))
            return false;
    }
    return true;
}

// Boot-state loading sequence for the TEF668x firmware patch.
bool Tef6686::loadPatch(std::string &error)
{
    if (m_config.patch.empty() || m_config.lut.empty()) {
        error = "the tuner needs its firmware patch and table files (--radio-patch, --radio-lut)";
        return false;
    }
    const bool ok = raw({ 0x1E, 0x5A, 0x01, 0x5A, 0x5A })      // reset into patch mode
        && raw({ 0x1C, 0x00, 0x00 }) && raw({ 0x1C, 0x00, 0x74 })
        && sendBlock(0x1B, m_config.patch)
        && raw({ 0x1C, 0x00, 0x00 }) && raw({ 0x1C, 0x00, 0x75 })
        && sendBlock(0x1B, m_config.lut)
        && raw({ 0x1C, 0x00, 0x00 })
        && raw({ 0x14, 0x00, 0x01 });                            // start the firmware
    if (!ok)
        error = "writing the firmware patch failed";
    return ok;
}

bool Tef6686::start(std::string &error)
{
    int state = operationState();
    if (state < 0) {
        error = "no answer from the tuner on I2C address 0x64";
        return false;
    }
    if (state == 0) {                                  // boot state: patch needed
        if (!loadPatch(error))
            return false;
        m_config.sleepMs(50);
        const uint32_t hz = m_config.clockHz;
        if (!command(APPL, APPL_Set_ReferenceClock, { uint16_t(hz >> 16), uint16_t(hz & 0xFFFF), uint16_t(m_config.externalClock ? 1 : 0) })
            || !command(APPL, APPL_Activate, { 1 })) {
            error = "setting the clock failed";
            return false;
        }
        m_config.sleepMs(100);
        state = operationState();
        if (state < 2) {
            error = "the tuner did not start after the patch (state " + std::to_string(state) + "); check the patch files and the clock";
            return false;
        }
    }
    // RDS decoder on, restart by itself after losing sync; full volume, the DSP sets the level
    return command(FM, FM_Set_RDS, { 1, 2, 0 })
        && command(AUDIO, AUDIO_Set_Volume, { 0 })
        && setMute(false);
}

bool Tef6686::tune(int freq10k)
{
    return command(FM, FM_Tune_To, { 1, uint16_t(freq10k) });      // 1 = preset (normal) tuning
}

bool Tef6686::quality(Quality &q)
{
    uint16_t v[7];
    if (!get(FM, FM_Get_Quality_Status, v, 7))
        return false;
    // status: bits 9-0 time since tuning in ms; the values are settled after ~32 ms
    q.valid = (v[0] & 0x3FF) >= 32;
    q.level = int16_t(v[1]);
    q.usn = v[2];
    q.wam = v[3];
    q.offset = int16_t(v[4]);
    q.bandwidth = v[5];
    uint16_t signal = 0;
    if (get(FM, FM_Get_Signal_Status, &signal, 1))
        q.stereo = signal & 0x8000;
    return true;
}

bool Tef6686::readRds(RdsGroup &g)
{
    uint16_t v[6];
    if (!get(FM, FM_Get_RDS_Data, v, 6))
        return false;
    if (!(v[0] & 0x8000))           // no new group
        return false;
    for (int i = 0; i < 4; ++i) {
        g.block[i] = v[1 + i];
        g.errors[i] = uint8_t((v[5] >> (14 - 2 * i)) & 3);
    }
    return true;
}

bool Tef6686::setMute(bool on)
{
    return command(AUDIO, AUDIO_Set_Mute, { uint16_t(on ? 1 : 0) });
}

} // namespace radio
