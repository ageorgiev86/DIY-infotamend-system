#include "gpioinput.h"

#include <QSocketNotifier>
#include <QTimer>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <linux/gpio.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace {
constexpr unsigned kDebounceUs = 30000;
}

GpioInput::GpioInput(const QString &chip, int line, bool activeLow, QObject *parent)
    : QObject(parent), m_chip(chip), m_line(line), m_activeLow(activeLow)
{
}

GpioInput::~GpioInput()
{
    if (m_fd >= 0)
        ::close(m_fd);
}

bool GpioInput::open(QString *error)
{
    const int chip = ::open(m_chip.toLocal8Bit().constData(), O_RDONLY | O_CLOEXEC);
    if (chip < 0) {
        *error = QStringLiteral("%1: %2").arg(m_chip, QString::fromLocal8Bit(std::strerror(errno)));
        return false;
    }

    auto request = [&](bool withDebounce) {
        gpio_v2_line_request req;
        std::memset(&req, 0, sizeof(req));
        req.offsets[0] = unsigned(m_line);
        req.num_lines = 1;
        std::strncpy(req.consumer, "rt3ui", sizeof(req.consumer) - 1);
        req.config.flags = GPIO_V2_LINE_FLAG_INPUT | GPIO_V2_LINE_FLAG_EDGE_RISING
                         | GPIO_V2_LINE_FLAG_EDGE_FALLING | GPIO_V2_LINE_FLAG_BIAS_PULL_UP;
        if (m_activeLow)
            req.config.flags |= GPIO_V2_LINE_FLAG_ACTIVE_LOW;
        if (withDebounce) {
            req.config.num_attrs = 1;
            req.config.attrs[0].mask = 1;
            req.config.attrs[0].attr.id = GPIO_V2_LINE_ATTR_ID_DEBOUNCE;
            req.config.attrs[0].attr.debounce_period_us = kDebounceUs;
        }
        return ::ioctl(chip, GPIO_V2_GET_LINE_IOCTL, &req) < 0 ? -1 : req.fd;
    };

    m_fd = request(true);
    m_kernelDebounce = m_fd >= 0;
    if (m_fd < 0)
        m_fd = request(false);          // older drivers: debounce here instead
    const int err = errno;
    ::close(chip);
    if (m_fd < 0) {
        *error = QStringLiteral("%1 line %2: %3").arg(m_chip).arg(m_line).arg(QString::fromLocal8Bit(std::strerror(err)));
        return false;
    }

    // events are drained in a loop, so reads must not block
    ::fcntl(m_fd, F_SETFL, ::fcntl(m_fd, F_GETFL) | O_NONBLOCK);

    bool value = false;
    if (readValue(&value))
        m_active = value;

    m_notifier = new QSocketNotifier(m_fd, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &GpioInput::onEvent);
    if (!m_kernelDebounce) {
        m_debounce = new QTimer(this);
        m_debounce->setSingleShot(true);
        m_debounce->setInterval(int(kDebounceUs / 1000));
        connect(m_debounce, &QTimer::timeout, this, &GpioInput::settle);
    }
    return true;
}

bool GpioInput::readValue(bool *value)
{
    gpio_v2_line_values values;
    std::memset(&values, 0, sizeof(values));
    values.mask = 1;
    if (::ioctl(m_fd, GPIO_V2_LINE_GET_VALUES_IOCTL, &values) < 0)
        return false;
    *value = values.bits & 1;            // already inverted by the kernel for active-low
    return true;
}

void GpioInput::onEvent()
{
    // drain the events; the current level is read afterwards
    gpio_v2_line_event events[8];
    while (::read(m_fd, events, sizeof(events)) > 0) {
    }
    if (m_debounce)
        m_debounce->start();
    else
        settle();
}

void GpioInput::settle()
{
    bool value = false;
    if (!readValue(&value) || value == m_active)
        return;
    m_active = value;
    emit changed(value);
}
