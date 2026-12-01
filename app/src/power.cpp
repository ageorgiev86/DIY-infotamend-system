#include "power.h"

#include "carstate.h"

#include <QProcess>

Power::Power(CarState *car, int delaySeconds, const QStringList &command, QObject *parent)
    : QObject(parent), m_car(car), m_delay(qMax(0, delaySeconds)), m_command(command)
{
    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &Power::tick);
    connect(car, &CarState::ignitionChanged, this, &Power::onIgnition);
    onIgnition();
}

void Power::onIgnition()
{
    if (m_state == QLatin1String("shutdown"))
        return;
    if (m_car->ignition()) {
        if (m_state != QLatin1String("on"))
            qInfo("power: ignition on");
        m_timer.stop();
        m_state = QStringLiteral("on");
        m_remaining = 0;
    } else {
        qInfo("power: ignition off, shutting down in %d s unless it comes back", m_delay);
        m_state = QStringLiteral("standby");
        m_remaining = m_delay;
        m_timer.start();
    }
    emit changed();
    if (m_state == QLatin1String("standby") && m_remaining == 0)
        tick();
}

void Power::tick()
{
    if (m_remaining > 0)
        --m_remaining;
    if (m_remaining > 0) {
        emit changed();
        return;
    }
    m_timer.stop();
    m_state = QStringLiteral("shutdown");
    emit changed();
    if (m_command.isEmpty()) {
        qInfo("power: would shut down now (no shutdown command)");
        return;
    }
    qInfo("power: shutting down: %s", qPrintable(m_command.join(QLatin1Char(' '))));
    if (!QProcess::startDetached(m_command.first(), m_command.mid(1)))
        qWarning("power: could not run %s", qPrintable(m_command.first()));
}
