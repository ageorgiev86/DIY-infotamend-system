#pragma once

#include "aawprotocol.h"

#include <QDBusConnection>
#include <QDBusObjectPath>
#include <QDBusUnixFileDescriptor>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantMap>

class QSocketNotifier;
class QVideoSink;
class QTcpServer;
class QTcpSocket;

// One Bluetooth start-up exchange with a phone, on the RFCOMM socket BlueZ
// hands over. Tells the phone where to connect and which Wi-Fi to join.
class AawSession : public QObject
{
    Q_OBJECT
public:
    struct Network {
        QString ssid;
        QString password;
        QString bssid;
        QString ip;
        quint16 port = aaw::kTcpPort;
    };
    enum Step { InfoSent, PhoneJoining, Joined };

    AawSession(int fd, const Network &net, QObject *parent = nullptr);     // takes the fd
    ~AawSession() override;

    static QString statusText(int status);

signals:
    void progress(int step);
    void finished(bool ok, const QString &error);

private:
    void onReadable();
    void handle(const aaw::Message &m);
    void send(const QByteArray &data);
    void fail(const QString &error);

    int m_fd;
    Network m_net;
    QSocketNotifier *m_notifier = nullptr;
    aaw::FrameReader m_reader;
    bool m_done = false;
};

// BlueZ calls this object when a phone opens the wireless Android Auto service.
class AawProfile : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Profile1")
public:
    using QObject::QObject;
signals:
    void connection(const QString &device, int fd);
public slots:
    void Release() {}
    void NewConnection(const QDBusObjectPath &device, const QDBusUnixFileDescriptor &fd, const QVariantMap &properties);
    void RequestDisconnection(const QDBusObjectPath &) {}
};

// The Android Auto session itself (picture, sound, controls): AaProjection,
// built when aasdk is available. AndroidAuto hands it the phone's connection.
class Projection : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    virtual bool start(int fd) = 0;            // takes the connected socket
    virtual void stop() = 0;
    virtual bool active() const = 0;
    virtual void setVideoSink(QVideoSink *sink) = 0;
    virtual void key(uint32_t androidKeyCode, bool down) = 0;
    virtual void rotate(int delta) = 0;
    virtual void setNight(bool night) = 0;
signals:
    void projecting();                         // the phone's picture is coming
    void ended(const QString &reason);
};

// Wireless Android Auto for the screens (QML singleton "AndroidAuto"):
// the Bluetooth service, the start-up exchange, the Wi-Fi TCP port and, with
// a Projection, the phone's Android Auto on the NAV screen.
class AndroidAuto : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled CONSTANT)
    Q_PROPERTY(QString state READ state NOTIFY changed)      // off, waiting, handshake, joining, connected, projecting, paused, error
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString phone READ phone NOTIFY changed)
    Q_PROPERTY(QString ssid READ ssid CONSTANT)
    Q_PROPERTY(bool projection READ projection CONSTANT)    // aasdk built in
    Q_PROPERTY(QObject *videoSink READ videoSink WRITE setVideoSink NOTIFY videoSinkChanged)
    Q_PROPERTY(bool night READ night WRITE setNight NOTIFY nightChanged)
    Q_PROPERTY(bool mediaOff READ mediaOff WRITE setMediaOff NOTIFY mediaOffChanged)

public:
    struct Config {
        bool enabled = false;
        QString ssid;
        QString password;
        QString ip = QStringLiteral("10.0.0.1");
        quint16 port = aaw::kTcpPort;
        QString interface = QStringLiteral("wlan0");     // its MAC address is the BSSID
    };

    explicit AndroidAuto(const Config &config, QObject *parent = nullptr);

    bool enabled() const { return m_config.enabled; }
    QString state() const { return m_state; }
    QString status() const { return m_status; }
    QString phone() const { return m_phone; }
    QString ssid() const { return m_config.ssid; }
    bool projection() const { return m_projection != nullptr; }
    void setProjection(Projection *projection);
    QObject *videoSink() const { return m_videoSink; }
    void setVideoSink(QObject *sink);
    bool night() const { return m_night; }
    void setNight(bool night);
    bool mediaOff() const { return m_mediaOff; }
    void setMediaOff(bool off);

    // RT3 keys while the phone's screen is shown; false = not used here
    Q_INVOKABLE bool handleKey(int key, bool isLong);

signals:
    void changed();
    void videoSinkChanged();
    void nightChanged();
    void mediaOffChanged();

private:
    void registerProfile();
    void onBluetooth(const QString &device, int fd);
    void onTcp();
    void setState(const QString &state, const QString &status);
    void lookUpName(const QString &device);

    Config m_config;
    QDBusConnection m_system;
    AawProfile m_profile;
    QTimer m_retry;
    QTcpServer *m_server = nullptr;
    QPointer<QTcpSocket> m_socket;
    QPointer<AawSession> m_session;
    QString m_state = QStringLiteral("off");
    QString m_status;
    QString m_phone;
    Projection *m_projection = nullptr;
    QPointer<QObject> m_videoSink;
    bool m_night = false;
    bool m_mediaOff = false;
};
