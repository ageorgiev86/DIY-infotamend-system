#pragma once

#include <QObject>
#include <QStringList>

class CarState;
class KeyInput;
class QQmlApplicationEngine;

// Runs a scripted sequence of steps against the running UI, for automated
// checks and screenshots without a keyboard or a screen:
//
//   Menu,Right,Ok          press RT3 keys (names from Rt3::Key)
//   hold:Digit6            long press
//   qtkey:Key_Right        a real key press and release through the keyboard filter
//   qthold:Key_6           a real key held for 900 ms (long press)
//   sim:reverse            car simulation action (see CarState::simulate)
//   sim:phone:call         phone simulation action (see MockPhone::simulate)
//   wait:500               wait in milliseconds
//   touch:/tmp/x           create an empty file (signals an outside test script)
//   check:current=phone    fail unless the window property has that value
//   check:home.focusIndex=2  same for a property of the child with objectName "home"
//   shot:home.png          save a screenshot of the window
//
// The application quits after the last step. Any unknown step fails the run.
class SelfTest : public QObject
{
    Q_OBJECT

public:
    SelfTest(QQmlApplicationEngine *engine, KeyInput *keys, CarState *car,
             const QStringList &steps, QObject *parent = nullptr);

    void start();

private:
    void runNext();
    void fail(const QString &message);

    QQmlApplicationEngine *m_engine;
    KeyInput *m_keys;
    CarState *m_car;
    QStringList m_steps;
    int m_index = 0;
};
