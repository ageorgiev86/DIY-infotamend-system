// Runs the real AVR build of keypad.ino (an .elf from build_avr.sh) in the
// simavr simulator and checks what it sends on its UART: HELLO at power-up,
// HELLO again on a PING from the Pi, a matrix key press and release, and the
// centre knob turned one detent each way.
// Build: g++ test_avr.cpp -I.. -lsimavr -lelf
// Run:   ./a.out keypad.elf atmega32u4|atmega328p

#include "keypad_protocol.h"

extern "C" {
#include <simavr/avr_ioport.h>
#include <simavr/avr_uart.h>
#include <simavr/sim_avr.h>
#include <simavr/sim_elf.h>
}

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

static avr_t *avr;
static std::vector<uint8_t> uartOut;
static avr_irq_t *colIrq = nullptr;   // the column pin of the "pressed" key
static int pressedRow = -1;            // its row (index into the row pins), -1 = no key down

// Where the sketch's pins are on each chip (port letter, bit).
struct Pin { char port; int bit; };
struct Board {
    const char *mcu;
    uint32_t hz;
    char uart;
    Pin rows[6];
    Pin telColumn;           // KEYMAP row 1, column 1 = TEL
    Pin centerA, centerB;    // the knob between the arrows
};
static const Board boards[] = {
    // Pro Micro 3.3 V: D2 D3 D4 D5 D6 D7 = PD1 PD0 PD4 PC6 PD7 PE6, D9 = PB5, A0/A1 = PF7/PF6, Serial1
    { "atmega32u4", 8000000, '1', { { 'D', 1 }, { 'D', 0 }, { 'D', 4 }, { 'C', 6 }, { 'D', 7 }, { 'E', 6 } },
      { 'B', 5 }, { 'F', 7 }, { 'F', 6 } },
    // Uno: D2..D7 = PD2..PD7, D9 = PB1, A2/A3 = PC2/PC3, Serial
    { "atmega328p", 16000000, '0', { { 'D', 2 }, { 'D', 3 }, { 'D', 4 }, { 'D', 5 }, { 'D', 6 }, { 'D', 7 } },
      { 'B', 1 }, { 'C', 2 }, { 'C', 3 } },
};

static avr_irq_t *pinIrq(Pin p) { return avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ(p.port), p.bit); }

static void onUart(avr_irq_t *, uint32_t value, void *) { uartOut.push_back(uint8_t(value)); }

// The key connects its row and column: when the firmware drives the row low,
// the column reads low too.
static void onRow(avr_irq_t *irq, uint32_t value, void *param)
{
    const int row = int(reinterpret_cast<intptr_t>(param));
    if (row == pressedRow && colIrq)
        avr_raise_irq(colIrq, value ? 1 : 0);
    (void)irq;
}

static void runMs(int ms)
{
    const avr_cycle_count_t end = avr->cycle + avr_cycle_count_t(avr->frequency / 1000) * ms;
    while (avr->cycle < end) {
        const int state = avr_run(avr);
        if (state == cpu_Done || state == cpu_Crashed) {
            std::printf("FAIL: the firmware stopped (state %d)\n", state);
            std::exit(1);
        }
    }
}

static int failures = 0;
static void check(bool ok, const char *what)
{
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        ++failures;
}

// Decodes everything sent so far; returns the frames of one type.
static std::vector<std::vector<uint8_t>> frames(uint8_t type)
{
    kp::Parser parser;
    std::vector<std::vector<uint8_t>> out;
    for (uint8_t b : uartOut)
        if (parser.feed(b) && parser.type == type)
            out.emplace_back(parser.payload, parser.payload + parser.length);
    return out;
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        std::printf("usage: %s keypad.elf atmega32u4|atmega328p\n", argv[0]);
        return 2;
    }
    const Board *board = nullptr;
    for (const Board &b : boards)
        if (std::string(b.mcu) == argv[2])
            board = &b;
    if (!board) {
        std::printf("unknown MCU %s\n", argv[2]);
        return 2;
    }
    elf_firmware_t fw = {};
    if (elf_read_firmware(argv[1], &fw)) {
        std::printf("cannot read %s\n", argv[1]);
        return 2;
    }
    avr = avr_make_mcu_by_name(board->mcu);
    avr_init(avr);
    avr->frequency = board->hz;
    avr_load_firmware(avr, &fw);
    avr->log = 0;

    // the UART: collect what it sends, and do not echo it to stdout
    uint32_t flags = 0;
    avr_ioctl(avr, AVR_IOCTL_UART_GET_FLAGS(board->uart), &flags);
    flags &= ~AVR_UART_FLAG_STDIO;
    avr_ioctl(avr, AVR_IOCTL_UART_SET_FLAGS(board->uart), &flags);
    avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_UART_GETIRQ(board->uart), UART_IRQ_OUTPUT), onUart, nullptr);
    avr_irq_t *uartIn = avr_io_getirq(avr, AVR_IOCTL_UART_GETIRQ(board->uart), UART_IRQ_INPUT);

    for (int r = 0; r < 6; ++r)
        avr_irq_register_notify(pinIrq(board->rows[r]), onRow, reinterpret_cast<void *>(intptr_t(r)));
    avr_irq_t *encA = pinIrq(board->centerA);
    avr_irq_t *encB = pinIrq(board->centerB);
    avr_raise_irq(encA, 1);
    avr_raise_irq(encB, 1);

    // 1. power-up
    runMs(300);
    check(frames(kp::HELLO).size() == 1, "HELLO at power-up");
    if (!frames(kp::HELLO).empty())
        check(frames(kp::HELLO)[0].size() == 2 && frames(kp::HELLO)[0][0] == kp::VERSION_MAJOR, "with the version");

    // 2. PING from the Pi
    uint8_t ping[8];
    const uint8_t n = kp::encode(kp::PING, nullptr, 0, ping);
    for (uint8_t i = 0; i < n; ++i) {
        avr_raise_irq(uartIn, ping[i]);
        runMs(1);
    }
    runMs(50);
    check(frames(kp::HELLO).size() == 2, "HELLO again after PING");

    // 3. TEL: KEYMAP row 1, column 1 (rows D2.., columns D8..: D3 and D9)
    colIrq = pinIrq(board->telColumn);
    pressedRow = 1;
    runMs(80);
    pressedRow = -1;
    avr_raise_irq(colIrq, 1);
    runMs(80);
    const auto keys = frames(kp::KEY);
    check(keys.size() == 2, "a press and a release");
    if (keys.size() == 2) {
        check(keys[0][0] == kp::K_TEL && keys[0][1] == 1, "TEL down");
        check(keys[1][0] == kp::K_TEL && keys[1][1] == 0, "TEL up");
    }

    // 4. centre knob: one detent one way (A leads), then one the other way (B leads)
    const int cw[][2] = { { 0, 1 }, { 0, 0 }, { 1, 0 }, { 1, 1 } };
    for (const auto &s : cw) {
        avr_raise_irq(encA, s[0]);
        avr_raise_irq(encB, s[1]);
        runMs(3);
    }
    runMs(30);
    for (const auto &s : cw) {
        avr_raise_irq(encA, s[1]);
        avr_raise_irq(encB, s[0]);
        runMs(3);
    }
    runMs(30);
    const auto enc = frames(kp::ENCODER);
    int total = 0, positive = 0, negative = 0;
    for (const auto &e : enc) {
        if (e.size() == 2 && e[0] == kp::ENC_CENTER) {
            const int steps = int8_t(e[1]);
            total += steps;
            (steps > 0 ? positive : negative) += steps;
        }
    }
    check(positive == 1 && negative == -1 && total == 0, "knob: one detent each way");

    std::printf("%s: %s (%zu bytes sent by the firmware)\n", board->mcu, failures ? "FAILED" : "all ok", uartOut.size());
    return failures ? 1 : 0;
}
