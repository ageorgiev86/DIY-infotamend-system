#include "aa/androidauto.h"
#include "aa/aawprotocol.h"

#include <QSignalSpy>
#include <QTest>

#include <sys/socket.h>
#include <unistd.h>

using namespace aaw;

// The phone's side of a socket pair.
class Phone
{
public:
    int fd;
    FrameReader reader;

    void send(quint16 id, const QByteArray &payload = {})
    {
        const QByteArray f = frame(id, payload);
        QCOMPARE(::write(fd, f.constData(), size_t(f.size())), ssize_t(f.size()));
    }

    Message receive()
    {
        for (int i = 0; i < 100; ++i) {
            QCoreApplication::processEvents();
            char buf[512];
            const ssize_t n = ::recv(fd, buf, sizeof buf, MSG_DONTWAIT);
            if (n > 0)
                pending += reader.feed(QByteArray(buf, int(n)));
            if (!pending.isEmpty())
                return pending.takeFirst();
            QTest::qWait(10);
        }
        return { 0, {} };
    }

    QList<Message> pending;
};

class TestAndroidAuto : public QObject
{
    Q_OBJECT

private slots:
    void protobufRoundTrip()
    {
        QByteArray p;
        putBytes(p, 1, "10.0.0.1");
        putUint(p, 2, 5288);
        putInt(p, 3, -3);
        const Fields f = decode(p);
        QVERIFY(f.ok);
        QCOMPARE(f.string(1), QStringLiteral("10.0.0.1"));
        QCOMPARE(f.number(2), 5288);
        QCOMPARE(f.number(3), -3);                   // negative enums survive the 10-byte varint
        QVERIFY(!decode(QByteArray("\x0A\x05" "ab", 4)).ok);    // string longer than the data
    }

    void knownEncoding()
    {
        // reference bytes from protoc --encode with the message definitions
        QCOMPARE(startRequest(QStringLiteral("10.0.0.1"), 5288),
                 QByteArray::fromHex("000d0001" "0a0831302e302e302e3110a829"));
        QCOMPARE(infoResponse(QStringLiteral("C5-AndroidAuto"), QStringLiteral("secret123"), QStringLiteral("b8:27:eb:00:11:22")),
                 QByteArray::fromHex("00320003" "0a0e43352d416e64726f69644175746f12097365637265743132331a11"
                                     "62383a32373a65623a30303a31313a323220052801"));
        QByteArray status;
        putInt(status, 3, -3);
        QCOMPARE(status, QByteArray::fromHex("18fdffffffffffffffff01"));
    }

    void framesInPieces()
    {
        FrameReader r;
        const QByteArray all = frame(WifiInfoRequest, {}) + frame(WifiStartResponse, QByteArray::fromHex("1800"));
        QList<Message> got;
        for (char c : all)
            got += r.feed(QByteArray(1, c));
        QCOMPARE(got.size(), 2);
        QCOMPARE(got[0].id, quint16(WifiInfoRequest));
        QCOMPARE(got[1].id, quint16(WifiStartResponse));
        QCOMPARE(got[1].payload, QByteArray::fromHex("1800"));
    }

    void handshake()
    {
        int sv[2];
        QCOMPARE(::socketpair(AF_UNIX, SOCK_STREAM, 0, sv), 0);
        Phone phone { sv[1], {} };
        AawSession::Network net { QStringLiteral("C5-AndroidAuto"), QStringLiteral("secret123"),
                                  QStringLiteral("b8:27:eb:00:11:22"), QStringLiteral("10.0.0.1"), 5288 };
        AawSession session(sv[0], net);
        QSignalSpy progress(&session, &AawSession::progress);
        QSignalSpy finished(&session, &AawSession::finished);

        // 1. the head unit says where to connect
        Message m = phone.receive();
        QCOMPARE(m.id, quint16(WifiStartRequest));
        Fields f = decode(m.payload);
        QCOMPARE(f.string(1), QStringLiteral("10.0.0.1"));
        QCOMPARE(f.number(2), 5288);

        // 2. the phone asks for the network
        phone.send(WifiInfoRequest);
        m = phone.receive();
        QCOMPARE(m.id, quint16(WifiInfoResponse));
        f = decode(m.payload);
        QCOMPARE(f.string(1), QStringLiteral("C5-AndroidAuto"));
        QCOMPARE(f.string(2), QStringLiteral("secret123"));
        QCOMPARE(f.string(3), QStringLiteral("b8:27:eb:00:11:22"));
        QCOMPARE(f.number(4), int(Wpa2Personal));
        QCOMPARE(f.number(5), int(Dynamic));

        // 3. the phone joins and reports
        QByteArray ok;
        putInt(ok, 3, 0);
        phone.send(WifiStartResponse, ok);
        QByteArray status;
        putInt(status, 1, 0);
        phone.send(WifiConnectionStatus, status);
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(finished[0][0].toBool(), true);
        QCOMPARE(progress.size(), 3);
        QCOMPARE(progress[2][0].toInt(), int(AawSession::Joined));
        ::close(sv[1]);
    }

    void phoneReportsError()
    {
        int sv[2];
        QCOMPARE(::socketpair(AF_UNIX, SOCK_STREAM, 0, sv), 0);
        Phone phone { sv[1], {} };
        AawSession session(sv[0], {});
        QSignalSpy finished(&session, &AawSession::finished);
        phone.receive();
        QByteArray bad;
        putInt(bad, 3, -3);
        phone.send(WifiStartResponse, bad);
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(finished[0][0].toBool(), false);
        QVERIFY(finished[0][1].toString().contains(QStringLiteral("парола")));
        ::close(sv[1]);
    }

    void phoneHangsUp()
    {
        int sv[2];
        QCOMPARE(::socketpair(AF_UNIX, SOCK_STREAM, 0, sv), 0);
        AawSession session(sv[0], {});
        QSignalSpy finished(&session, &AawSession::finished);
        ::close(sv[1]);
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(finished[0][0].toBool(), false);
    }
};

QTEST_GUILESS_MAIN(TestAndroidAuto)
#include "tst_aa.moc"
