#include "vcard.h"

#include <QStringList>

#include <utility>

namespace {

QByteArray decodeQuotedPrintable(const QByteArray &in)
{
    QByteArray out;
    out.reserve(in.size());
    for (int i = 0; i < in.size(); ++i) {
        const char c = in.at(i);
        if (c == '=' && i + 2 < in.size()) {
            bool ok = false;
            const int v = in.mid(i + 1, 2).toInt(&ok, 16);
            if (ok) {
                out.append(char(v));
                i += 2;
                continue;
            }
        }
        out.append(c);
    }
    return out;
}

// Joins folded lines: vCard 3.0 continues with a leading space or tab,
// quoted-printable (2.1) continues when a line ends with '='.
QList<QByteArray> unfold(const QByteArray &data)
{
    QList<QByteArray> lines;
    const QList<QByteArray> raw = data.split('\n');
    for (QByteArray line : raw) {
        if (line.endsWith('\r'))
            line.chop(1);
        if (!lines.isEmpty() && (line.startsWith(' ') || line.startsWith('\t'))) {
            lines.last().append(line.mid(1));
            continue;
        }
        if (!lines.isEmpty() && lines.last().endsWith('=') && lines.last().toUpper().contains("QUOTED-PRINTABLE")) {
            lines.last().chop(1);
            lines.last().append(line);
            continue;
        }
        lines.append(line);
    }
    return lines;
}

// "N;CHARSET=UTF-8;ENCODING=QUOTED-PRINTABLE:value" -> property, params, value
struct Line {
    QByteArray property;
    QList<QByteArray> params;
    QString value;
};

Line splitLine(const QByteArray &line)
{
    Line out;
    const int colon = line.indexOf(':');
    if (colon < 0)
        return out;
    QList<QByteArray> head = line.left(colon).split(';');
    out.property = head.takeFirst().toUpper();
    // "item1.TEL" style grouping
    const int dot = out.property.lastIndexOf('.');
    if (dot >= 0)
        out.property = out.property.mid(dot + 1);
    out.params = head;
    QByteArray value = line.mid(colon + 1);
    for (const QByteArray &p : std::as_const(head)) {
        if (p.toUpper().contains("QUOTED-PRINTABLE"))
            value = decodeQuotedPrintable(value);
    }
    out.value = QString::fromUtf8(value);
    return out;
}

QDateTime parseCallTime(const QString &s)
{
    // 20231106T140512 or 20231106T140512Z
    QString v = s.trimmed();
    const bool utc = v.endsWith('Z');
    if (utc)
        v.chop(1);
    QDateTime t = QDateTime::fromString(v, QStringLiteral("yyyyMMdd'T'HHmmss"));
    if (utc)
        t.setTimeSpec(Qt::UTC);
    return t;
}

} // namespace

namespace Vcard {

QList<Entry> parse(const QByteArray &data)
{
    QList<Entry> out;
    Entry current;
    bool inCard = false;
    QString structuredName;

    for (const QByteArray &raw : unfold(data)) {
        const QByteArray upper = raw.trimmed().toUpper();
        if (upper == "BEGIN:VCARD") {
            current = Entry();
            structuredName.clear();
            inCard = true;
            continue;
        }
        if (upper == "END:VCARD") {
            if (current.name.isEmpty())
                current.name = structuredName;
            if (inCard && (!current.name.isEmpty() || !current.number.isEmpty()))
                out.append(current);
            inCard = false;
            continue;
        }
        if (!inCard)
            continue;

        const Line l = splitLine(raw);
        if (l.property == "FN") {
            current.name = l.value.trimmed();
        } else if (l.property == "N") {
            // Family;Given;Middle;Prefix;Suffix -> "Given Family"
            const QStringList parts = l.value.split(';');
            QStringList name;
            if (parts.size() > 1 && !parts.at(1).isEmpty())
                name << parts.at(1);
            if (!parts.isEmpty() && !parts.at(0).isEmpty())
                name << parts.at(0);
            structuredName = name.join(' ').trimmed();
        } else if (l.property == "TEL" && current.number.isEmpty()) {
            current.number = l.value.trimmed();
        } else if (l.property == "X-IRMC-CALL-DATETIME") {
            for (const QByteArray &p : l.params) {
                const QByteArray u = p.toUpper();
                const QByteArray type = u.startsWith("TYPE=") ? u.mid(5) : u;
                if (type == "MISSED" || type == "RECEIVED" || type == "DIALED")
                    current.callType = QString::fromLatin1(type);
            }
            current.callTime = parseCallTime(l.value);
        }
    }
    return out;
}

QString messageText(const QByteArray &bmessage)
{
    const QString text = QString::fromUtf8(bmessage);
    const int begin = text.indexOf(QStringLiteral("BEGIN:MSG"));
    const int end = text.lastIndexOf(QStringLiteral("END:MSG"));
    if (begin < 0 || end <= begin)
        return {};
    QString body = text.mid(begin + 9, end - begin - 9);
    body.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    return body.trimmed();
}

QByteArray buildSms(const QString &number, const QString &text)
{
    // The body is counted in bytes from BEGIN:MSG to END:MSG, both lines included.
    const QByteArray msg = "BEGIN:MSG\r\n" + text.toUtf8() + "\r\nEND:MSG\r\n";
    QByteArray out;
    out += "BEGIN:BMSG\r\nVERSION:1.0\r\nSTATUS:UNREAD\r\nTYPE:SMS_GSM\r\nFOLDER:telecom/msg/outbox\r\n";
    out += "BEGIN:BENV\r\n";
    out += "BEGIN:VCARD\r\nVERSION:2.1\r\nN:\r\nTEL:" + number.toUtf8() + "\r\nEND:VCARD\r\n";
    out += "BEGIN:BBODY\r\nCHARSET:UTF-8\r\nLENGTH:" + QByteArray::number(msg.size()) + "\r\n";
    out += msg;
    out += "END:BBODY\r\nEND:BENV\r\nEND:BMSG\r\n";
    return out;
}

QString numberKey(const QString &number)
{
    QString digits;
    for (const QChar c : number)
        if (c.isDigit())
            digits.append(c);
    return digits.right(9);
}

} // namespace Vcard
