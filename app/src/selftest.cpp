#include "selftest.h"

#include "carstate.h"
#include "keyinput.h"
#include "rt3.h"

#include <QCoreApplication>
#include <QFile>
#include <QImage>
#include <QKeyEvent>
#include <QMetaEnum>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTimer>

namespace {
constexpr int kStepDelayMs = 120;   // let bindings and animations settle between steps
}

SelfTest::SelfTest(QQmlApplicationEngine *engine, KeyInput *keys, CarState *car,
                   const QStringList &steps, QObject *parent)
    : QObject(parent), m_engine(engine), m_keys(keys), m_car(car), m_steps(steps)
{
}

void SelfTest::start()
{
    QTimer::singleShot(400, this, &SelfTest::runNext);
}

void SelfTest::fail(const QString &message)
{
    qCritical("selftest: %s", qPrintable(message));
    QCoreApplication::exit(1);
}

void SelfTest::runNext()
{
    if (m_index >= m_steps.size()) {
        qInfo("selftest: %lld steps done", static_cast<long long>(m_steps.size()));
        QCoreApplication::exit(0);
        return;
    }

    const QString step = m_steps.at(m_index++).trimmed();
    int delay = kStepDelayMs;
    const QMetaEnum keys = QMetaEnum::fromType<Rt3::Key>();

    if (step.startsWith(QLatin1String("wait:"))) {
        delay = step.mid(5).toInt();
    } else if (step.startsWith(QLatin1String("check:"))) {
        // check:property=value on the window, or check:object.property=value on a child with that objectName
        const QString spec = step.mid(6);
        const int eq = spec.indexOf(QLatin1Char('='));
        const auto roots = m_engine->rootObjects();
        if (eq < 0 || roots.isEmpty())
            return fail(QStringLiteral("bad step '%1'").arg(step));
        QString name = spec.left(eq);
        QObject *target = roots.first();
        const int dot = name.indexOf(QLatin1Char('.'));
        if (dot >= 0) {
            target = target->findChild<QObject *>(name.left(dot));
            name = name.mid(dot + 1);
        }
        if (!target)
            return fail(QStringLiteral("no object for '%1'").arg(step));
        const QString actual = target->property(name.toLatin1().constData()).toString();
        if (actual != spec.mid(eq + 1))
            return fail(QStringLiteral("%1: expected '%2', got '%3'").arg(name, spec.mid(eq + 1), actual));
        qInfo("selftest: ok %s", qPrintable(spec));
    } else if (step.startsWith(QLatin1String("touch:"))) {
        QFile file(step.mid(6));          // lets a test script know the moment (e.g. a fake phone event)
        if (!file.open(QIODevice::WriteOnly))
            return fail(QStringLiteral("cannot create %1").arg(file.fileName()));
    } else if (step.startsWith(QLatin1String("sim:"))) {
        emit m_keys->simulate(step.mid(4));     // routed by Main.qml to Car or Phone
    } else if (step.startsWith(QLatin1String("shot:"))) {
        const auto roots = m_engine->rootObjects();
        auto *window = roots.isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(roots.first());
        if (!window)
            return fail(QStringLiteral("no window to grab"));
        const QString path = step.mid(5);
        if (!window->grabWindow().save(path))
            return fail(QStringLiteral("could not save %1").arg(path));
        qInfo("selftest: saved %s", qPrintable(path));
    } else if (step.startsWith(QLatin1String("qtkey:")) || step.startsWith(QLatin1String("qthold:"))) {
        const bool hold = step.startsWith(QLatin1String("qthold:"));
        bool ok = false;
        const int qtKey = QMetaEnum::fromType<Qt::Key>().keyToValue(step.mid(hold ? 7 : 6).toLatin1().constData(), &ok);
        const auto roots = m_engine->rootObjects();
        QObject *target = roots.isEmpty() ? nullptr : roots.first();
        if (!ok || !target)
            return fail(QStringLiteral("bad step '%1'").arg(step));
        QKeyEvent press(QEvent::KeyPress, qtKey, Qt::NoModifier);
        QCoreApplication::sendEvent(target, &press);
        auto release = [target, qtKey] {
            QKeyEvent ev(QEvent::KeyRelease, qtKey, Qt::NoModifier);
            QCoreApplication::sendEvent(target, &ev);
        };
        if (hold) {
            QTimer::singleShot(900, target, release);     // past the 700 ms long press
            delay = 1100;
        } else {
            release();
        }
    } else if (step.startsWith(QLatin1String("hold:"))) {
        bool ok = false;
        const int key = keys.keyToValue(step.mid(5).toLatin1().constData(), &ok);
        if (!ok)
            return fail(QStringLiteral("unknown key in step '%1'").arg(step));
        m_keys->inject(key, true);
    } else if (!step.isEmpty()) {
        bool ok = false;
        const int key = keys.keyToValue(step.toLatin1().constData(), &ok);
        if (!ok)
            return fail(QStringLiteral("unknown step '%1'").arg(step));
        m_keys->inject(key, false);
    }

    QTimer::singleShot(delay, this, &SelfTest::runNext);
}
