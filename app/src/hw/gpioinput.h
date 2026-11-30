#pragma once

#include <QObject>
#include <QString>

class QSocketNotifier;
class QTimer;

// One input pin read through the Linux GPIO character device (uAPI v2), so
// no extra library is needed. Made for signals from the car through an
// optocoupler: the internal pull-up is on and "active" means the pin is
// pulled low (active-low), unless activeLow is false.
//
// Changes are reported after a 30 ms debounce, done by the kernel when it
// can, otherwise here.
class GpioInput : public QObject
{
    Q_OBJECT

public:
    GpioInput(const QString &chip, int line, bool activeLow, QObject *parent = nullptr);
    ~GpioInput() override;

    bool open(QString *error);
    bool active() const { return m_active; }

signals:
    void changed(bool active);

private:
    void onEvent();
    bool readValue(bool *value);
    void settle();

    QString m_chip;
    int m_line;
    bool m_activeLow;
    int m_fd = -1;
    bool m_active = false;
    bool m_kernelDebounce = false;
    QSocketNotifier *m_notifier = nullptr;
    QTimer *m_debounce = nullptr;
};
