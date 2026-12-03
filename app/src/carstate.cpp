#include "carstate.h"

#include <QtGlobal>

namespace {

const QStringList kAirDirections = {
    QStringLiteral("лице"),
    QStringLiteral("лице + крака"),
    QStringLiteral("крака"),
    QStringLiteral("крака + стъкло"),
};

// Example obstacle scenarios for the simulator (front / rear, left -> right).
struct PdcScenario {
    double front[4];
    double rear[4];
};
const PdcScenario kScenarios[] = {
    { { -1, -1, -1, -1 }, { -1, -1, -1, -1 } },        // nothing
    { { -1, -1, -1, -1 }, { -1, 0.8, 0.45, 0.6 } },    // behind
    { { 0.3, 0.6, 0.75, -1 }, { -1, -1, -1, -1 } },    // in front
    { { -1, 0.55, 0.4, -1 }, { 0.5, -1, 0.3, 0.7 } },  // tight space
};
constexpr int kScenarioCount = int(sizeof(kScenarios) / sizeof(kScenarios[0]));

QVariantList toList(const double (&values)[4], bool off)
{
    QVariantList out;
    for (double v : values)
        out << (off ? -1.0 : v);
    return out;
}

} // namespace

CarState::CarState(QObject *parent)
    : QObject(parent)
{
}

QVariantMap CarState::climate() const
{
    const Climate &c = m_climate;
    return {
        { QStringLiteral("left"), c.left },
        { QStringLiteral("right"), c.right },
        { QStringLiteral("fan"), c.fan },
        { QStringLiteral("auto"), c.autoMode },
        { QStringLiteral("recirc"), c.air == 1 },
        { QStringLiteral("air"), c.air == 1 ? QStringLiteral("recirc") : c.air == 2 ? QStringLiteral("fresh") : QStringLiteral("auto") },
        { QStringLiteral("distLeft"), c.frontDefrost ? QStringLiteral("стъкло") : kAirDirections.at(c.distLeft) },
        { QStringLiteral("distRight"), c.frontDefrost ? QStringLiteral("стъкло") : kAirDirections.at(c.distRight) },
        { QStringLiteral("frontDefrost"), c.frontDefrost },
        { QStringLiteral("rearDefrost"), c.rearDefrost },
    };
}

QVariantMap CarState::vehicle() const
{
    // Example values until the car bus is connected.
    return {
        { QStringLiteral("outside"), 8 },
        { QStringLiteral("coolant"), 90 },
        { QStringLiteral("oil"), 96 },
        { QStringLiteral("battery"), 14.2 },
        { QStringLiteral("fuelRange"), 420 },
        { QStringLiteral("fuelPercent"), 62 },
        { QStringLiteral("consumption"), 6.8 },
        { QStringLiteral("rpm"), m_driving ? 2150 : 850 },
        { QStringLiteral("speed"), m_driving ? 46 : 0 },
        { QStringLiteral("tripKm"), 128 },
        { QStringLiteral("tripTime"), QStringLiteral("1:52") },
        { QStringLiteral("avgSpeed"), 68 },
        { QStringLiteral("serviceKm"), 8200 },
        { QStringLiteral("odometer"), 186420 },
        { QStringLiteral("tyres"), QVariantList{ 2.3, 2.3, 2.1, 2.4 } },   // FL, FR, RL, RR in bar
        { QStringLiteral("esp"), m_esp },
    };
}

QVariantList CarState::pdcFront() const
{
    return toList(kScenarios[m_pdcScenario].front, m_pdcOff);
}

QVariantList CarState::pdcRear() const
{
    return toList(kScenarios[m_pdcScenario].rear, m_pdcOff);
}

void CarState::setReverse(bool on)
{
    if (on == m_reverse)
        return;
    m_reverse = on;
    emit reverseChanged();
}

void CarState::setLights(bool on)
{
    if (on == m_lights)
        return;
    m_lights = on;
    emit lightsChanged();
}

void CarState::setIgnition(bool on)
{
    if (on == m_ignition)
        return;
    m_ignition = on;
    emit ignitionChanged();
}

void CarState::simulate(const QString &action)
{
    Climate &c = m_climate;
    QString field;

    if (action == QLatin1String("reverse")) {
        setReverse(!m_reverse);
        return;
    }
    if (action == QLatin1String("ignition")) {
        setIgnition(!m_ignition);
        return;
    }
    if (action == QLatin1String("lights")) {
        setLights(!m_lights);
        return;
    }
    if (action == QLatin1String("driving")) {
        m_driving = !m_driving;
        emit drivingChanged();
        emit vehicleChanged();
        return;
    }
    if (action == QLatin1String("pdc")) {
        m_pdcScenario = (m_pdcScenario + 1) % kScenarioCount;
        emit pdcChanged();
        return;
    }
    if (action == QLatin1String("pdcoff")) {
        m_pdcOff = !m_pdcOff;
        emit pdcChanged();
        emit carEvent(QStringLiteral("Парктроник"), m_pdcOff ? QStringLiteral("изключен") : QStringLiteral("включен"));
        return;
    }
    if (action == QLatin1String("esp")) {
        m_esp = !m_esp;
        emit vehicleChanged();
        emit carEvent(QStringLiteral("ESP"), m_esp ? QStringLiteral("включен") : QStringLiteral("изключен"));
        return;
    }

    if (action == QLatin1String("drv+") || action == QLatin1String("drv-")) {
        c.left = qBound(16.0, c.left + (action.endsWith('+') ? 0.5 : -0.5), 28.0);
        field = QStringLiteral("l");
    } else if (action == QLatin1String("pas+") || action == QLatin1String("pas-")) {
        c.right = qBound(16.0, c.right + (action.endsWith('+') ? 0.5 : -0.5), 28.0);
        field = QStringLiteral("r");
    } else if (action == QLatin1String("fan+") || action == QLatin1String("fan-")) {
        c.fan = qBound(0, c.fan + (action.endsWith('+') ? 1 : -1), 7);
        c.autoMode = false;
        field = QStringLiteral("fan");
    } else if (action == QLatin1String("auto")) {
        c.autoMode = true;
        c.fan = 3;
        c.frontDefrost = false;
        c.air = 0;
        field = QStringLiteral("auto");
    } else if (action == QLatin1String("recirc") || action == QLatin1String("fresh")) {
        // each button switches its mode on; pressed again, back to automatic
        const int mode = action == QLatin1String("recirc") ? 1 : 2;
        c.air = c.air == mode ? 0 : mode;
        field = QStringLiteral("recirc");
    } else if (action == QLatin1String("front")) {
        c.frontDefrost = !c.frontDefrost;
        if (c.frontDefrost) {
            c.fan = 6;
            c.autoMode = false;
        }
        field = QStringLiteral("front");
    } else if (action == QLatin1String("rear")) {
        c.rearDefrost = !c.rearDefrost;
        field = QStringLiteral("rear");
    } else if (action == QLatin1String("dl+")) {
        c.distLeft = (c.distLeft + 1) % kAirDirections.size();
        c.autoMode = false;
        c.frontDefrost = false;
        field = QStringLiteral("dl");
    } else if (action == QLatin1String("dr+")) {
        c.distRight = (c.distRight + 1) % kAirDirections.size();
        c.autoMode = false;
        c.frontDefrost = false;
        field = QStringLiteral("dr");
    } else {
        qWarning("CarState::simulate: unknown action %s", qPrintable(action));
        return;
    }

    emit climateChanged();
    emit climateEvent(field);
}
