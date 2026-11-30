#include "carstate.h"
#include "keyinput.h"
#include "rt3.h"
#include "selftest.h"

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QtQml/qqml.h>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("rt3ui"));
    QGuiApplication::setApplicationVersion(QStringLiteral("0.1"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Infotainment UI for the RT3 replacement"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption fullscreen(QStringLiteral("fullscreen"), QStringLiteral("Fill the screen (in the car)."));
    QCommandLineOption noSimulator(QStringLiteral("no-simulator"),
                                   QStringLiteral("Disable the PC keyboard car simulation (reverse gear, climate...)."));
    QCommandLineOption selftest(QStringLiteral("selftest"),
                                QStringLiteral("Run comma-separated test steps, then quit. See selftest.h."),
                                QStringLiteral("steps"));
    parser.addOptions({ fullscreen, noSimulator, selftest });
    parser.process(app);

    // Car state and key input are created here so that the keypad link and the
    // CAN module can feed them later. QML must get these exact instances, so they
    // are registered as singleton instances (Qt 6.4 has no singleton factory).
    CarState car;
    KeyInput keys;
    keys.setSimulatorEnabled(!parser.isSet(noSimulator));
    app.installEventFilter(&keys);
    // All C++ types for QML are registered here, by hand, so that the module's
    // own registration and these instances never get out of step.
    qmlRegisterUncreatableType<Rt3>("Rt3Ui", 1, 0, "Rt3", QStringLiteral("Rt3 only provides the Key enum"));
    qmlRegisterSingletonInstance("Rt3Ui", 1, 0, "Car", &car);
    qmlRegisterSingletonInstance("Rt3Ui", 1, 0, "KeyInput", &keys);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("startFullScreen"), parser.isSet(fullscreen));
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.load(QUrl(QStringLiteral("qrc:/Rt3Ui/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    SelfTest *test = nullptr;
    if (parser.isSet(selftest)) {
        test = new SelfTest(&engine, &keys, &car, parser.value(selftest).split(QLatin1Char(',')), &app);
        test->start();
    }

    return app.exec();
}
