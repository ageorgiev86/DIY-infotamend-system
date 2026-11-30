// RT3 keypad link protocol, shared by the microcontroller firmware and rt3ui.
// Header only, plain C++ without the standard library, so it builds with the
// Arduino / STM32duino toolchain and on the Raspberry Pi alike.
//
// UART 115200 8N1, 3.3 V levels. Every message is a frame:
//
//   0xA5 | type | length | payload (length bytes, max 8) | CRC-8
//
// CRC-8 (polynomial 0x07, initial 0x00) covers type, length and payload.
// A receiver that sees a bad CRC drops the frame and looks for the next 0xA5.
//
// Keypad -> Raspberry Pi
//   HELLO    0x01  [major, minor]            firmware start, and the answer to PING
//   KEY      0x02  [key code, 1 down / 0 up]
//   ENCODER  0x03  [encoder, steps (int8)]    detents since the last report, + = clockwise
// Raspberry Pi -> keypad
//   PING     0x81  []                         sent every 2 s; the keypad answers HELLO
#pragma once

#include <stdint.h>

namespace kp {

const uint8_t SYNC = 0xA5;
const uint8_t MAX_PAYLOAD = 8;
const uint8_t VERSION_MAJOR = 1;
const uint8_t VERSION_MINOR = 0;

enum Type : uint8_t {
    HELLO = 0x01,
    KEY = 0x02,
    ENCODER = 0x03,
    PING = 0x81,
};

enum Encoder : uint8_t {
    ENC_CENTER = 0,     // knob between the arrows: lists, map zoom
    ENC_VOLUME = 1,     // VOL knob
};

// Stable key codes. Never renumber: firmware and app may be updated separately.
enum Key : uint8_t {
    K_NONE = 0,
    K_UP = 1, K_DOWN = 2, K_LEFT = 3, K_RIGHT = 4,
    K_OK = 5,           // pressing the centre knob
    K_ESC = 6, K_C = 7, K_MENU = 8,
    K_NAV = 9, K_AUDIO = 10, K_TEL = 11, K_TRIP = 12, K_CLIM = 13, K_DARK = 14,
    K_BAND = 15, K_SOURCE = 16, K_EQ = 17, K_PREV = 18, K_NEXT = 19, K_LIST = 20, K_TA = 21,
    K_EJECT = 22, K_SOS = 23, K_GREEN = 24, K_RED = 25, K_MSGS = 26,
    K_0 = 30, K_1 = 31, K_2 = 32, K_3 = 33, K_4 = 34, K_5 = 35, K_6 = 36, K_7 = 37, K_8 = 38, K_9 = 39,
    K_STAR = 40, K_HASH = 41,
    K_VOLPRESS = 42,    // pressing the VOL knob
};

inline uint8_t crc8(const uint8_t *data, uint8_t len)
{
    uint8_t crc = 0;
    for (uint8_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (uint8_t b = 0; b < 8; ++b)
            crc = (crc & 0x80) ? uint8_t((crc << 1) ^ 0x07) : uint8_t(crc << 1);
    }
    return crc;
}

// Writes a frame into out (room for MAX_PAYLOAD + 4 bytes); returns its size.
inline uint8_t encode(uint8_t type, const uint8_t *payload, uint8_t len, uint8_t *out)
{
    if (len > MAX_PAYLOAD)
        len = MAX_PAYLOAD;
    out[0] = SYNC;
    out[1] = type;
    out[2] = len;
    for (uint8_t i = 0; i < len; ++i)
        out[3 + i] = payload[i];
    out[3 + len] = crc8(out + 1, uint8_t(len + 2));
    return uint8_t(len + 4);
}

// Byte-by-byte frame parser. feed() returns true when a valid frame is in
// type / length / payload.
struct Parser {
    uint8_t state = 0;
    uint8_t type = 0;
    uint8_t length = 0;
    uint8_t pos = 0;
    uint8_t payload[MAX_PAYLOAD] = {};
    uint8_t raw[MAX_PAYLOAD + 2] = {};   // type, length, payload for the CRC
    uint16_t errors = 0;                 // frames dropped for a bad CRC or length

    bool feed(uint8_t byte)
    {
        switch (state) {
        case 0:
            if (byte == SYNC)
                state = 1;
            return false;
        case 1:
            type = byte;
            raw[0] = byte;
            state = 2;
            return false;
        case 2:
            if (byte > MAX_PAYLOAD) {
                ++errors;
                state = byte == SYNC ? 1 : 0;
                return false;
            }
            length = byte;
            raw[1] = byte;
            pos = 0;
            state = length ? 3 : 4;
            return false;
        case 3:
            payload[pos] = byte;
            raw[2 + pos] = byte;
            if (++pos == length)
                state = 4;
            return false;
        default: {
            state = 0;
            if (crc8(raw, uint8_t(length + 2)) == byte)
                return true;
            ++errors;
            if (byte == SYNC)
                state = 1;
            return false;
        }
        }
    }
};

} // namespace kp
