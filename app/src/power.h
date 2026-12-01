#pragma once

#include <QObject>
#include <QStringList>
#include <QTimer>

class CarState;

// What happens with the ignition (ACC), like the original RT3:
//  - ignition off: the screen goes dark and the sound stops, but the system
//    stays up for a minute by default, like the car's own electronics, so
//    starting the engine
//    again brings everything back at once;
//  - still off after that: the system shuts down cleanly. The power board
//    cuts the supply only after that (gpio-poweroff, or the CAN transceiver
//    going to sleep), so the memory card is never cut while writing.
// QML singleton "Power".
class Power : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY changed)       // on, standby, shutdown
    Q_PROPERTY(int remaining READ remaining NOTIFY changed)   // seconds until shutdown, in standby

public:
    // command: what shuts the system down (empty: do nothing, for the PC)
    Power(CarState *car, int delaySeconds, const QStringList &command, QObject *parent = nullptr);

    QString state() const { return m_state; }
    int remaining() const { return m_remaining; }

signals:
    void changed();

private:
    void onIgnition();
    void tick();

    CarState *m_car;
    int m_delay;
    QStringList m_command;
    QTimer m_timer;
    QString m_state = QStringLiteral("on");
    int m_remaining = 0;
};
