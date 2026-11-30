#pragma once

#include <QDBusContext>
#include <QDBusObjectPath>
#include <QObject>

// BlueZ pairing agent (org.bluez.Agent1). New phones are accepted only while
// pairing mode is on; the 6-digit code is shown so the user can compare it
// with the phone. Phones that are already paired and trusted reconnect
// without asking.
class BtAgent : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Agent1")

public:
    explicit BtAgent(QObject *parent = nullptr);

    void setAccepting(bool on) { m_accepting = on; }

signals:
    void passkey(const QString &device, uint code);
    void paired(const QString &device);

public slots:
    void Release();
    QString RequestPinCode(const QDBusObjectPath &device);
    void DisplayPinCode(const QDBusObjectPath &device, const QString &pincode);
    uint RequestPasskey(const QDBusObjectPath &device);
    void DisplayPasskey(const QDBusObjectPath &device, uint passkey, ushort entered);
    void RequestConfirmation(const QDBusObjectPath &device, uint passkey);
    void RequestAuthorization(const QDBusObjectPath &device);
    void AuthorizeService(const QDBusObjectPath &device, const QString &uuid);
    void Cancel();

private:
    bool reject();

    bool m_accepting = false;
};
