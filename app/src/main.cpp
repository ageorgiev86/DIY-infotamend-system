#include "aa/androidauto.h"
#ifdef RT3_HAVE_AASDK
#include "aa/projection/aaprojection.h"
#endif
#include "audio/dspcontrol.h"
#include "carstate.h"
#include "hw/gpioinput.h"
#include "hw/keypadlink.h"
#include "keyinput.h"
#include "power.h"
#include "phone/bluezphone.h"
#include "phone/mockphone.h"
#include "radio/mocktuner.h"
#include "radio/radio.h"
#include "radio/tef6686.h"
#include "rt3.h"
#include "selftest.h"
#include "speech.h"

#include <QCommandLineParser>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QtQml/qqml.h>

#include <memory>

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
    QCommandLineOption phoneOption(QStringLiteral("phone"),
                                   QStringLiteral("Phone backend: auto (Bluetooth if BlueZ runs, else example data), bluez or mock."),
                                   QStringLiteral("kind"), QStringLiteral("auto"));
    QCommandLineOption gpioChip(QStringLiteral("gpio-chip"), QStringLiteral("GPIO chip device."),
                                QStringLiteral("path"), QStringLiteral("/dev/gpiochip0"));
    QCommandLineOption gpioReverse(QStringLiteral("gpio-reverse"), QStringLiteral("GPIO line of the reverse gear signal."),
                                   QStringLiteral("line"));
    QCommandLineOption gpioLights(QStringLiteral("gpio-lights"), QStringLiteral("GPIO line of the lights signal."),
                                  QStringLiteral("line"));
    QCommandLineOption gpioActiveHigh(QStringLiteral("gpio-active-high"),
                                      QStringLiteral("Signals are high when on (default: low, through an optocoupler)."));
    QCommandLineOption cameraOption(QStringLiteral("camera"), QStringLiteral("Camera to use, by (part of) its name."),
                                    QStringLiteral("name"));
    QCommandLineOption cameraMirror(QStringLiteral("camera-mirror"), QStringLiteral("Flip the camera picture left to right."));
    QCommandLineOption dspUrl(QStringLiteral("dsp-url"), QStringLiteral("CamillaDSP websocket address."),
                              QStringLiteral("url"), QStringLiteral("ws://127.0.0.1:1234"));
    QCommandLineOption noDsp(QStringLiteral("no-dsp"), QStringLiteral("Do not control CamillaDSP."));
    QCommandLineOption keypadPort(QStringLiteral("keypad"), QStringLiteral("Serial port of the RT3 keypad microcontroller."),
                                  QStringLiteral("port"));
    QCommandLineOption radioOption(QStringLiteral("radio"), QStringLiteral("FM tuner: tef6686 or mock (simulated)."),
                                   QStringLiteral("kind"), QStringLiteral("mock"));
    QCommandLineOption radioI2c(QStringLiteral("radio-i2c"), QStringLiteral("I2C bus of the TEF6686."),
                                QStringLiteral("device"), QStringLiteral("/dev/i2c-1"));
    QCommandLineOption radioPatch(QStringLiteral("radio-patch"), QStringLiteral("TEF6686 firmware patch file."),
                                  QStringLiteral("file"));
    QCommandLineOption radioLut(QStringLiteral("radio-lut"), QStringLiteral("TEF6686 patch look-up table file."),
                                QStringLiteral("file"));
    QCommandLineOption radioClock(QStringLiteral("radio-clock"), QStringLiteral("TEF6686 crystal frequency in Hz."),
                                  QStringLiteral("hz"), QStringLiteral("12000000"));
    QCommandLineOption aaOption(QStringLiteral("android-auto"), QStringLiteral("Wireless Android Auto: Bluetooth service and Wi-Fi port."));
    QCommandLineOption aaSsid(QStringLiteral("aa-ssid"), QStringLiteral("Wi-Fi network the phone joins."),
                              QStringLiteral("name"), QStringLiteral("C5-AndroidAuto"));
    QCommandLineOption aaPassword(QStringLiteral("aa-password"), QStringLiteral("Its WPA2 password."), QStringLiteral("password"));
    QCommandLineOption aaIp(QStringLiteral("aa-ip"), QStringLiteral("This system's address on that network."),
                            QStringLiteral("ip"), QStringLiteral("10.0.0.1"));
    QCommandLineOption aaWifi(QStringLiteral("aa-wifi"), QStringLiteral("Wi-Fi interface of that network."),
                              QStringLiteral("interface"), QStringLiteral("wlan0"));
    QCommandLineOption aaPort(QStringLiteral("aa-port"), QStringLiteral("TCP port the phone connects to."),
                              QStringLiteral("port"), QStringLiteral("5288"));
    QCommandLineOption gpioIgnition(QStringLiteral("gpio-ignition"), QStringLiteral("GPIO line of the ignition (ACC) signal."),
                                    QStringLiteral("line"));
    QCommandLineOption poweroff(QStringLiteral("poweroff"),
                                QStringLiteral("Shut the system down when the ignition stays off (systemctl poweroff)."));
    QCommandLineOption shutdownDelay(QStringLiteral("shutdown-delay"),
                                     QStringLiteral("Seconds to stay up with the ignition off (the car's electronics sleep after about a minute)."),
                                     QStringLiteral("seconds"), QStringLiteral("60"));
    QCommandLineOption shutdownCommand(QStringLiteral("shutdown-command"),
                                       QStringLiteral("Command instead of systemctl poweroff (for tests)."), QStringLiteral("command"));
    QCommandLineOption splash(QStringLiteral("splash"),
                              QStringLiteral("Logo shown while the system starts and when the ignition comes back on."),
                              QStringLiteral("image"));
    QCommandLineOption logo(QStringLiteral("logo"),
        QStringLiteral("Brand picture for the middle of the top bar (default: logo.png in the --splash folder)."),
        QStringLiteral("file"));
    parser.addOptions({ gpioIgnition, poweroff, shutdownDelay, shutdownCommand, splash, logo });
    parser.addOptions({ aaOption, aaSsid, aaPassword, aaIp, aaWifi, aaPort });
    parser.addOptions({ fullscreen, noSimulator, selftest, phoneOption, gpioChip, gpioReverse, gpioLights,
                        gpioActiveHigh, cameraOption, cameraMirror, dspUrl, noDsp, keypadPort,
                        radioOption, radioI2c, radioPatch, radioLut, radioClock });
    parser.process(app);

    // Car state and key input are created here so that the keypad link and the
    // CAN module can feed them later. QML must get these exact instances, so they
    // are registered as singleton instances (Qt 6.4 has no singleton factory).
    CarState car;
    KeyInput keys;
    keys.setSimulatorEnabled(!parser.isSet(noSimulator));
    app.installEventFilter(&keys);
    if (parser.isSet(keypadPort))
        new KeypadLink(parser.value(keypadPort), &keys, &app);
    // All C++ types for QML are registered here, by hand, so that the module's
    // own registration and these instances never get out of step.
    qmlRegisterUncreatableType<Rt3>("Rt3Ui", 1, 0, "Rt3", QStringLiteral("Rt3 only provides the Key enum"));
    qmlRegisterSingletonInstance("Rt3Ui", 1, 0, "Car", &car);
    qmlRegisterSingletonInstance("Rt3Ui", 1, 0, "KeyInput", &keys);

    // The phone: real Bluetooth when BlueZ is there, otherwise example data.
    const QString phoneKind = parser.value(phoneOption);
    std::unique_ptr<PhoneBackend> phone;
    if (phoneKind == QLatin1String("bluez") || (phoneKind == QLatin1String("auto") && BluezPhone::bluezPresent()))
        phone = std::make_unique<BluezPhone>();
    else
        phone = std::make_unique<MockPhone>();
    qInfo("phone: %s", qPrintable(phone->kind()));
    qmlRegisterSingletonInstance("Rt3Ui", 1, 0, "Phone", phone.get());
    Speech speech;
    qmlRegisterSingletonInstance("Rt3Ui", 1, 0, "Speech", &speech);
    DspControl dsp(parser.isSet(noDsp) ? QUrl() : QUrl(parser.value(dspUrl)));
    qmlRegisterSingletonInstance("Rt3Ui", 1, 0, "Dsp", &dsp);

    // FM radio: the TEF6686 module on I2C, or a simulated band for testing.
    std::unique_ptr<radio::LinuxI2c> i2c;
    std::unique_ptr<radio::Tuner> tuner;
    QString radioSettings;
    Radio::Timing radioTiming;
    if (parser.value(radioOption) == QLatin1String("tef6686")) {
        auto readFile = [](const QString &path) {
            QFile f(path);
            std::vector<uint8_t> data;
            if (!path.isEmpty() && f.open(QIODevice::ReadOnly)) {
                const QByteArray all = f.readAll();
                data.assign(all.begin(), all.end());
            } else if (!path.isEmpty()) {
                qWarning("radio: cannot read %s", qPrintable(path));
            }
            return data;
        };
        i2c = std::make_unique<radio::LinuxI2c>(parser.value(radioI2c).toStdString(), radio::Tef6686::kAddress);
        if (!i2c->isOpen())
            qWarning("radio: %s", i2c->error().c_str());
        radio::Tef6686::Config cfg;
        cfg.patch = readFile(parser.value(radioPatch));
        cfg.lut = readFile(parser.value(radioLut));
        cfg.clockHz = parser.value(radioClock).toUInt();
        tuner = std::make_unique<radio::Tef6686>(*i2c, cfg);
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
        QDir().mkpath(dir);
        radioSettings = dir + QStringLiteral("/radio.ini");
    } else {
        tuner = std::make_unique<radio::MockTuner>();
        radioTiming.settleMs = 2;       // the simulated band answers at once
        radioTiming.rdsWaitMs = 300;
    }
    Radio fmRadio(std::move(tuner), parser.value(radioOption) == QLatin1String("tef6686") ? QStringLiteral("tef6686") : QStringLiteral("simulated"),
                  radioSettings, radioTiming);
    qmlRegisterSingletonInstance("Rt3Ui", 1, 0, "Radio", &fmRadio);

    // Wireless Android Auto: brings the phone onto this system's Wi-Fi.
    AndroidAuto::Config aaConfig;
    aaConfig.enabled = parser.isSet(aaOption);
    aaConfig.ssid = parser.value(aaSsid);
    aaConfig.password = parser.value(aaPassword);
    aaConfig.ip = parser.value(aaIp);
    aaConfig.interface = parser.value(aaWifi);
    aaConfig.port = quint16(parser.value(aaPort).toUInt());
    if (aaConfig.enabled && aaConfig.password.isEmpty())
        qWarning("android auto: no --aa-password; the phone cannot join the Wi-Fi network");
    AndroidAuto androidAuto(aaConfig);
#ifdef RT3_HAVE_AASDK
    AaProjection aaProjection;
    if (aaConfig.enabled)
        androidAuto.setProjection(&aaProjection);
#endif
    qmlRegisterSingletonInstance("Rt3Ui", 1, 0, "AndroidAuto", &androidAuto);

    // Signals from the car on GPIO pins (reverse gear, lights), when configured.
    auto gpioSignal = [&](const QCommandLineOption &option, void (CarState::*set)(bool), const char *name) {
        if (!parser.isSet(option))
            return;
        auto *input = new GpioInput(parser.value(gpioChip), parser.value(option).toInt(),
                                    !parser.isSet(gpioActiveHigh), &app);
        QString error;
        if (!input->open(&error)) {
            qWarning("gpio %s: %s", name, qPrintable(error));
            return;
        }
        (car.*set)(input->active());
        QObject::connect(input, &GpioInput::changed, &car, set);
        qInfo("gpio %s: line %s, now %s", name, qPrintable(parser.value(option)), input->active() ? "on" : "off");
    };
    gpioSignal(gpioReverse, &CarState::setReverse, "reverse");
    gpioSignal(gpioLights, &CarState::setLights, "lights");
    gpioSignal(gpioIgnition, &CarState::setIgnition, "ignition");

    // Ignition off: dark screen and no sound at once, shutdown after the delay.
    QStringList shutdown;
    if (parser.isSet(shutdownCommand))
        shutdown = QProcess::splitCommand(parser.value(shutdownCommand));
    else if (parser.isSet(poweroff))
        shutdown = { QStringLiteral("systemctl"), QStringLiteral("poweroff") };
    Power power(&car, parser.value(shutdownDelay).toInt(), shutdown);
    qmlRegisterSingletonInstance("Rt3Ui", 1, 0, "Power", &power);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("startFullScreen"), parser.isSet(fullscreen));
    engine.rootContext()->setContextProperty(QStringLiteral("cameraName"), parser.value(cameraOption));
    engine.rootContext()->setContextProperty(QStringLiteral("cameraMirror"), parser.isSet(cameraMirror));
    // --splash: a picture (shown still) or a folder made by tools/splash_prep.py (animated)
    QUrl splashImage, splashDir;
    QVariantMap splashSpec;
    if (parser.isSet(splash)) {
        const QFileInfo info(parser.value(splash));
        QFile json(info.absoluteFilePath() + QStringLiteral("/splash.json"));
        if (info.isDir() && json.open(QIODevice::ReadOnly)) {
            splashSpec = QJsonDocument::fromJson(json.readAll()).object().toVariantMap();
            splashDir = QUrl::fromLocalFile(info.absoluteFilePath() + QLatin1Char('/'));
            splashImage = splashDir.resolved(QUrl(QStringLiteral("splash.png")));
        } else if (info.isFile()) {
            splashImage = QUrl::fromLocalFile(info.absoluteFilePath());
        } else {
            qWarning("--splash: %s is neither a picture nor a folder with splash.json", qPrintable(info.filePath()));
        }
    }
    engine.rootContext()->setContextProperty(QStringLiteral("splashImage"), splashImage);
    engine.rootContext()->setContextProperty(QStringLiteral("splashDir"), splashDir);
    engine.rootContext()->setContextProperty(QStringLiteral("splashSpec"), splashSpec);
    QUrl brandLogo;
    if (parser.isSet(logo))
        brandLogo = QUrl::fromLocalFile(QFileInfo(parser.value(logo)).absoluteFilePath());
    else if (!splashDir.isEmpty() && QFileInfo::exists(splashDir.toLocalFile() + QStringLiteral("logo.png")))
        brandLogo = splashDir.resolved(QUrl(QStringLiteral("logo.png")));
    engine.rootContext()->setContextProperty(QStringLiteral("brandLogo"), brandLogo);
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
