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
//   qtkey:Key_Right        a real key press through the keyboard filter
//   sim:reverse            car simulation action (see CarState::simulate)
//   wait:500               wait in milliseconds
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
