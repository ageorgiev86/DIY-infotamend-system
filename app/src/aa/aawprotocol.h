#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>

#include <cstdint>

// Wireless Android Auto start-up over Bluetooth (RFCOMM). Before the phone
// projects over Wi-Fi, the head unit tells it which network to join and where
// to connect. Frames are [length:2][message id:2][protobuf payload], big-endian,
// length counting the payload only. The few messages are encoded by hand here
// (field numbers as in aasdk's aap_protobuf/aaw/*.proto), so this part needs no
// protobuf library.
namespace aaw {

// Bluetooth service of wireless Android Auto, and the TCP port the phone connects to.
inline const char *kServiceUuid = "4de17a00-52cb-11e6-bdf4-0002a5d5c51b";
constexpr quint16 kRfcommChannel = 8;
constexpr quint16 kTcpPort = 5288;

enum MessageId : quint16 {
    WifiStartRequest = 1,       // head unit -> phone: ip_address(1), port(2)
    WifiInfoRequest = 2,        // phone -> head unit: (empty)
    WifiInfoResponse = 3,       // head unit -> phone: ssid(1) password(2) bssid(3) security_mode(4) access_point_type(5)
    WifiVersionRequest = 4,
    WifiVersionResponse = 5,
    WifiConnectionStatus = 6,   // phone -> head unit: status(1) error_message(2)
    WifiStartResponse = 7,      // phone -> head unit: ip_address(1) port(2) status(3)
};

enum SecurityMode { Open = 1, Wpa2Personal = 5, WpaWpa2Personal = 6 };
enum AccessPointType { Static = 0, Dynamic = 1 };

// ---------------------------------------------------------------- protobuf, the parts used

inline void putVarint(QByteArray &out, quint64 v)
{
    while (v >= 0x80) {
        out.append(char((v & 0x7F) | 0x80));
        v >>= 7;
    }
    out.append(char(v));
}

inline void putUint(QByteArray &out, int field, quint64 v)
{
    putVarint(out, quint64(field) << 3);
    putVarint(out, v);
}

inline void putInt(QByteArray &out, int field, qint32 v)
{
    putUint(out, field, quint64(qint64(v)));     // negative: 10 bytes, as protobuf does for int32/enum
}

inline void putBytes(QByteArray &out, int field, const QByteArray &v)
{
    putVarint(out, (quint64(field) << 3) | 2);
    putVarint(out, quint64(v.size()));
    out.append(v);
}

struct Fields {
    bool ok = true;
    QHash<int, quint64> numbers;
    QHash<int, QByteArray> bytes;
    qint32 number(int field, qint32 fallback = 0) const { return numbers.contains(field) ? qint32(numbers.value(field)) : fallback; }
    QString string(int field) const { return QString::fromUtf8(bytes.value(field)); }
};

inline bool getVarint(const QByteArray &in, int &pos, quint64 &v)
{
    v = 0;
    for (int shift = 0; shift < 64 && pos < in.size(); shift += 7) {
        const quint8 b = quint8(in[pos++]);
        v |= quint64(b & 0x7F) << shift;
        if (!(b & 0x80))
            return true;
    }
    return false;
}

inline Fields decode(const QByteArray &in)
{
    Fields f;
    int pos = 0;
    while (pos < in.size()) {
        quint64 key = 0;
        if (!getVarint(in, pos, key)) {
            f.ok = false;
            break;
        }
        const int field = int(key >> 3);
        const int type = int(key & 7);
        if (type == 0) {
            quint64 v = 0;
            if (!getVarint(in, pos, v)) {
                f.ok = false;
                break;
            }
            f.numbers.insert(field, v);
        } else if (type == 2) {
            quint64 len = 0;
            if (!getVarint(in, pos, len) || len > quint64(in.size() - pos)) {
                f.ok = false;
                break;
            }
            f.bytes.insert(field, in.mid(pos, int(len)));
            pos += int(len);
        } else if (type == 5) {
            pos += 4;
        } else if (type == 1) {
            pos += 8;
        } else {
            f.ok = false;
            break;
        }
    }
    if (pos > in.size())
        f.ok = false;
    return f;
}

// ---------------------------------------------------------------- frames

inline QByteArray frame(quint16 id, const QByteArray &payload)
{
    QByteArray out;
    out.append(char(payload.size() >> 8));
    out.append(char(payload.size() & 0xFF));
    out.append(char(id >> 8));
    out.append(char(id & 0xFF));
    out.append(payload);
    return out;
}

struct Message {
    quint16 id;
    QByteArray payload;
};

// Collects bytes as they arrive and returns whole messages.
class FrameReader
{
public:
    QList<Message> feed(const QByteArray &data)
    {
        m_buffer.append(data);
        QList<Message> out;
        while (m_buffer.size() >= 4) {
            const int len = (quint8(m_buffer[0]) << 8) | quint8(m_buffer[1]);
            if (m_buffer.size() < 4 + len)
                break;
            const quint16 id = quint16((quint8(m_buffer[2]) << 8) | quint8(m_buffer[3]));
            out.append({ id, m_buffer.mid(4, len) });
            m_buffer.remove(0, 4 + len);
        }
        return out;
    }

private:
    QByteArray m_buffer;
};

// ---------------------------------------------------------------- the head unit's messages

inline QByteArray startRequest(const QString &ip, quint16 port)
{
    QByteArray p;
    putBytes(p, 1, ip.toUtf8());
    putUint(p, 2, port);
    return frame(WifiStartRequest, p);
}

inline QByteArray infoResponse(const QString &ssid, const QString &password, const QString &bssid,
                               SecurityMode security = Wpa2Personal, AccessPointType type = Dynamic)
{
    QByteArray p;
    putBytes(p, 1, ssid.toUtf8());
    putBytes(p, 2, password.toUtf8());
    putBytes(p, 3, bssid.toUtf8());
    putUint(p, 4, security);
    putUint(p, 5, type);
    return frame(WifiInfoResponse, p);
}

} // namespace aaw
