#pragma once

#include <QHash>
#include <QObject>

class QTimer;

// Turns raw input into RT3 key events for the UI.
//
// Sources: the PC keyboard (an event filter on the application) and the RT3
// keypad microcontroller (KeypadLink calls keyDown / keyUp). Both go through
// the same timing rules below.
//
// Knobs and arrows: pressed() at once, repeated while held.
// Buttons: pressed() on release if let go within 700 ms, otherwise
// longPressed() once at 700 ms (e.g. to store a radio station). The short
// press must wait for the release, or a long press would also do the short one.
// QML sees the one instance made in main() as the singleton KeyInput.
class KeyInput : public QObject
{
    Q_OBJECT

public:
    explicit KeyInput(QObject *parent = nullptr);

    // Lets tests and the self-test runner press keys without a keyboard.
    Q_INVOKABLE void inject(int key, bool longPress = false);

    // A physical key went down / up. source tells keys of different devices
    // apart. With autoRepeat, knobs and arrows repeat here while held (the PC
    // keyboard repeats by itself, the keypad does not).
    void keyDown(int key, int source, bool autoRepeat);
    void keyUp(int key, int source);

    // Simulator shortcuts (reverse gear, climate panel...) can be turned off
    // for use in the car.
    void setSimulatorEnabled(bool enabled) { m_simulator = enabled; }

signals:
    void pressed(int key);
    void longPressed(int key);
    // Car simulation from the PC keyboard; passed to Car.simulate().
    void simulate(const QString &action);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    bool m_simulator = true;
    QTimer *timerFor(QHash<int, QTimer *> &timers, int source);

    QHash<int, QTimer *> m_longTimers;     // source key -> running while a button is held
    QHash<int, QTimer *> m_repeatTimers;   // source key -> repeats an arrow or knob while held
};
