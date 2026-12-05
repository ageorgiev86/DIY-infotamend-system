#pragma once

#include "phonebackend.h"

#include <QDBusConnection>
#include <QHash>
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <functional>

class BtAgent;
class QDBusError;
class QDBusMessage;

// The real phone over Bluetooth:
//   BlueZ (system bus)    connected phone, battery, music player (AVRCP), pairing
//   oFono (system bus)    calls over the hands-free profile (HFP)
//   obexd (session bus)   contacts and call history (PBAP), SMS (MAP)
// Audio itself (music and calls) is routed by PipeWire, not by this class.
class BluezPhone : public PhoneBackend
{
    Q_OBJECT

public:
    explicit BluezPhone(QObject *parent = nullptr);

    // True when BlueZ runs on the system bus.
    static bool bluezPresent();

    QString kind() const override { return QStringLiteral("bluez"); }

    void dial(const QString &number) override;
    void answer() override;
    void hangup() override;
    void sendMessage(int conversation, const QString &text) override;
    void markRead(int conversation) override;
    void mediaPlay() override { playerCall(QStringLiteral("Play")); }
    void mediaPause() override { playerCall(QStringLiteral("Pause")); }
    void mediaNext() override { playerCall(QStringLiteral("Next")); }
    void mediaPrevious() override { playerCall(QStringLiteral("Previous")); }
    void setPairing(bool on) override;

private slots:
    void onBluezChanged();
    void onOfonoChanged();

private:
    using ReplyFn = std::function<void(const QDBusMessage &)>;
    using ErrorFn = std::function<void(const QDBusError &)>;

    void callAsync(const QDBusConnection &bus, const QString &service, const QString &path,
                   const QString &interface, const QString &method, const QVariantList &args,
                   ReplyFn ok = {}, ErrorFn fail = {});
    void setDBusProperty(const QDBusConnection &bus, const QString &service, const QString &path,
                     const QString &interface, const QString &name, const QVariant &value);

    void refreshBluez();
    void refreshOfono();
    void playerCall(const QString &method);
    void registerAgent();

    // OBEX: contacts, call history, SMS
    void loadPhonebook();
    void loadMessages(bool initial);
    void pullToFile(const QString &session, const QString &folder,
                    std::function<void(const QByteArray &)> done);
    void waitForTransfer(const QString &transfer, const QString &file, int attempts,
                         std::function<void(bool ok)> done);
    void obexFailed(const QString &what, const QDBusError &error);

    QDBusConnection m_system;
    QDBusConnection m_session;
    BtAgent *m_agent;
    QTimer m_bluezTimer;      // coalesces bursts of BlueZ signals
    QTimer m_ofonoTimer;
    QTimer m_mapPoll;         // SMS have no reliable push, so the inbox is polled
    QTimer m_pairingTimer;
    bool m_autoVisible = false;     // visible on our own because no phone is paired yet

    QString m_adapter;
    QString m_device;         // object path of the connected phone
    QString m_address;        // its Bluetooth address
    QString m_player;
    QString m_modem;
    QString m_callPath;       // oFono object of the call shown on screen
    QString m_mapSession;
    QHash<QString, QStringList> m_unreadPaths;   // number key -> unread message objects
    QSet<QString> m_seenMessages;                 // inbox message objects already shown
};
