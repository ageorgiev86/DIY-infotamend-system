#include "androidauto.h"

#include "rt3.h"

#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>
#include <QFile>
#include <QSocketNotifier>
#include <QTcpServer>
#include <QTcpSocket>
#include <QVideoSink>

#include <cerrno>
#include <fcntl.h>
#include <unistd.h>

namespace {
const QString kProfilePath = QStringLiteral("/rt3ui/aaw");
}

// ================================================================ AawSession

AawSession::AawSession(int fd, const Network &net, QObject *parent)
    : QObject(parent), m_fd(fd), m_net(net)
{
    ::fcntl(m_fd, F_SETFL, ::fcntl(m_fd, F_GETFL) | O_NONBLOCK);
    m_notifier = new QSocketNotifier(qintptr(m_fd), QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &AawSession::onReadable);
    // the head unit speaks first: where the phone should connect
    send(aaw::startRequest(m_net.ip, m_net.port));
}

AawSession::~AawSession()
{
    if (m_fd >= 0)
        ::close(m_fd);
}

QString AawSession::statusText(int status)
{
    switch (status) {
    case -1: return QStringLiteral("телефонът не поддържа тази версия");
    case -2: return QStringLiteral("Wi-Fi каналът не е достъпен за телефона");
    case -3: return QStringLiteral("грешна парола на Wi-Fi мрежата");
    case -4: return QStringLiteral("Android Auto вече е пуснат");
    case -5: return QStringLiteral("Wi-Fi на системата е изключен");
    case -6: return QStringLiteral("Wi-Fi мрежата още не е пусната");
    case -7: return QStringLiteral("грешен адрес");
    case -8: return QStringLiteral("телефонът не поддържа канала на мрежата (може да иска 5 GHz)");
    case -9: return QStringLiteral("вижте телефона");
    case -10: return QStringLiteral("Wi-Fi на телефона е изключен");
    case -11: return QStringLiteral("телефонът не вижда Wi-Fi мрежата");
    default: return QStringLiteral("грешка %1").arg(status);
    }
}

void AawSession::send(const QByteArray &data)
{
    qsizetype done = 0;
    while (done < data.size()) {
        const ssize_t n = ::write(m_fd, data.constData() + done, size_t(data.size() - done));
        if (n < 0 && errno == EAGAIN)
            continue;
        if (n <= 0) {
            fail(QStringLiteral("Bluetooth връзката прекъсна"));
            return;
        }
        done += n;
    }
}

void AawSession::onReadable()
{
    char buf[512];
    const ssize_t n = ::read(m_fd, buf, sizeof buf);
    if (n == 0 || (n < 0 && errno != EAGAIN)) {
        m_notifier->setEnabled(false);
        if (!m_done)
            fail(QStringLiteral("телефонът прекъсна Bluetooth връзката"));
        return;
    }
    if (n < 0)
        return;
    for (const aaw::Message &m : m_reader.feed(QByteArray(buf, int(n))))
        handle(m);
}

void AawSession::handle(const aaw::Message &m)
{
    const aaw::Fields f = aaw::decode(m.payload);
    switch (m.id) {
    case aaw::WifiInfoRequest:
        send(aaw::infoResponse(m_net.ssid, m_net.password, m_net.bssid));
        emit progress(InfoSent);
        break;
    case aaw::WifiStartResponse: {
        const int status = f.number(3);
        if (status != 0)
            fail(statusText(status));
        else
            emit progress(PhoneJoining);
        break;
    }
    case aaw::WifiConnectionStatus: {
        const int status = f.number(1);
        if (status != 0) {
            fail(statusText(status) + (f.bytes.contains(2) ? QStringLiteral(" (%1)").arg(f.string(2)) : QString()));
        } else {
            m_done = true;
            emit progress(Joined);
            emit finished(true, QString());
        }
        break;
    }
    default:
        qInfo("android auto: message %u from the phone ignored", m.id);
        break;
    }
}

void AawSession::fail(const QString &error)
{
    if (m_done)
        return;
    m_done = true;
    emit finished(false, error);
}

// ================================================================ AawProfile

void AawProfile::NewConnection(const QDBusObjectPath &device, const QDBusUnixFileDescriptor &fd, const QVariantMap &)
{
    const int own = ::dup(fd.fileDescriptor());     // QDBusUnixFileDescriptor closes its copy
    if (own >= 0)
        emit connection(device.path(), own);
}

// ================================================================ AndroidAuto

AndroidAuto::AndroidAuto(const Config &config, QObject *parent)
    : QObject(parent), m_config(config), m_system(QDBusConnection::systemBus())
{
    if (!m_config.enabled)
        return;
    connect(&m_profile, &AawProfile::connection, this, &AndroidAuto::onBluetooth);

    m_server = new QTcpServer(this);
    connect(m_server, &QTcpServer::newConnection, this, &AndroidAuto::onTcp);
    if (!m_server->listen(QHostAddress::Any, m_config.port))
        qWarning("android auto: cannot listen on port %u: %s", m_config.port, qPrintable(m_server->errorString()));

    m_retry.setInterval(5000);
    connect(&m_retry, &QTimer::timeout, this, &AndroidAuto::registerProfile);
    registerProfile();
}

void AndroidAuto::setState(const QString &state, const QString &status)
{
    if (state == m_state && status == m_status)
        return;
    m_state = state;
    m_status = status;
    qInfo("android auto: %s%s%s", qPrintable(state), status.isEmpty() ? "" : ": ", qPrintable(status));
    emit changed();
}

void AndroidAuto::registerProfile()
{
    if (!m_system.isConnected()) {
        setState(QStringLiteral("error"), QStringLiteral("няма връзка със системната D-Bus шина"));
        return;
    }
    m_system.unregisterObject(kProfilePath);
    if (!m_system.registerObject(kProfilePath, &m_profile, QDBusConnection::ExportAllSlots)) {
        setState(QStringLiteral("error"), QStringLiteral("не може да се регистрира услугата"));
        return;
    }
    const QVariantMap options {
        { QStringLiteral("Name"), QStringLiteral("Android Auto Wireless") },
        { QStringLiteral("Role"), QStringLiteral("server") },
        { QStringLiteral("Channel"), QVariant::fromValue<quint16>(aaw::kRfcommChannel) },
        { QStringLiteral("AutoConnect"), true },
    };
    QDBusMessage call = QDBusMessage::createMethodCall(QStringLiteral("org.bluez"), QStringLiteral("/org/bluez"),
                                                       QStringLiteral("org.bluez.ProfileManager1"), QStringLiteral("RegisterProfile"));
    call << QVariant::fromValue(QDBusObjectPath(kProfilePath)) << QString::fromLatin1(aaw::kServiceUuid) << options;
    const QDBusMessage reply = m_system.call(call, QDBus::Block, 5000);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        setState(QStringLiteral("error"), QStringLiteral("Bluetooth (BlueZ) не отговаря: %1").arg(reply.errorMessage()));
        if (!m_retry.isActive())
            m_retry.start();        // BlueZ may still be starting
        return;
    }
    m_retry.stop();
    setState(QStringLiteral("waiting"), QString());
}

// The phone's name for the screen, asked without waiting.
void AndroidAuto::lookUpName(const QString &device)
{
    QDBusMessage call = QDBusMessage::createMethodCall(QStringLiteral("org.bluez"), device,
                                                       QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
    call << QStringLiteral("org.bluez.Device1") << QStringLiteral("Alias");
    auto *watch = new QDBusPendingCallWatcher(m_system.asyncCall(call, 5000), this);
    connect(watch, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        const QDBusPendingReply<QVariant> reply = *w;
        if (reply.isValid() && !reply.value().toString().isEmpty()) {
            m_phone = reply.value().toString();
            emit changed();
        }
        w->deleteLater();
    });
}

void AndroidAuto::onBluetooth(const QString &device, int fd)
{
    if (m_session)
        m_session->deleteLater();
    m_phone.clear();
    lookUpName(device);
    AawSession::Network net;
    net.ssid = m_config.ssid;
    net.password = m_config.password;
    net.ip = m_config.ip;
    net.port = m_config.port;
    QFile mac(QStringLiteral("/sys/class/net/%1/address").arg(m_config.interface));
    if (mac.open(QIODevice::ReadOnly))
        net.bssid = QString::fromLatin1(mac.readAll()).trimmed();
    if (net.bssid.isEmpty())
        qWarning("android auto: no MAC address for %s (Wi-Fi interface)", qPrintable(m_config.interface));

    m_session = new AawSession(fd, net, this);
    setState(QStringLiteral("handshake"), QString());
    connect(m_session, &AawSession::progress, this, [this](int step) {
        if (step == AawSession::PhoneJoining)
            setState(QStringLiteral("joining"), QString());
    });
    connect(m_session, &AawSession::finished, this, [this](bool ok, const QString &error) {
        if (!ok)
            setState(QStringLiteral("error"), error);
        // ok: the phone said it joined; "connected" comes when it opens the TCP port
        m_session->deleteLater();
    });
}

void AndroidAuto::onTcp()
{
    while (QTcpSocket *s = m_server->nextPendingConnection()) {
        if (m_mediaOff) {             // media switched off: no Android Auto now
            s->abort();
            s->deleteLater();
            continue;
        }
        if (m_projection) {
            // aasdk takes the connection over: its own copy of the socket, Qt lets go of its one
            const int fd = ::dup(int(s->socketDescriptor()));
            s->abort();
            s->deleteLater();
            setState(QStringLiteral("connected"), QString());
            if (fd < 0 || !m_projection->start(fd))
                setState(QStringLiteral("error"), QStringLiteral("Android Auto не тръгна (видео декодер)"));
            continue;
        }
        if (m_socket)
            m_socket->deleteLater();
        m_socket = s;
        connect(s, &QTcpSocket::disconnected, this, [this, s] {
            s->deleteLater();
            if (m_socket == s)
                setState(QStringLiteral("waiting"), QStringLiteral("телефонът се изключи от Wi-Fi"));
        });
        setState(QStringLiteral("connected"), QString());
    }
}

void AndroidAuto::setProjection(Projection *projection)
{
    m_projection = projection;
    connect(projection, &Projection::projecting, this, [this] { setState(QStringLiteral("projecting"), QString()); });
    connect(projection, &Projection::ended, this, [this](const QString &reason) {
        setState(QStringLiteral("waiting"), reason);
    });
    if (m_videoSink)
        projection->setVideoSink(qobject_cast<QVideoSink *>(m_videoSink));
    projection->setNight(m_night);
}

void AndroidAuto::setVideoSink(QObject *sink)
{
    if (sink == m_videoSink)
        return;
    m_videoSink = sink;
    if (m_projection)
        m_projection->setVideoSink(qobject_cast<QVideoSink *>(sink));
    emit videoSinkChanged();
}

void AndroidAuto::setNight(bool night)
{
    if (night == m_night)
        return;
    m_night = night;
    if (m_projection)
        m_projection->setNight(night);
    emit nightChanged();
}

void AndroidAuto::setMediaOff(bool off)
{
    if (off == m_mediaOff)
        return;
    m_mediaOff = off;
    // media off (VOL held): Android Auto stops completely and is not let back
    // in until the media is switched on again; the car's screens stay
    if (m_config.enabled) {
        if (off) {
            if (m_projection)
                m_projection->stop();
            if (m_socket)
                m_socket->abort();
            setState(QStringLiteral("paused"), QStringLiteral("медията е изключена"));
        } else {
            setState(QStringLiteral("waiting"), QString());
        }
    }
    emit mediaOffChanged();
}

// The RT3 front panel on the phone's screen: arrows and OK as a D-pad, the
// centre knob as Android Auto's rotary controller, ESC = back, holding OK =
// Google Assistant. MENU, TEL, VOL and the rest keep their usual jobs.
bool AndroidAuto::handleKey(int key, bool isLong)
{
    if (!m_projection || m_state != QLatin1String("projecting"))
        return false;
    auto tap = [this](uint32_t code) {
        m_projection->key(code, true);
        m_projection->key(code, false);
    };
    switch (key) {
    case Rt3::RotL: m_projection->rotate(-1); return true;
    case Rt3::RotR: m_projection->rotate(1); return true;
    case Rt3::Up: tap(19); return true;
    case Rt3::Down: tap(20); return true;
    case Rt3::Left: tap(21); return true;
    case Rt3::Right: tap(22); return true;
    case Rt3::Ok: tap(isLong ? 84 : 23); return true;      // hold: voice assistant
    case Rt3::Esc: tap(4); return true;
    case Rt3::Next: tap(87); return true;
    case Rt3::Prev: tap(88); return true;
    default: return false;
    }
}
