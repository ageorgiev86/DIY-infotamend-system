#pragma once

#include <QHash>
#include <QObject>

class QTimer;

// Turns raw input into RT3 key events for the UI.
//
// Today the source is the PC keyboard (an event filter on the application).
// The keypad microcontroller will feed the same signals later.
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
    QHash<int, QTimer *> m_longTimers;   // Qt key -> running while a button is held
};
