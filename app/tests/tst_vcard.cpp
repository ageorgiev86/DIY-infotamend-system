#include "phone/vcard.h"

#include <QtTest>

class TestVcard : public QObject
{
    Q_OBJECT

private slots:
    void phonebook30()
    {
        const QByteArray data =
            "BEGIN:VCARD\r\nVERSION:3.0\r\nFN:Мария Иванова\r\nN:Иванова;Мария;;;\r\n"
            "TEL;TYPE=CELL:+359 888 123 456\r\nTEL;TYPE=HOME:02 111 222\r\nEND:VCARD\r\n"
            "BEGIN:VCARD\r\nVERSION:3.0\r\nN:Петров;Иван;;;\r\nTEL:0877654321\r\nEND:VCARD\r\n";
        const auto list = Vcard::parse(data);
        QCOMPARE(list.size(), 2);
        QCOMPARE(list.at(0).name, QStringLiteral("Мария Иванова"));
        QCOMPARE(list.at(0).number, QStringLiteral("+359 888 123 456"));   // first number only
        QCOMPARE(list.at(1).name, QStringLiteral("Иван Петров"));          // from N when FN is missing
    }

    void quotedPrintable21()
    {
        // vCard 2.1 as many phones send it: UTF-8 in quoted-printable, folded with '='
        const QByteArray data =
            "BEGIN:VCARD\nVERSION:2.1\n"
            "FN;CHARSET=UTF-8;ENCODING=QUOTED-PRINTABLE:=D0=9E=D1=84=D0=B8=\n=D1=81\n"
            "TEL;CELL:029876543\nEND:VCARD\n";
        const auto list = Vcard::parse(data);
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.at(0).name, QStringLiteral("Офис"));
    }

    void foldedLine30()
    {
        const QByteArray data = "BEGIN:VCARD\r\nVERSION:3.0\r\nFN:Авто\r\n сервиз\r\nTEL:1\r\nEND:VCARD\r\n";
        QCOMPARE(Vcard::parse(data).at(0).name, QStringLiteral("Автосервиз"));
    }

    void callHistory()
    {
        const QByteArray data =
            "BEGIN:VCARD\r\nVERSION:2.1\r\nN:;Офис\r\nTEL:029876543\r\n"
            "X-IRMC-CALL-DATETIME;MISSED:20261106T101200\r\nEND:VCARD\r\n"
            "BEGIN:VCARD\r\nVERSION:3.0\r\nFN:\r\nTEL:0888123456\r\n"
            "X-IRMC-CALL-DATETIME;TYPE=DIALED:20261106T124000Z\r\nEND:VCARD\r\n";
        const auto list = Vcard::parse(data);
        QCOMPARE(list.size(), 2);
        QCOMPARE(list.at(0).name, QStringLiteral("Офис"));
        QCOMPARE(list.at(0).callType, QStringLiteral("MISSED"));
        QCOMPARE(list.at(0).callTime, QDateTime(QDate(2026, 11, 6), QTime(10, 12, 0)));
        QCOMPARE(list.at(1).callType, QStringLiteral("DIALED"));
        QCOMPARE(list.at(1).callTime.timeSpec(), Qt::UTC);
    }

    void emptyInput()
    {
        QVERIFY(Vcard::parse(QByteArray()).isEmpty());
        QVERIFY(Vcard::parse("garbage\nno cards").isEmpty());
    }

    void smsRoundTrip()
    {
        const QString text = QStringLiteral("Идвам след 10 минути.");
        const QByteArray b = Vcard::buildSms(QStringLiteral("0888123456"), text);
        QVERIFY(b.contains("TEL:0888123456"));
        QCOMPARE(Vcard::messageText(b), text);

        // LENGTH counts the bytes from BEGIN:MSG to END:MSG\r\n
        const QByteArray msg = "BEGIN:MSG\r\n" + text.toUtf8() + "\r\nEND:MSG\r\n";
        QVERIFY(b.contains("LENGTH:" + QByteArray::number(msg.size()) + "\r\n"));
    }

    void numberKey()
    {
        QCOMPARE(Vcard::numberKey(QStringLiteral("+359 888 123 456")), Vcard::numberKey(QStringLiteral("0888123456")));
        QCOMPARE(Vcard::numberKey(QStringLiteral("12")), QStringLiteral("12"));
    }
};

QTEST_GUILESS_MAIN(TestVcard)
#include "tst_vcard.moc"
