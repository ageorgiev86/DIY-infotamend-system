#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

// Parsing of the files the phone sends over Bluetooth:
// - vCard 2.1 / 3.0 phonebooks and call history (PBAP)
// - bMessage SMS (MAP)
// and building a bMessage to send an SMS.
namespace Vcard {

struct Entry {
    QString name;
    QString number;            // first phone number, as written in the card
    QString callType;          // call history only: "MISSED", "RECEIVED", "DIALED"
    QDateTime callTime;        // call history only
};

// Parses every BEGIN:VCARD ... END:VCARD block. Handles folded lines,
// QUOTED-PRINTABLE and CHARSET=UTF-8 values as phones send them.
QList<Entry> parse(const QByteArray &data);

// Text of an SMS inside a bMessage (between BEGIN:MSG and END:MSG).
QString messageText(const QByteArray &bmessage);

// bMessage for sending an SMS to one number (MAP PushMessage).
QByteArray buildSms(const QString &number, const QString &text);

// Digits only, last 9 kept, so "+359 888 123 456" and "0888123456" match.
QString numberKey(const QString &number);

} // namespace Vcard
