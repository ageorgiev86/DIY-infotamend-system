// RT3 keypad firmware: reads the buttons and the two rotary encoders of the
// RT3 front panel and sends them to the Raspberry Pi over UART.
//
// Board: an ATmega32U4 at 3.3 V / 8 MHz (e.g. Pro Micro 3.3 V) - the chosen
// one, wired straight to the Pi - or an ATmega328P at 5 V (Uno bootloader; its
// TX needs a divider to the Pi: TX -- 10 kOhm -- Pi RX -- 20 kOhm -- GND), or an
// STM32 "Black Pill". The wiring below is picked by the board compiled for.
//
// Only the WIRING section below depends on the front panel; fill it in once
// the panel's board is traced. Everything else is generic.
//
// Protocol: see keypad_protocol.h and docs/keypad-protocol.md.

#include "keypad_core.h"
#include "keypad_protocol.h"

// ============================================================ WIRING
// Example values. Change them to the real panel.
// Buttons in a matrix, the two knobs on pins of their own.

// UART to the Raspberry Pi (Pi GPIO 15 RXD <- TX here, Pi GPIO 14 TXD -> RX here).
// 38400 baud: exact enough on every chip here, also an ATmega at 8 MHz.
const unsigned long PI_BAUD = 38400;

// Button matrix: rows are driven low one by one, columns read with pull-ups.
// A button between row r and column c is KEYMAP[r][c]; kp::K_NONE = no button.
// 6 x 7 = 42 places for the 39 buttons of the RT3 panel.
#if defined(__AVR_ATmega32U4__)
// ATmega32U4 at 3.3 V / 8 MHz, e.g. a Pro Micro 3.3 V (Leonardo numbering).
// UART on D0/D1 (Serial1), straight to the Pi: both are 3.3 V. 17 pins are
// used. On a Pro Micro D17 (PB0) is not on the header, only on the RX LED:
// solder a wire there (LED removed); on a bare chip it is an ordinary pin.
#define PI_SERIAL Serial1
const uint8_t ROW_PINS[] = { 2, 3, 4, 5, 6, 7 };
const uint8_t COL_PINS[] = { 8, 9, 10, 14, 15, 16, 17 };
const uint8_t ENC_PINS[2][2] = {
    { A0, A1 },      // kp::ENC_CENTER: knob between the arrows
    { A2, A3 },      // kp::ENC_VOLUME: VOL knob
};
#elif defined(__AVR_ATmega328P__)
// ATmega328P at 5 V / 16 MHz (Arduino Uno numbering), UART on D0/D1; its TX
// needs a divider to the Pi (5 V -> 3.3 V). A1 stays free.
#define PI_SERIAL Serial
const uint8_t ROW_PINS[] = { 2, 3, 4, 5, 6, 7 };
const uint8_t COL_PINS[] = { 8, 9, 10, 11, 12, 13, A0 };
const uint8_t ENC_PINS[2][2] = {
    { A2, A3 },
    { A4, A5 },
};
#else
// STM32 at 3.3 V: Blue Pill (STM32F103C8) or Black Pill (STM32F401/F411).
// Serial1 = USART1 on PA9 (TX) / PA10 (RX), straight to the Pi. Left alone:
// PA11/PA12 (USB), PA13/PA14 (SWD programming), PA15/PB3/PB4 (JTAG at reset),
// PB2 (BOOT1), PC13 (LED), PC14/PC15 (32 kHz crystal); PB11 is missing on
// the Black Pill. Spare: PA4..PA7.
#define PI_SERIAL Serial1
const uint8_t ROW_PINS[] = { PB12, PB13, PB14, PB15, PA8, PB5 };
const uint8_t COL_PINS[] = { PB6, PB7, PB8, PB9, PB10, PB1, PB0 };
const uint8_t ENC_PINS[2][2] = {
    { PA0, PA1 },
    { PA2, PA3 },
};
#endif
// If a knob turns the wrong way, swap its A and B.
const uint8_t ROWS = sizeof(ROW_PINS);
const uint8_t COLS = sizeof(COL_PINS);

const uint8_t KEYMAP[ROWS][COLS] = {
    { kp::K_SOURCE, kp::K_EQ,    kp::K_PREV,  kp::K_LIST,  kp::K_NEXT,  kp::K_BAND,     kp::K_TA },
    { kp::K_AUDIO,  kp::K_TEL,   kp::K_TRIP,  kp::K_NAV,   kp::K_CLIM,  kp::K_DARK,     kp::K_EJECT },
    { kp::K_ESC,    kp::K_MENU,  kp::K_C,     kp::K_GREEN, kp::K_MSGS,  kp::K_RED,      kp::K_SOS },
    { kp::K_UP,     kp::K_DOWN,  kp::K_LEFT,  kp::K_RIGHT, kp::K_OK,    kp::K_VOLPRESS, kp::K_NONE },
    { kp::K_1,      kp::K_2,     kp::K_3,     kp::K_4,     kp::K_5,     kp::K_6,        kp::K_NONE },
    { kp::K_7,      kp::K_8,     kp::K_9,     kp::K_STAR,  kp::K_0,     kp::K_HASH,     kp::K_NONE },
};
// ============================================================ end of WIRING

kp::Debouncer<ROWS * COLS> debouncer;
kp::Quadrature encoders[2];
int8_t pendingSteps[2] = { 0, 0 };
kp::Parser parser;
unsigned long lastScan = 0;
unsigned long lastEncoderReport = 0;

void sendFrame(uint8_t type, const uint8_t *payload, uint8_t len)
{
    uint8_t frame[kp::MAX_PAYLOAD + 4];
    const uint8_t size = kp::encode(type, payload, len, frame);
    PI_SERIAL.write(frame, size);
}

void sendHello()
{
    const uint8_t version[2] = { kp::VERSION_MAJOR, kp::VERSION_MINOR };
    sendFrame(kp::HELLO, version, 2);
}

void scanMatrix()
{
    for (uint8_t r = 0; r < ROWS; ++r) {
        digitalWrite(ROW_PINS[r], LOW);
        delayMicroseconds(10);                        // let the line settle
        for (uint8_t c = 0; c < COLS; ++c) {
            const int index = r * COLS + c;
            const bool down = digitalRead(COL_PINS[c]) == LOW;
            if (debouncer.update(index, down) && KEYMAP[r][c] != kp::K_NONE) {
                const uint8_t payload[2] = { KEYMAP[r][c], uint8_t(down ? 1 : 0) };
                sendFrame(kp::KEY, payload, 2);
            }
        }
        digitalWrite(ROW_PINS[r], HIGH);
    }
}

void readEncoders()
{
    for (uint8_t e = 0; e < 2; ++e) {
        const int8_t step = encoders[e].update(digitalRead(ENC_PINS[e][0]) == HIGH,
                                               digitalRead(ENC_PINS[e][1]) == HIGH);
        if (step != 0 && pendingSteps[e] > -100 && pendingSteps[e] < 100)
            pendingSteps[e] += step;
    }
}

void reportEncoders()
{
    for (uint8_t e = 0; e < 2; ++e) {
        if (pendingSteps[e] == 0)
            continue;
        const uint8_t payload[2] = { e, uint8_t(pendingSteps[e]) };
        sendFrame(kp::ENCODER, payload, 2);
        pendingSteps[e] = 0;
    }
}

void setup()
{
    for (uint8_t r = 0; r < ROWS; ++r) {
        pinMode(ROW_PINS[r], OUTPUT);
        digitalWrite(ROW_PINS[r], HIGH);
    }
    for (uint8_t c = 0; c < COLS; ++c)
        pinMode(COL_PINS[c], INPUT_PULLUP);
    for (uint8_t e = 0; e < 2; ++e) {
        pinMode(ENC_PINS[e][0], INPUT_PULLUP);
        pinMode(ENC_PINS[e][1], INPUT_PULLUP);
        encoders[e].last = uint8_t((digitalRead(ENC_PINS[e][0]) == HIGH ? 2 : 0) | (digitalRead(ENC_PINS[e][1]) == HIGH ? 1 : 0));
    }
    PI_SERIAL.begin(PI_BAUD);
    sendHello();
}

void loop()
{
    // Encoders are read as often as possible so no step is missed.
    readEncoders();

    const unsigned long now = millis();
    if (now - lastScan >= 1) {                       // matrix every 1 ms -> 5 ms debounce
        lastScan = now;
        scanMatrix();
    }
    if (now - lastEncoderReport >= 5) {              // turns sent at most every 5 ms
        lastEncoderReport = now;
        reportEncoders();
    }

    while (PI_SERIAL.available() > 0) {
        if (parser.feed(uint8_t(PI_SERIAL.read())) && parser.type == kp::PING)
            sendHello();
    }
}
