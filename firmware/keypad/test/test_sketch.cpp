// Runs the whole keypad.ino on a PC against a simulated board: a pressed
// button in the matrix and a turned encoder must come out of the UART as
// the right frames.
#include <cstdint>
#include <cstdio>
#include <map>
#include <vector>

// ---------------------------------------------------------------- Arduino stand-in
enum { LOW = 0, HIGH = 1, INPUT = 0, OUTPUT = 1, INPUT_PULLUP = 2 };
enum : uint8_t {
    PA0 = 1, PA1, PA2, PA3, PA8, PA9, PA10,
    PB0, PB1, PB3, PB4, PB5, PB6, PB7, PB8, PB9, PB10, PB12, PB13, PB14, PB15,
};

static unsigned long simMillis = 0;
static std::map<uint8_t, int> outputLevel;       // what the sketch drives
static std::map<uint8_t, int> inputLevel;        // encoder pins set by the test
static std::pair<uint8_t, uint8_t> pressed{ 0, 0 }; // (row pin, column pin) of the held button

void pinMode(uint8_t, int) {}
void digitalWrite(uint8_t pin, int level) { outputLevel[pin] = level; }
int digitalRead(uint8_t pin)
{
    // a held button connects its column to its row: the column reads LOW while that row is driven LOW
    if (pressed.second == pin && outputLevel[pressed.first] == LOW)
        return LOW;
    auto it = inputLevel.find(pin);
    return it == inputLevel.end() ? HIGH : it->second;   // pull-ups
}
void delayMicroseconds(unsigned) {}
unsigned long millis() { return simMillis; }

struct FakeSerial {
    std::vector<uint8_t> out;
    std::vector<uint8_t> in;
    void begin(unsigned long) {}
    size_t write(const uint8_t *data, size_t n) { out.insert(out.end(), data, data + n); return n; }
    int available() { return int(in.size()); }
    int read() { const int b = in.front(); in.erase(in.begin()); return b; }
} Serial1;

// ---------------------------------------------------------------- the sketch itself
#include "../keypad.ino"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static void run(int ms)
{
    for (int i = 0; i < ms; ++i) {
        ++simMillis;
        loop();
        loop();
    }
}

static std::vector<std::vector<uint8_t>> frames()
{
    kp::Parser p;
    std::vector<std::vector<uint8_t>> out;
    for (uint8_t b : Serial1.out) {
        if (p.feed(b)) {
            std::vector<uint8_t> f{ p.type };
            f.insert(f.end(), p.payload, p.payload + p.length);
            out.push_back(f);
        }
    }
    Serial1.out.clear();
    return out;
}

int main()
{
    // the matrix and knobs must keep off the UART to the Pi (PA9/PA10) and the debug pins (PB3/PB4)
    for (uint8_t p : ROW_PINS) CHECK(p != PA9 && p != PA10 && p != PB3 && p != PB4);
    for (uint8_t p : COL_PINS) CHECK(p != PA9 && p != PA10 && p != PB3 && p != PB4);
    for (const auto &e : ENC_PINS) for (uint8_t p : e) CHECK(p != PA9 && p != PA10 && p != PB3 && p != PB4);

    inputLevel[PA0] = inputLevel[PA1] = inputLevel[PA2] = inputLevel[PA3] = HIGH;
    setup();
    auto f = frames();
    CHECK(f.size() == 1 && f[0] == (std::vector<uint8_t>{ kp::HELLO, kp::VERSION_MAJOR, kp::VERSION_MINOR }));

    // MENU is row 2 (PB14), column 1 (PB7) in the example KEYMAP
    pressed = { PB14, PB7 };
    run(20);
    pressed = { 0, 0 };
    run(20);
    f = frames();
    CHECK(f.size() == 2);
    CHECK(f.size() == 2 && f[0] == (std::vector<uint8_t>{ kp::KEY, kp::K_MENU, 1 }));
    CHECK(f.size() == 2 && f[1] == (std::vector<uint8_t>{ kp::KEY, kp::K_MENU, 0 }));

    // a 2 ms tap is contact noise, not a press
    pressed = { PB14, PB7 };
    run(2);
    pressed = { 0, 0 };
    run(20);
    CHECK(frames().empty());

    // VOL knob two detents one way: 11 01 00 10 11, twice
    const int seq[] = { 1, 0, 2, 3 };
    for (int d = 0; d < 2; ++d) {
        for (int s : seq) {
            inputLevel[PA2] = (s & 2) ? HIGH : LOW;
            inputLevel[PA3] = (s & 1) ? HIGH : LOW;
            run(1);
        }
    }
    run(10);
    f = frames();
    int steps = 0;
    for (auto &fr : f)
        if (fr[0] == kp::ENCODER && fr[1] == kp::ENC_VOLUME)
            steps += int8_t(fr[2]);
    CHECK(steps == 2 || steps == -2);

    // PING is answered with HELLO
    uint8_t ping[4];
    const uint8_t n = kp::encode(kp::PING, nullptr, 0, ping);
    Serial1.in.assign(ping, ping + n);
    run(1);
    f = frames();
    CHECK(f.size() == 1 && f[0][0] == kp::HELLO);

    if (failures == 0)
        std::printf("keypad sketch simulation passed\n");
    return failures == 0 ? 0 : 1;
}
