#include "btagent.h"

#include <QDBusConnection>
#include <QDBusMessage>

BtAgent::BtAgent(QObject *parent)
    : QObject(parent)
{
}

bool BtAgent::reject()
{
    qInfo("Bluetooth agent: %s, pairing mode %s", qPrintable(message().member()), m_accepting ? "on" : "off");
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
    qInfo("Bluetooth agent: DisplayPinCode");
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
    qInfo("Bluetooth agent: DisplayPasskey");
    emit passkey(device.path(), code);
}

void BtAgent::RequestConfirmation(const QDBusObjectPath &device, uint code)
{
    if (reject())
        return;
    // accepted without showing the code: only possible while pairing mode is on
    Q_UNUSED(code)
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
