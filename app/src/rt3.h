#pragma once

#include <QObject>

// Every input the RT3 front panel can produce. The two rotary encoders give
// RotL/RotR (centre knob) and VolUp/VolDown (VOL knob); pressing them gives
// Ok and VolPress. The same values come from the PC keyboard today and from
// the keypad microcontroller later, so the UI never needs to know the source.
// Registered for QML in main() as the uncreatable type Rt3 (Rt3.Ok, Rt3.Menu...).
class Rt3 : public QObject
{
    Q_OBJECT

public:
    enum Key {
        Up, Down, Left, Right, Ok, RotL, RotR, Esc, C,
        Menu, Nav, Audio, Tel, Trip, Clim, Dark, Band,
        Source, Eq, Prev, Next, List, Ta, Eject, Sos,
        Green, Red, Msgs,
        Digit0, Digit1, Digit2, Digit3, Digit4, Digit5, Digit6, Digit7, Digit8, Digit9,
        Star, Hash,
        VolUp, VolDown, VolPress
    };
    Q_ENUM(Key)
};
