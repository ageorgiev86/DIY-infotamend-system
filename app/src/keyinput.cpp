#include "keyinput.h"

#include "rt3.h"

#include <QKeyEvent>
#include <QTimer>

namespace {

constexpr int kLongPressMs = 700;
constexpr int kRepeatDelayMs = 450;
constexpr int kRepeatMs = 120;

// PC keyboard -> RT3 key. Same layout as the HTML simulator.
int rt3KeyFor(int qtKey)
{
    switch (qtKey) {
    case Qt::Key_Up: return Rt3::Up;
    case Qt::Key_Down: return Rt3::Down;
    case Qt::Key_Left: return Rt3::Left;
    case Qt::Key_Right: return Rt3::Right;
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Space: return Rt3::Ok;
    case Qt::Key_Q: return Rt3::RotL;
    case Qt::Key_E: return Rt3::RotR;
    case Qt::Key_Escape: return Rt3::Esc;
    case Qt::Key_Backspace: return Rt3::C;
    case Qt::Key_M: return Rt3::Menu;
    case Qt::Key_N: return Rt3::Nav;
    case Qt::Key_A: return Rt3::Audio;
    case Qt::Key_T: return Rt3::Tel;
    case Qt::Key_I: return Rt3::Trip;
    case Qt::Key_K: return Rt3::Clim;
    case Qt::Key_D: return Rt3::Dark;
    case Qt::Key_B: return Rt3::Band;
    case Qt::Key_S: return Rt3::Source;
    case Qt::Key_U: return Rt3::Eq;
    case Qt::Key_Comma: return Rt3::Prev;
    case Qt::Key_Period: return Rt3::Next;
    case Qt::Key_L: return Rt3::List;
    case Qt::Key_P: return Rt3::Ta;
    case Qt::Key_J: return Rt3::Eject;
    case Qt::Key_O: return Rt3::Sos;
    case Qt::Key_G: return Rt3::Green;
    case Qt::Key_H: return Rt3::Red;
    case Qt::Key_Y: return Rt3::Msgs;
    case Qt::Key_Asterisk: return Rt3::Star;
    case Qt::Key_NumberSign: return Rt3::Hash;
    case Qt::Key_Plus:
    case Qt::Key_Equal: return Rt3::VolUp;
    case Qt::Key_Minus: return Rt3::VolDown;
    case Qt::Key_X: return Rt3::VolPress;
    default: break;
    }
    if (qtKey >= Qt::Key_0 && qtKey <= Qt::Key_9)
        return Rt3::Digit0 + (qtKey - Qt::Key_0);
    return -1;
}

// Keys that repeat while held, like turning a knob or holding an arrow.
bool repeats(int rt3Key)
{
    switch (rt3Key) {
    case Rt3::Up: case Rt3::Down: case Rt3::Left: case Rt3::Right:
    case Rt3::RotL: case Rt3::RotR: case Rt3::VolUp: case Rt3::VolDown:
        return true;
    default:
        return false;
    }
}

QString simulatorActionFor(int qtKey)
{
    switch (qtKey) {
    case Qt::Key_R: return QStringLiteral("reverse");
    case Qt::Key_V: return QStringLiteral("driving");
    case Qt::Key_F: return QStringLiteral("lights");
    case Qt::Key_F1: return QStringLiteral("drv-");
    case Qt::Key_F2: return QStringLiteral("drv+");
    case Qt::Key_F3: return QStringLiteral("pas-");
    case Qt::Key_F4: return QStringLiteral("pas+");
    case Qt::Key_F5: return QStringLiteral("fan-");
    case Qt::Key_F6: return QStringLiteral("fan+");
    case Qt::Key_F7: return QStringLiteral("auto");
    case Qt::Key_F8: return QStringLiteral("pdc");
    case Qt::Key_F9: return QStringLiteral("pdcoff");
    case Qt::Key_F10: return QStringLiteral("esp");
    case Qt::Key_F11: return QStringLiteral("ignition");
    case Qt::Key_Z: return QStringLiteral("phone:call");
    case Qt::Key_W: return QStringLiteral("phone:msg");
    default: return {};
    }
}

} // namespace

KeyInput::KeyInput(QObject *parent)
    : QObject(parent)
{
}

void KeyInput::inject(int key, bool longPress)
{
    if (longPress)
        emit longPressed(key);
    else
        emit pressed(key);
}

QTimer *KeyInput::timerFor(QHash<int, QTimer *> &timers, int source)
{
    QTimer *timer = timers.value(source);
    if (!timer) {
        timer = new QTimer(this);
        timers.insert(source, timer);
    }
    return timer;
}

void KeyInput::keyDown(int key, int source, bool autoRepeat)
{
    // Knobs and arrows act at once and repeat while held.
    if (repeats(key)) {
        emit pressed(key);
        if (autoRepeat) {
            QTimer *timer = timerFor(m_repeatTimers, source);
            timer->disconnect();
            timer->setInterval(kRepeatDelayMs);
            connect(timer, &QTimer::timeout, this, [this, key, timer] {
                timer->setInterval(kRepeatMs);
                emit pressed(key);
            });
            timer->start();
        }
        return;
    }
    // Buttons wait: released before 700 ms is a short press (sent on release),
    // held for 700 ms is a long press (sent then, and the release is ignored).
    QTimer *timer = timerFor(m_longTimers, source);
    timer->disconnect();
    timer->setSingleShot(true);
    timer->setInterval(kLongPressMs);
    connect(timer, &QTimer::timeout, this, [this, key] { emit longPressed(key); });
    timer->start();
}

void KeyInput::keyUp(int key, int source)
{
    if (QTimer *repeat = m_repeatTimers.value(source))
        repeat->stop();
    if (repeats(key))
        return;
    QTimer *timer = m_longTimers.value(source);
    const bool wasHeld = timer && timer->isActive();
    if (timer)
        timer->stop();
    if (wasHeld)
        emit pressed(key);
}

bool KeyInput::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::KeyPress && event->type() != QEvent::KeyRelease)
        return QObject::eventFilter(watched, event);

    auto *ke = static_cast<QKeyEvent *>(event);
    const int qtKey = ke->key();

    if (event->type() == QEvent::KeyRelease) {
        const int key = rt3KeyFor(qtKey);
        if (!ke->isAutoRepeat() && key >= 0)
            keyUp(key, qtKey);
        return key >= 0;
    }

    if (m_simulator && !ke->isAutoRepeat()) {
        const QString action = simulatorActionFor(qtKey);
        if (!action.isEmpty()) {
            emit simulate(action);
            return true;
        }
    }

    const int key = rt3KeyFor(qtKey);
    if (key < 0)
        return QObject::eventFilter(watched, event);

    if (ke->isAutoRepeat()) {
        if (repeats(key))
            emit pressed(key);          // the keyboard repeats knobs and arrows by itself
        return true;
    }
    keyDown(key, qtKey, false);
    return true;
}
