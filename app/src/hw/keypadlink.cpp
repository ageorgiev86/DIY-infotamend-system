#include "keypadlink.h"

#include "keyinput.h"
#include "rt3.h"

#include <QDateTime>

namespace {

constexpr int kSourceBase = 0x10000;   // keeps keypad keys apart from PC keyboard keys in KeyInput

int rt3KeyFor(uint8_t code)
{
    switch (code) {
    case kp::K_UP: return Rt3::Up;
    case kp::K_DOWN: return Rt3::Down;
    case kp::K_LEFT: return Rt3::Left;
    case kp::K_RIGHT: return Rt3::Right;
    case kp::K_OK: return Rt3::Ok;
    case kp::K_ESC: return Rt3::Esc;
    case kp::K_C: return Rt3::C;
    case kp::K_MENU: return Rt3::Menu;
    case kp::K_NAV: return Rt3::Nav;
    case kp::K_AUDIO: return Rt3::Audio;
    case kp::K_TEL: return Rt3::Tel;
    case kp::K_TRIP: return Rt3::Trip;
    case kp::K_CLIM: return Rt3::Clim;
    case kp::K_DARK: return Rt3::Dark;
    case kp::K_BAND: return Rt3::Band;
    case kp::K_SOURCE: return Rt3::Source;
    case kp::K_EQ: return Rt3::Eq;
    case kp::K_PREV: return Rt3::Prev;
    case kp::K_NEXT: return Rt3::Next;
    case kp::K_LIST: return Rt3::List;
    case kp::K_TA: return Rt3::Ta;
    case kp::K_EJECT: return Rt3::Eject;
    case kp::K_SOS: return Rt3::Sos;
    case kp::K_GREEN: return Rt3::Green;
    case kp::K_RED: return Rt3::Red;
    case kp::K_MSGS: return Rt3::Msgs;
    case kp::K_STAR: return Rt3::Star;
    case kp::K_HASH: return Rt3::Hash;
    case kp::K_VOLPRESS: return Rt3::VolPress;
    default: break;
    }
    if (code >= kp::K_0 && code <= kp::K_9)
        return Rt3::Digit0 + (code - kp::K_0);
    return -1;
}

} // namespace

KeypadLink::KeypadLink(const QString &port, KeyInput *keys, QObject *parent)
    : QObject(parent), m_keys(keys)
{
    m_port.setPortName(port);
    m_port.setBaudRate(38400);          // see firmware/keypad/keypad.ino
    m_port.setDataBits(QSerialPort::Data8);
    m_port.setParity(QSerialPort::NoParity);
    m_port.setStopBits(QSerialPort::OneStop);
    m_port.setFlowControl(QSerialPort::NoFlowControl);
    connect(&m_port, &QSerialPort::readyRead, this, &KeypadLink::onData);
    connect(&m_port, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError e) {
        if (e == QSerialPort::ResourceError && m_port.isOpen()) {      // unplugged
            qWarning("keypad: %s lost", qPrintable(m_port.portName()));
            m_port.close();
            setConnected(false);
        }
    });

    m_reopen.setInterval(3000);
    connect(&m_reopen, &QTimer::timeout, this, &KeypadLink::openPort);
    m_reopen.start();

    // PING every 2 s; no HELLO for 5 s means the keypad is gone
    m_ping.setInterval(2000);
    connect(&m_ping, &QTimer::timeout, this, [this] {
        if (!m_port.isOpen())
            return;
        uint8_t frame[kp::MAX_PAYLOAD + 4];
        const uint8_t n = kp::encode(kp::PING, nullptr, 0, frame);
        m_port.write(reinterpret_cast<const char *>(frame), n);
        if (m_connected && QDateTime::currentMSecsSinceEpoch() - m_lastHello > 5000)
            setConnected(false);
    });
    m_ping.start();
    openPort();
}

void KeypadLink::openPort()
{
    if (m_port.isOpen())
        return;
    if (!m_port.open(QIODevice::ReadWrite)) {
        if (!m_warned)
            qWarning("keypad: cannot open %s: %s", qPrintable(m_port.portName()), qPrintable(m_port.errorString()));
        m_warned = true;
        return;
    }
    m_warned = false;
    qInfo("keypad: listening on %s", qPrintable(m_port.portName()));
}

void KeypadLink::setConnected(bool on)
{
    if (on == m_connected)
        return;
    m_connected = on;
    qInfo("keypad: %s", on ? "connected" : "not answering");
}

void KeypadLink::onData()
{
    const QByteArray data = m_port.readAll();
    for (char c : data) {
        if (m_parser.feed(uint8_t(c)))
            onFrame();
    }
}

void KeypadLink::onFrame()
{
    const uint8_t *p = m_parser.payload;
    switch (m_parser.type) {
    case kp::HELLO:
        if (!m_connected && m_parser.length >= 2)
            qInfo("keypad: firmware %d.%d", p[0], p[1]);
        m_lastHello = QDateTime::currentMSecsSinceEpoch();
        setConnected(true);
        break;
    case kp::KEY: {
        if (m_parser.length < 2)
            break;
        const int key = rt3KeyFor(p[0]);
        if (key < 0)
            break;
        if (p[1])
            m_keys->keyDown(key, kSourceBase + p[0], true);
        else
            m_keys->keyUp(key, kSourceBase + p[0]);
        break;
    }
    case kp::ENCODER: {
        if (m_parser.length < 2)
            break;
        const int steps = int8_t(p[1]);
        const bool volume = p[0] == kp::ENC_VOLUME;
        const int key = volume ? (steps > 0 ? Rt3::VolUp : Rt3::VolDown)
                               : (steps > 0 ? Rt3::RotR : Rt3::RotL);
        for (int i = 0; i < qAbs(steps); ++i)
            m_keys->inject(key);
        break;
    }
    default:
        break;
    }
}
