// Host tests for the keypad firmware core and protocol (no hardware needed).
#include "keypad_core.h"
#include "keypad_protocol.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static std::vector<std::vector<uint8_t>> parseAll(const std::vector<uint8_t> &bytes, kp::Parser &p)
{
    std::vector<std::vector<uint8_t>> frames;
    for (uint8_t b : bytes) {
        if (p.feed(b)) {
            std::vector<uint8_t> f{ p.type };
            f.insert(f.end(), p.payload, p.payload + p.length);
            frames.push_back(f);
        }
    }
    return frames;
}

static void testCrc()
{
    // CRC-8/SMBUS (poly 0x07, init 0) check value for "123456789" is 0xF4
    const uint8_t text[] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
    CHECK(kp::crc8(text, 9) == 0xF4);
}

static void testRoundTrip()
{
    uint8_t frame[12];
    const uint8_t payload[2] = { kp::K_OK, 1 };
    const uint8_t n = kp::encode(kp::KEY, payload, 2, frame);
    CHECK(n == 6);
    CHECK(frame[0] == kp::SYNC && frame[1] == kp::KEY && frame[2] == 2);

    kp::Parser p;
    auto frames = parseAll(std::vector<uint8_t>(frame, frame + n), p);
    CHECK(frames.size() == 1);
    CHECK(frames[0] == (std::vector<uint8_t>{ kp::KEY, kp::K_OK, 1 }));

    // empty payload (PING)
    const uint8_t m = kp::encode(kp::PING, nullptr, 0, frame);
    CHECK(m == 4);
    frames = parseAll(std::vector<uint8_t>(frame, frame + m), p);
    CHECK(frames.size() == 1 && frames[0][0] == kp::PING);
}

static void testResync()
{
    uint8_t a[12], b[12];
    const uint8_t k1[2] = { kp::K_MENU, 1 };
    const uint8_t k2[2] = { kp::K_MENU, 0 };
    const uint8_t na = kp::encode(kp::KEY, k1, 2, a);
    const uint8_t nb = kp::encode(kp::KEY, k2, 2, b);

    std::vector<uint8_t> stream = { 0x00, 0x13, 0xA5, 0x02 };      // garbage and a cut-off frame
    std::vector<uint8_t> broken(a, a + na);
    broken[3] ^= 0xFF;                                               // corrupted payload -> bad CRC
    stream.insert(stream.end(), broken.begin(), broken.end());
    stream.insert(stream.end(), b, b + nb);                          // a good frame after all that

    kp::Parser p;
    auto frames = parseAll(stream, p);
    CHECK(frames.size() == 1);
    CHECK(!frames.empty() && frames.back() == (std::vector<uint8_t>{ kp::KEY, kp::K_MENU, 0 }));
    CHECK(p.errors >= 1);
}

static void testDebounce()
{
    kp::Debouncer<2> d;
    // bouncing contact: no change until 5 equal reads in a row
    const bool bounce[] = { true, false, true, true, false, true };
    for (bool raw : bounce)
        CHECK(!d.update(0, raw));
    bool changed = false;
    for (int i = 0; i < 5; ++i)
        changed = d.update(0, true) || changed;
    CHECK(changed && d.stable[0]);
    CHECK(!d.stable[1]);                       // other key untouched
}

static int turn(kp::Quadrature &q, const std::vector<int> &states)
{
    int total = 0;
    for (int s : states)
        total += q.update(s & 2, s & 1);
    return total;
}

static void testQuadrature()
{
    kp::Quadrature q;
    q.last = 0;
    // one detent each way: 00 10 11 01 00 is +1, 00 01 11 10 00 is -1
    CHECK(turn(q, { 2, 3, 1, 0 }) == 1);
    CHECK(turn(q, { 1, 3, 2, 0 }) == -1);
    // three detents clockwise
    CHECK(turn(q, { 2, 3, 1, 0, 2, 3, 1, 0, 2, 3, 1, 0 }) == 3);
    // contact bounce back and forth around one position gives nothing
    CHECK(turn(q, { 2, 0, 2, 0, 2, 0 }) == 0);
    // a half turn and back gives nothing
    CHECK(turn(q, { 2, 3, 2, 0 }) == 0);
}

int main()
{
    testCrc();
    testRoundTrip();
    testResync();
    testDebounce();
    testQuadrature();
    if (failures == 0)
        std::printf("keypad tests passed\n");
    return failures == 0 ? 0 : 1;
}
