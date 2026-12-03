#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

// Everything the UI knows about the car: climate, vehicle data, parking
// sensors, reverse gear. Today the values are simulated; later they come from
// the car bus through the CAN module (SocketCAN). The UI only reads this.
// QML sees the one instance made in main() as the singleton Car.
class CarState : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool reverse READ reverse NOTIFY reverseChanged)
    Q_PROPERTY(bool driving READ driving NOTIFY drivingChanged)
    // Car lights on (from the lights wire): keypad backlight and night mode.
    Q_PROPERTY(bool lights READ lights NOTIFY lightsChanged)
    // Ignition (ACC) on: from a wire through an optocoupler today, from CAN later.
    Q_PROPERTY(bool ignition READ ignition NOTIFY ignitionChanged)
    Q_PROPERTY(QVariantMap climate READ climate NOTIFY climateChanged)
    Q_PROPERTY(QVariantMap vehicle READ vehicle NOTIFY vehicleChanged)
    // Parking sensors, left to right, distance in metres; -1 = nothing detected.
    Q_PROPERTY(QVariantList pdcFront READ pdcFront NOTIFY pdcChanged)
    Q_PROPERTY(QVariantList pdcRear READ pdcRear NOTIFY pdcChanged)
    Q_PROPERTY(bool pdcOff READ pdcOff NOTIFY pdcChanged)

public:
    struct Trip { double km; double litres; int minutes; };

    explicit CarState(QObject *parent = nullptr);

    bool reverse() const { return m_reverse; }
    bool driving() const { return m_driving; }
    bool lights() const { return m_lights; }
    bool ignition() const { return m_ignition; }

    // Inputs from the car (GPIO today, the CAN module later).
    void setReverse(bool on);
    void setLights(bool on);
    void setIgnition(bool on);
    QVariantMap climate() const;
    QVariantMap vehicle() const;
    QVariantList pdcFront() const;
    QVariantList pdcRear() const;
    bool pdcOff() const { return m_pdcOff; }

    // Simulator actions: "reverse", "driving", "drv+", "drv-", "pas+", "pas-",
    // "fan+", "fan-", "auto", "recirc", "fresh", "front", "rear", "dl+", "dr+",
    // "pdc" (next obstacle scenario), "pdcoff", "esp", "lights", "ignition",
    // "trip" / "triplong" (the button on the end of the wiper stalk).
    Q_INVOKABLE void simulate(const QString &action);

    // Trip computer: n = 1 or 2. In the car the BSI keeps the trips (a long
    // press on the stalk button resets the one shown); until the bus is
    // connected the reset is done here.
    Q_INVOKABLE void resetTrip(int n);

    // From the bus: the trip computer button on the wiper stalk was pressed.
    void pressTripButton(bool isLong) { emit tripButton(isLong); }

signals:
    void reverseChanged();
    void drivingChanged();
    void lightsChanged();
    void ignitionChanged();
    void climateChanged();
    void vehicleChanged();
    void pdcChanged();
    // A climate value changed on the climate panel; field names the value
    // ("l", "r", "fan", "auto", "dl", "dr", "front", "rear", "recirc").
    void climateEvent(const QString &field);
    // Other car events worth a pop-up window (ESP, parking sensors off...).
    void carEvent(const QString &title, const QString &value);
    // The trip computer button on the end of the wiper stalk.
    void tripButton(bool isLong);

private:
    struct Climate {
        double left = 21.5;
        double right = 22.0;
        int fan = 3;            // 0..7
        bool autoMode = true;
        // air intake: 0 automatic (the climate chooses), 1 recirculation, 2 outside air
        int air = 0;
        int distLeft = 1;       // index into the air direction list
        int distRight = 1;
        bool frontDefrost = false;
        bool rearDefrost = false;
    };

    bool m_reverse = false;
    bool m_driving = false;
    bool m_lights = false;
    bool m_ignition = true;     // on until a wire or the bus says otherwise
    bool m_pdcOff = false;
    bool m_esp = true;
    int m_pdcScenario = 1;

    Trip m_trip[2] = { { 128, 8.7, 112 }, { 1843, 129.0, 1625 } };
    double m_instant = -1;      // l/100 km now; -1 while standing
    QTimer m_driveTimer;        // moves the simulated trips on while driving
    Climate m_climate;
};
