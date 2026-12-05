#include "bluezphone.h"

#include "btagent.h"
#include "dbustypes.h"
#include "vcard.h"

#include <QDBusConnectionInterface>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTemporaryFile>

#include <algorithm>

namespace {

const QString kBluez = QStringLiteral("org.bluez");
const QString kOfono = QStringLiteral("org.ofono");
const QString kObex = QStringLiteral("org.bluez.obex");
const QString kProps = QStringLiteral("org.freedesktop.DBus.Properties");
const QString kAgentPath = QStringLiteral("/rt3ui/agent");

QDateTime parseMapTime(const QString &s)
{
    // "20261106T142100" optionally followed by "+0200" or "Z"
    return QDateTime::fromString(s.left(15), QStringLiteral("yyyyMMdd'T'HHmmss"));
}

int envInt(const char *name, int fallback)
{
    bool ok = false;
    const int v = qEnvironmentVariableIntValue(name, &ok);
    return ok ? v : fallback;
}

} // namespace

bool BluezPhone::bluezPresent()
{
    QDBusConnectionInterface *bus = QDBusConnection::systemBus().interface();
    return bus && bus->isServiceRegistered(kBluez).value();
}

BluezPhone::BluezPhone(QObject *parent)
    : PhoneBackend(parent)
    , m_system(QDBusConnection::systemBus())
    , m_session(QDBusConnection::sessionBus())
    , m_agent(new BtAgent(this))
{
    registerDBusTypes();

    m_bluezTimer.setSingleShot(true);
    m_bluezTimer.setInterval(150);
    connect(&m_bluezTimer, &QTimer::timeout, this, &BluezPhone::refreshBluez);
    m_ofonoTimer.setSingleShot(true);
    m_ofonoTimer.setInterval(100);
    connect(&m_ofonoTimer, &QTimer::timeout, this, &BluezPhone::refreshOfono);
    m_mapPoll.setInterval(envInt("RT3_MAP_POLL_MS", 60000));
    connect(&m_mapPoll, &QTimer::timeout, this, [this] { loadMessages(false); });
    m_pairingTimer.setSingleShot(true);
    m_pairingTimer.setInterval(120000);
    connect(&m_pairingTimer, &QTimer::timeout, this, [this] { setPairing(false); });

    // Any change in BlueZ or oFono triggers a fresh read of their state.
    m_system.connect(kBluez, QStringLiteral("/"), QStringLiteral("org.freedesktop.DBus.ObjectManager"),
                     QStringLiteral("InterfacesAdded"), this, SLOT(onBluezChanged()));
    m_system.connect(kBluez, QStringLiteral("/"), QStringLiteral("org.freedesktop.DBus.ObjectManager"),
                     QStringLiteral("InterfacesRemoved"), this, SLOT(onBluezChanged()));
    m_system.connect(kBluez, QString(), kProps, QStringLiteral("PropertiesChanged"), this, SLOT(onBluezChanged()));
    for (const char *iface : { "org.ofono.Manager", "org.ofono.VoiceCallManager" }) {
        for (const char *sig : { "ModemAdded", "ModemRemoved", "CallAdded", "CallRemoved" })
            m_system.connect(kOfono, QString(), QLatin1String(iface), QLatin1String(sig), this, SLOT(onOfonoChanged()));
    }
    m_system.connect(kOfono, QString(), QStringLiteral("org.ofono.VoiceCall"), QStringLiteral("PropertyChanged"),
                     this, SLOT(onOfonoChanged()));
    m_system.connect(kOfono, QString(), QStringLiteral("org.ofono.Modem"), QStringLiteral("PropertyChanged"),
                     this, SLOT(onOfonoChanged()));

    // No code to compare: the agent says it has no screen or keys ("NoInputNoOutput"),
    // so the phone only asks "pair?". Only while pairing mode is on (2 minutes).
    connect(m_agent, &BtAgent::paired, this, [this](const QString &device) {
        // trust the new phone so it reconnects without asking next time
        setDBusProperty(m_system, kBluez, device, QStringLiteral("org.bluez.Device1"), QStringLiteral("Trusted"), true);
    });
    registerAgent();

    setConnection(bluezPresent(), false, {}, -1);
    refreshBluez();
    refreshOfono();
}

// ---------------------------------------------------------------- helpers

void BluezPhone::callAsync(const QDBusConnection &bus, const QString &service, const QString &path,
                           const QString &interface, const QString &method, const QVariantList &args,
                           ReplyFn ok, ErrorFn fail)
{
    QDBusMessage msg = QDBusMessage::createMethodCall(service, path, interface, method);
    msg.setArguments(args);
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg, 30000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [ok = std::move(ok), fail = std::move(fail), method](QDBusPendingCallWatcher *w) {
        const QDBusMessage reply = w->reply();
        w->deleteLater();
        if (reply.type() == QDBusMessage::ErrorMessage) {
            if (fail)
                fail(QDBusError(reply));
            else
                qWarning("Bluetooth: %s failed: %s", qPrintable(method), qPrintable(reply.errorMessage()));
            return;
        }
        if (ok)
            ok(reply);
    });
}

void BluezPhone::setDBusProperty(const QDBusConnection &bus, const QString &service, const QString &path,
                             const QString &interface, const QString &name, const QVariant &value)
{
    callAsync(bus, service, path, kProps, QStringLiteral("Set"),
              { interface, name, QVariant::fromValue(QDBusVariant(value)) });
}

void BluezPhone::registerAgent()
{
    if (!m_system.registerObject(kAgentPath, m_agent, QDBusConnection::ExportAllSlots)) {
        qWarning("Bluetooth: cannot register the pairing agent");
        return;
    }
    const QVariant path = QVariant::fromValue(QDBusObjectPath(kAgentPath));
    callAsync(m_system, kBluez, QStringLiteral("/org/bluez"), QStringLiteral("org.bluez.AgentManager1"),
              QStringLiteral("RegisterAgent"), { path, QStringLiteral("NoInputNoOutput") },
              [this, path](const QDBusMessage &) {
        callAsync(m_system, kBluez, QStringLiteral("/org/bluez"), QStringLiteral("org.bluez.AgentManager1"),
                  QStringLiteral("RequestDefaultAgent"), { path },
                  [](const QDBusMessage &) { qInfo("Bluetooth: pairing agent ready (no code)"); });
    });
}

// ---------------------------------------------------------------- BlueZ

void BluezPhone::onBluezChanged()
{
    m_bluezTimer.start();
}

void BluezPhone::refreshBluez()
{
    callAsync(m_system, kBluez, QStringLiteral("/"), QStringLiteral("org.freedesktop.DBus.ObjectManager"),
              QStringLiteral("GetManagedObjects"), {}, [this](const QDBusMessage &reply) {
        const ManagedObjects objects = firstArg<ManagedObjects>(reply.arguments());

        QString adapter, device, address, alias, player;
        int battery = -1;
        bool trusted = true;
        int paired = 0;
        for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
            const QString path = it.key().path();
            if (adapter.isEmpty() && it.value().contains(QStringLiteral("org.bluez.Adapter1")))
                adapter = path;
            const QVariantMap dev = it.value().value(QStringLiteral("org.bluez.Device1"));
            if (dev.value(QStringLiteral("Paired")).toBool())
                ++paired;
            if (device.isEmpty() && dev.value(QStringLiteral("Connected")).toBool()) {
                device = path;
                address = dev.value(QStringLiteral("Address")).toString();
                alias = dev.value(QStringLiteral("Alias")).toString();
                trusted = dev.value(QStringLiteral("Trusted")).toBool();
            }
        }
        if (!device.isEmpty()) {
            const InterfaceMap dev = objects.value(QDBusObjectPath(device));
            if (dev.contains(QStringLiteral("org.bluez.Battery1")))
                battery = dev.value(QStringLiteral("org.bluez.Battery1")).value(QStringLiteral("Percentage")).toInt();
            for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
                if (it.key().path().startsWith(device + QLatin1Char('/'))
                    && it.value().contains(QStringLiteral("org.bluez.MediaPlayer1"))) {
                    player = it.key().path();
                    break;
                }
            }
            if (!trusted)
                setDBusProperty(m_system, kBluez, device, QStringLiteral("org.bluez.Device1"), QStringLiteral("Trusted"), true);
        }

        m_adapter = adapter;
        m_player = player;

        // No phone paired yet: stay visible on our own until the first one pairs,
        // so nobody has to know about holding OK. Afterwards only on request.
        if (!adapter.isEmpty() && paired == 0 && !pairing()) {
            m_autoVisible = true;
            setPairing(true);
            m_pairingTimer.stop();
        } else if (m_autoVisible && paired > 0) {
            m_autoVisible = false;
            if (pairing())
                setPairing(false);
        }
        const bool newPhone = device != m_device;
        m_device = device;
        m_address = address;
        setConnection(!adapter.isEmpty(), !device.isEmpty(), alias, battery);
        if (adapter.isEmpty())
            setStatus(QStringLiteral("Няма Bluetooth адаптер"));
        else if (!pairing())
            setStatus(device.isEmpty() ? QStringLiteral("Няма свързан телефон") : QString());

        if (player.isEmpty()) {
            setMedia(false, {}, {}, {}, 0, 0, false);
        } else {
            const QVariantMap p = objects.value(QDBusObjectPath(player)).value(QStringLiteral("org.bluez.MediaPlayer1"));
            const QVariantMap track = unwrapMap(p.value(QStringLiteral("Track")));
            setMedia(true, track.value(QStringLiteral("Title")).toString(), track.value(QStringLiteral("Artist")).toString(),
                     track.value(QStringLiteral("Album")).toString(), track.value(QStringLiteral("Duration")).toLongLong(),
                     p.value(QStringLiteral("Position")).toLongLong(),
                     p.value(QStringLiteral("Status")).toString() == QLatin1String("playing"));
        }

        if (newPhone) {
            m_mapPoll.stop();
            m_mapSession.clear();
            m_seenMessages.clear();
            m_unreadPaths.clear();
            setContacts({});
            setRecent({});
            setConversations({});
            if (!m_device.isEmpty()) {
                // give the phone time to bring up all its profiles first
                QTimer::singleShot(envInt("RT3_OBEX_DELAY_MS", 3000), this, [this] { loadPhonebook(); });
                refreshOfono();
            }
        }
    }, [this](const QDBusError &e) {
        setConnection(false, false, {}, -1);
        setStatus(QStringLiteral("Bluetooth не работи: ") + e.message());
    });
}

void BluezPhone::playerCall(const QString &method)
{
    if (m_player.isEmpty())
        return;
    callAsync(m_system, kBluez, m_player, QStringLiteral("org.bluez.MediaPlayer1"), method, {});
}

void BluezPhone::setPairing(bool on)
{
    qInfo("Bluetooth: pairing mode %s (adapter %s)", on ? "on" : "off", m_adapter.isEmpty() ? "none" : qPrintable(m_adapter));
    if (m_adapter.isEmpty())
        return;
    m_agent->setAccepting(on);
    const QString adapterIface = QStringLiteral("org.bluez.Adapter1");
    if (on) {
        // a fresh system can have the adapter switched off: nothing would find it
        setDBusProperty(m_system, kBluez, m_adapter, adapterIface, QStringLiteral("Powered"), true);
        setDBusProperty(m_system, kBluez, m_adapter, adapterIface, QStringLiteral("DiscoverableTimeout"), m_autoVisible ? 0u : 120u);   // 0: no limit
    }
    setDBusProperty(m_system, kBluez, m_adapter, adapterIface, QStringLiteral("Pairable"), on);
    setDBusProperty(m_system, kBluez, m_adapter, adapterIface, QStringLiteral("Discoverable"), on);
    setPairingState(on);
    setStatus(on ? (m_autoVisible ? QStringLiteral("Видим за телефони, докато сдвоите първия")
                                   : QStringLiteral("Видим за нови телефони 2 минути"))
                 : QString());
    if (on)
        m_pairingTimer.start();
    else
        m_pairingTimer.stop();
}

// ---------------------------------------------------------------- oFono (calls)

void BluezPhone::onOfonoChanged()
{
    m_ofonoTimer.start();
}

void BluezPhone::refreshOfono()
{
    callAsync(m_system, kOfono, QStringLiteral("/"), QStringLiteral("org.ofono.Manager"), QStringLiteral("GetModems"), {},
              [this](const QDBusMessage &reply) {
        const PathPropsList modems = firstArg<PathPropsList>(reply.arguments());
        QString modem;
        for (const PathProps &m : modems) {
            if (m.props.value(QStringLiteral("Type")).toString() != QLatin1String("hfp"))
                continue;
            // the hands-free modem of the connected phone has its address as serial
            const QString serial = m.props.value(QStringLiteral("Serial")).toString();
            if (modem.isEmpty() || serial.compare(m_address, Qt::CaseInsensitive) == 0)
                modem = m.path.path();
        }
        m_modem = modem;
        if (modem.isEmpty()) {
            setCall({}, {}, {});
            return;
        }
        callAsync(m_system, kOfono, modem, QStringLiteral("org.ofono.VoiceCallManager"), QStringLiteral("GetCalls"), {},
                  [this](const QDBusMessage &reply) {
            const PathPropsList calls = firstArg<PathPropsList>(reply.arguments());
            // the call that matters most for the screen
            static const QStringList priority = { QStringLiteral("incoming"), QStringLiteral("waiting"),
                                                  QStringLiteral("active"), QStringLiteral("alerting"),
                                                  QStringLiteral("dialing"), QStringLiteral("held") };
            const PathProps *best = nullptr;
            int bestRank = priority.size();
            for (const PathProps &c : calls) {
                const int rank = priority.indexOf(c.props.value(QStringLiteral("State")).toString());
                if (rank >= 0 && rank < bestRank) {
                    best = &c;
                    bestRank = rank;
                }
            }
            if (!best) {
                setCall({}, {}, {});
                return;
            }
            QString state = best->props.value(QStringLiteral("State")).toString();
            if (state == QLatin1String("waiting"))
                state = QStringLiteral("incoming");
            const QString number = best->props.value(QStringLiteral("LineIdentification")).toString();
            QString name = best->props.value(QStringLiteral("Name")).toString();
            if (name.isEmpty())
                name = nameFor(number);
            if (name.isEmpty())
                name = QStringLiteral("Непознат номер");
            m_callPath = best->path.path();
            setCall(state, name, number);
        });
    }, [this](const QDBusError &) {
        m_modem.clear();
        if (connected())
            setStatus(QStringLiteral("Обажданията искат oFono"));
    });
}

void BluezPhone::dial(const QString &number)
{
    if (m_modem.isEmpty() || number.isEmpty()) {
        emit notify(QStringLiteral("Телефон"), QStringLiteral("няма връзка за обаждания"));
        return;
    }
    callAsync(m_system, kOfono, m_modem, QStringLiteral("org.ofono.VoiceCallManager"), QStringLiteral("Dial"),
              { number, QStringLiteral("default") }, {},
              [this](const QDBusError &e) { emit notify(QStringLiteral("Обаждането не тръгна"), e.message()); });
}

void BluezPhone::answer()
{
    const QString call = m_callPath;
    if (callState() == QLatin1String("incoming") && !call.isEmpty())
        callAsync(m_system, kOfono, call, QStringLiteral("org.ofono.VoiceCall"), QStringLiteral("Answer"), {});
}

void BluezPhone::hangup()
{
    const QString call = m_callPath;
    if (callState() == QLatin1String("incoming") && !call.isEmpty())
        callAsync(m_system, kOfono, call, QStringLiteral("org.ofono.VoiceCall"), QStringLiteral("Hangup"), {});
    else if (!m_modem.isEmpty())
        callAsync(m_system, kOfono, m_modem, QStringLiteral("org.ofono.VoiceCallManager"), QStringLiteral("HangupAll"), {});
}

// ---------------------------------------------------------------- OBEX (contacts, history, SMS)

void BluezPhone::obexFailed(const QString &what, const QDBusError &error)
{
    qWarning("Bluetooth: %s: %s", qPrintable(what), qPrintable(error.message()));
}

void BluezPhone::waitForTransfer(const QString &transfer, const QString &file, int attempts,
                                 std::function<void(bool)> done)
{
    // obexd removes a transfer object when it is finished, so "object gone and
    // file written" also means complete.
    callAsync(m_session, kObex, transfer, kProps, QStringLiteral("Get"),
              { QStringLiteral("org.bluez.obex.Transfer1"), QStringLiteral("Status") },
              [=, this](const QDBusMessage &reply) {
        const QString status = reply.arguments().value(0).value<QDBusVariant>().variant().toString();
        if (status == QLatin1String("complete"))
            return done(true);
        if (status == QLatin1String("error") || attempts <= 0)
            return done(false);
        QTimer::singleShot(250, this, [=, this] { waitForTransfer(transfer, file, attempts - 1, done); });
    }, [=](const QDBusError &) {
        if (file.isEmpty())
            return done(true);              // upload: the object is gone once it is sent
        const QFileInfo info(file);
        done(info.exists() && info.size() > 0);
    });
}

void BluezPhone::pullToFile(const QString &session, const QString &folder,
                            std::function<void(const QByteArray &)> done)
{
    const QString pb = QStringLiteral("org.bluez.obex.PhonebookAccess1");
    callAsync(m_session, kObex, session, pb, QStringLiteral("Select"), { QStringLiteral("int"), folder },
              [=, this](const QDBusMessage &) {
        callAsync(m_session, kObex, session, pb, QStringLiteral("PullAll"), { QString(), QVariantMap() },
                  [=, this](const QDBusMessage &reply) {
            const QString transfer = reply.arguments().value(0).value<QDBusObjectPath>().path();
            const QString file = unwrapMap(reply.arguments().value(1)).value(QStringLiteral("Filename")).toString();
            waitForTransfer(transfer, file, 120, [=](bool ok) {
                QByteArray data;
                QFile f(file);
                if (ok && f.open(QIODevice::ReadOnly))
                    data = f.readAll();
                f.remove();
                done(data);
            });
        }, [=, this](const QDBusError &e) { obexFailed(QStringLiteral("PullAll ") + folder, e); done({}); });
    }, [=, this](const QDBusError &e) { obexFailed(QStringLiteral("Select ") + folder, e); done({}); });
}

void BluezPhone::loadPhonebook()
{
    if (m_address.isEmpty())
        return;
    const QString client = QStringLiteral("org.bluez.obex.Client1");
    callAsync(m_session, kObex, QStringLiteral("/org/bluez/obex"), client, QStringLiteral("CreateSession"),
              { m_address, QVariantMap{ { QStringLiteral("Target"), QStringLiteral("PBAP") } } },
              [this, client](const QDBusMessage &reply) {
        const QString session = reply.arguments().value(0).value<QDBusObjectPath>().path();
        pullToFile(session, QStringLiteral("pb"), [this, session, client](const QByteArray &data) {
            QVariantList contacts;
            for (const Vcard::Entry &e : Vcard::parse(data)) {
                if (!e.number.isEmpty() && !e.name.isEmpty())
                    contacts.append(QVariantMap{ { QStringLiteral("name"), e.name }, { QStringLiteral("number"), e.number } });
            }
            std::sort(contacts.begin(), contacts.end(), [](const QVariant &a, const QVariant &b) {
                return a.toMap().value(QStringLiteral("name")).toString().localeAwareCompare(
                           b.toMap().value(QStringLiteral("name")).toString()) < 0;
            });
            setContacts(contacts);

            pullToFile(session, QStringLiteral("cch"), [this, session, client](const QByteArray &data) {
                QVariantList recent;
                for (const Vcard::Entry &e : Vcard::parse(data)) {
                    const QString kind = e.callType == QLatin1String("MISSED") ? QStringLiteral("missed")
                                       : e.callType == QLatin1String("DIALED") ? QStringLiteral("out")
                                                                               : QStringLiteral("in");
                    recent.append(QVariantMap{
                        { QStringLiteral("name"), e.name.isEmpty() ? nameFor(e.number) : e.name },
                        { QStringLiteral("number"), e.number },
                        { QStringLiteral("kind"), kind },
                        { QStringLiteral("time"), formatTime(e.callTime) } });
                    if (recent.size() >= 30)
                        break;
                }
                setRecent(recent);
                callAsync(m_session, kObex, QStringLiteral("/org/bluez/obex"), client, QStringLiteral("RemoveSession"),
                          { QVariant::fromValue(QDBusObjectPath(session)) });
                loadMessages(true);
            });
        });
    }, [this](const QDBusError &e) {
        obexFailed(QStringLiteral("phonebook session"), e);
        loadMessages(true);
    });
}

void BluezPhone::loadMessages(bool initial)
{
    if (m_address.isEmpty())
        return;
    const QString map = QStringLiteral("org.bluez.obex.MessageAccess1");
    const QVariantMap filter{ { QStringLiteral("MaxCount"), QVariant::fromValue(quint16(50)) },
                              { QStringLiteral("SubjectLength"), QVariant::fromValue(uchar(255)) } };

    auto list = [=, this](const QString &session) {
        callAsync(m_session, kObex, session, map, QStringLiteral("ListMessages"), { QStringLiteral("inbox"), filter },
                  [=, this](const QDBusMessage &reply) {
            const ObjectMap inbox = firstArg<ObjectMap>(reply.arguments());
            if (!initial) {
                // only messages that were not there before
                QList<std::pair<QDateTime, QString>> fresh;
                for (auto it = inbox.cbegin(); it != inbox.cend(); ++it) {
                    if (m_seenMessages.contains(it.key().path()))
                        continue;
                    m_seenMessages.insert(it.key().path());
                    fresh.append({ parseMapTime(it.value().value(QStringLiteral("Timestamp")).toString()), it.key().path() });
                }
                std::sort(fresh.begin(), fresh.end());
                for (const auto &f : fresh) {
                    const QVariantMap m = inbox.value(QDBusObjectPath(f.second));
                    const QString number = m.value(QStringLiteral("SenderAddress")).toString();
                    m_unreadPaths[Vcard::numberKey(number)].append(f.second);
                    addMessage(number, m.value(QStringLiteral("Sender")).toString(),
                               m.value(QStringLiteral("Subject")).toString(), false, f.first);
                }
                return;
            }
            callAsync(m_session, kObex, session, map, QStringLiteral("ListMessages"), { QStringLiteral("sent"), filter },
                      [=, this](const QDBusMessage &reply) {
                const ObjectMap sent = firstArg<ObjectMap>(reply.arguments());
                // Build every conversation at once, oldest message first inside each.
                struct Msg { QDateTime time; QString number, name, text, path; bool me, read; };
                QList<Msg> all;
                for (auto it = inbox.cbegin(); it != inbox.cend(); ++it) {
                    const QVariantMap m = it.value();
                    m_seenMessages.insert(it.key().path());
                    all.append({ parseMapTime(m.value(QStringLiteral("Timestamp")).toString()),
                                 m.value(QStringLiteral("SenderAddress")).toString(), m.value(QStringLiteral("Sender")).toString(),
                                 m.value(QStringLiteral("Subject")).toString(), it.key().path(), false,
                                 m.value(QStringLiteral("Read")).toBool() });
                }
                for (auto it = sent.cbegin(); it != sent.cend(); ++it) {
                    const QVariantMap m = it.value();
                    all.append({ parseMapTime(m.value(QStringLiteral("Timestamp")).toString()),
                                 m.value(QStringLiteral("RecipientAddress")).toString(), m.value(QStringLiteral("Recipient")).toString(),
                                 m.value(QStringLiteral("Subject")).toString(), it.key().path(), true, true });
                }
                std::sort(all.begin(), all.end(), [](const Msg &a, const Msg &b) { return a.time < b.time; });

                QList<QVariantMap> convs;           // newest conversation first
                m_unreadPaths.clear();
                for (const Msg &m : all) {
                    const QString key = Vcard::numberKey(m.number);
                    int idx = -1;
                    for (int i = 0; i < convs.size(); ++i)
                        if (Vcard::numberKey(convs.at(i).value(QStringLiteral("number")).toString()) == key) { idx = i; break; }
                    QVariantMap c = idx >= 0 ? convs.takeAt(idx) : QVariantMap{
                        { QStringLiteral("number"), m.number },
                        { QStringLiteral("name"), (!m.me && !m.name.isEmpty()) ? m.name : nameFor(m.number) },
                        { QStringLiteral("unread"), false } };
                    QVariantList msgs = c.value(QStringLiteral("messages")).toList();
                    msgs.append(QVariantMap{ { QStringLiteral("text"), m.text }, { QStringLiteral("me"), m.me },
                                             { QStringLiteral("time"), formatTime(m.time) } });
                    c[QStringLiteral("messages")] = msgs;
                    if (!m.read) {
                        c[QStringLiteral("unread")] = true;
                        m_unreadPaths[key].append(m.path);
                    }
                    convs.prepend(c);
                }
                QVariantList out;
                for (const QVariantMap &c : convs)
                    out.append(c);
                setConversations(out);
                m_mapPoll.start();
            }, [=, this](const QDBusError &e) { obexFailed(QStringLiteral("ListMessages sent"), e); });
        }, [=, this](const QDBusError &e) {
            obexFailed(QStringLiteral("ListMessages inbox"), e);
            m_mapSession.clear();          // reconnect on the next poll
        });
    };

    if (!m_mapSession.isEmpty())
        return list(m_mapSession);

    callAsync(m_session, kObex, QStringLiteral("/org/bluez/obex"), QStringLiteral("org.bluez.obex.Client1"),
              QStringLiteral("CreateSession"),
              { m_address, QVariantMap{ { QStringLiteral("Target"), QStringLiteral("MAP") } } },
              [=, this](const QDBusMessage &reply) {
        const QString session = reply.arguments().value(0).value<QDBusObjectPath>().path();
        callAsync(m_session, kObex, session, map, QStringLiteral("SetFolder"), { QStringLiteral("telecom/msg") },
                  [=, this](const QDBusMessage &) {
            m_mapSession = session;
            list(session);
        }, [=, this](const QDBusError &e) { obexFailed(QStringLiteral("SetFolder"), e); });
    }, [=, this](const QDBusError &e) {
        obexFailed(QStringLiteral("message session"), e);
        if (initial)
            m_mapPoll.start();             // try again later
    });
}

void BluezPhone::sendMessage(int conversation, const QString &text)
{
    const QVariantList list = conversations();
    if (conversation < 0 || conversation >= list.size() || text.isEmpty())
        return;
    const QVariantMap c = list.at(conversation).toMap();
    const QString number = c.value(QStringLiteral("number")).toString();
    const QString name = c.value(QStringLiteral("name")).toString();
    if (m_mapSession.isEmpty()) {
        emit notify(QStringLiteral("SMS не е изпратен"), QStringLiteral("няма връзка за съобщения"));
        return;
    }

    QTemporaryFile file(QDir::tempPath() + QStringLiteral("/rt3ui-XXXXXX.bmsg"));
    file.setAutoRemove(false);
    if (!file.open()) {
        emit notify(QStringLiteral("SMS не е изпратен"), QStringLiteral("не може да се запише временен файл"));
        return;
    }
    file.write(Vcard::buildSms(number, text));
    const QString path = file.fileName();
    file.close();

    callAsync(m_session, kObex, m_mapSession, QStringLiteral("org.bluez.obex.MessageAccess1"), QStringLiteral("PushMessage"),
              { path, QStringLiteral("outbox"), QVariantMap() },
              [=, this](const QDBusMessage &reply) {
        const QString transfer = reply.arguments().value(0).value<QDBusObjectPath>().path();
        // the file is ours here; it only needs to exist until the transfer ends
        waitForTransfer(transfer, QString(), 120, [=, this](bool ok) {
            QFile::remove(path);
            if (!ok) {
                emit notify(QStringLiteral("SMS не е изпратен"), name);
                return;
            }
            addMessage(number, name, text, true, QDateTime::currentDateTime());
            emit notify(QStringLiteral("Изпратено до ") + name, text);
        });
    }, [=, this](const QDBusError &e) {
        QFile::remove(path);
        emit notify(QStringLiteral("SMS не е изпратен"), e.message());
    });
}

void BluezPhone::markRead(int conversation)
{
    const QVariantList list = conversations();
    if (conversation >= 0 && conversation < list.size()) {
        const QString key = Vcard::numberKey(list.at(conversation).toMap().value(QStringLiteral("number")).toString());
        for (const QString &path : m_unreadPaths.take(key))
            setDBusProperty(m_session, kObex, path, QStringLiteral("org.bluez.obex.Message1"), QStringLiteral("Read"), true);
    }
    PhoneBackend::markRead(conversation);
}
