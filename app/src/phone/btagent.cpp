#include "btagent.h"

#include <QDBusConnection>
#include <QDBusMessage>

BtAgent::BtAgent(QObject *parent)
    : QObject(parent)
{
}

bool BtAgent::reject()
{
    if (m_accepting)
        return false;
    sendErrorReply(QStringLiteral("org.bluez.Error.Rejected"),
                   QStringLiteral("Pairing mode is off"));
    return true;
}

void BtAgent::Release() {}

QString BtAgent::RequestPinCode(const QDBusObjectPath &device)
{
    if (reject())
        return {};
    emit paired(device.path());
    return QStringLiteral("0000");          // only for very old devices without SSP
}

void BtAgent::DisplayPinCode(const QDBusObjectPath &device, const QString &pincode)
{
    emit passkey(device.path(), pincode.toUInt());
}

uint BtAgent::RequestPasskey(const QDBusObjectPath &device)
{
    if (reject())
        return 0;
    emit paired(device.path());
    return 0;
}

void BtAgent::DisplayPasskey(const QDBusObjectPath &device, uint code, ushort)
{
    emit passkey(device.path(), code);
}

void BtAgent::RequestConfirmation(const QDBusObjectPath &device, uint code)
{
    if (reject())
        return;
    // Shown on the screen; the user compares it with the phone and confirms there.
    emit passkey(device.path(), code);
    emit paired(device.path());
}

void BtAgent::RequestAuthorization(const QDBusObjectPath &device)
{
    if (reject())
        return;
    emit paired(device.path());
}

void BtAgent::AuthorizeService(const QDBusObjectPath &, const QString &)
{
    reject();
}

void BtAgent::Cancel() {}
