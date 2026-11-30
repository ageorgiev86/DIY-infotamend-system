#pragma once

#include "keypad_protocol.h"

#include <QObject>
#include <QSerialPort>
#include <QTimer>

class KeyInput;

// Receives the RT3 front panel from the keypad microcontroller over UART
// (protocol: firmware/keypad/keypad_protocol.h) and feeds KeyInput, so the
// UI handles it exactly like the PC keyboard: short / long press, repeat.
// Reopens the port when it goes away and pings the keypad every 2 s.
class KeypadLink : public QObject
{
    Q_OBJECT

public:
    KeypadLink(const QString &port, KeyInput *keys, QObject *parent = nullptr);

    bool connected() const { return m_connected; }

private:
    void openPort();
    void onData();
    void onFrame();
    void setConnected(bool on);

    QSerialPort m_port;
    KeyInput *m_keys;
    kp::Parser m_parser;
    QTimer m_ping;
    QTimer m_reopen;
    qint64 m_lastHello = 0;
    bool m_connected = false;
    bool m_warned = false;
};
