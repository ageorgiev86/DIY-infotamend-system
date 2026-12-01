// Runs the real ATmega328P build of keypad.ino (an .elf from avr-gcc) in the
// simavr simulator and checks what it sends on its UART: HELLO at power-up,
// HELLO again on a PING from the Pi, a matrix key press and release, and the
// centre knob turned one detent each way.
// Build: g++ test_avr.cpp -I.. -lsimavr -lelf ; run: ./a.out keypad.elf

#include "keypad_protocol.h"

extern "C" {
#include <simavr/avr_ioport.h>
#include <simavr/avr_uart.h>
#include <simavr/sim_avr.h>
#include <simavr/sim_elf.h>
}

#include <cstdio>
#include <cstdlib>
#include <vector>

static avr_t *avr;
static std::vector<uint8_t> uartOut;
static avr_irq_t *colIrq = nullptr;   // the column pin of the "pressed" key
static int pressedRowPin = -1;         // PORTD pin of its row, -1 = no key down

static void onUart(avr_irq_t *, uint32_t value, void *) { uartOut.push_back(uint8_t(value)); }

// The key connects its row and column: when the firmware drives the row low,
// the column reads low too.
static void onRow(avr_irq_t *irq, uint32_t value, void *param)
{
    const int pin = int(reinterpret_cast<intptr_t>(param));
    if (pin == pressedRowPin && colIrq)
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
    if (argc < 2) {
        std::printf("usage: %s keypad.elf\n", argv[0]);
        return 2;
    }
    elf_firmware_t fw = {};
    if (elf_read_firmware(argv[1], &fw)) {
        std::printf("cannot read %s\n", argv[1]);
        return 2;
    }
    avr = avr_make_mcu_by_name("atmega328p");
    avr_init(avr);
    avr->frequency = 16000000;
    avr_load_firmware(avr, &fw);
    avr->log = 0;

    // the UART: collect what it sends, and do not echo it to stdout
    uint32_t flags = 0;
    avr_ioctl(avr, AVR_IOCTL_UART_GET_FLAGS('0'), &flags);
    flags &= ~AVR_UART_FLAG_STDIO;
    avr_ioctl(avr, AVR_IOCTL_UART_SET_FLAGS('0'), &flags);
    avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_UART_GETIRQ('0'), UART_IRQ_OUTPUT), onUart, nullptr);
    avr_irq_t *uartIn = avr_io_getirq(avr, AVR_IOCTL_UART_GETIRQ('0'), UART_IRQ_INPUT);

    // rows D2..D7 = PORTD 2..7
    for (int pin = 2; pin <= 7; ++pin)
        avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('D'), pin), onRow,
                                reinterpret_cast<void *>(intptr_t(pin)));
    // centre knob A2/A3 = PORTC 2/3
    avr_irq_t *encA = avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('C'), 2);
    avr_irq_t *encB = avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('C'), 3);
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

    // 3. TEL: KEYMAP row 1, column 1 -> row pin D3, column pin D9 (PORTB 1)
    colIrq = avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('B'), 1);
    pressedRowPin = 3;
    runMs(80);
    pressedRowPin = -1;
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

    std::printf("%s (%zu bytes sent by the firmware)\n", failures ? "FAILED" : "all ok", uartOut.size());
    return failures ? 1 : 0;
}
