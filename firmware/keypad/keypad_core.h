// Hardware-independent parts of the keypad firmware, so they can be tested on
// a PC: key debouncing and decoding of the two rotary encoders.
#pragma once

#include <stdint.h>

namespace kp {

// Debounce by counting: a key changes state only after it read the same
// value `samples` scans in a row (with a 1 ms scan: 5 ms).
template<int Keys>
struct Debouncer {
    uint8_t count[Keys] = {};
    bool stable[Keys] = {};
    uint8_t samples = 5;

    // Returns true when key i changed its stable state; the new state is stable[i].
    bool update(int i, bool raw)
    {
        if (raw == stable[i]) {
            count[i] = 0;
            return false;
        }
        if (++count[i] < samples)
            return false;
        count[i] = 0;
        stable[i] = raw;
        return true;
    }
};

// Quadrature decoder for detented encoders (EC11 and the like): four valid
// transitions make one detent. Invalid jumps from contact bounce are ignored.
struct Quadrature {
    uint8_t last = 0;      // previous A/B state, bits: A << 1 | B
    int8_t sub = 0;        // transitions since the last detent
    uint8_t stepsPerDetent = 4;

    // Call with the current A and B levels; returns -1, 0 or +1 detents.
    int8_t update(bool a, bool b)
    {
        static const int8_t table[16] = {
            0, -1, 1, 0,
            1, 0, 0, -1,
            -1, 0, 0, 1,
            0, 1, -1, 0,
        };
        const uint8_t now = uint8_t((a ? 2 : 0) | (b ? 1 : 0));
        sub = int8_t(sub + table[(last << 2) | now]);
        last = now;
        if (sub >= int8_t(stepsPerDetent)) {
            sub = 0;
            return 1;
        }
        if (sub <= -int8_t(stepsPerDetent)) {
            sub = 0;
            return -1;
        }
        return 0;
    }
};

} // namespace kp
