#include "mockphone.h"

#include <QTimer>

namespace {

struct Track {
    const char *title;
    const char *artist;
    int seconds;
};
const Track kTracks[] = {
    { "Утринна магистрала", "Изпълнител 1", 221 },
    { "Нощен град", "Изпълнител 2", 198 },
    { "По крайбрежието", "Изпълнител 3", 246 },
};
constexpr int kTrackCount = int(sizeof(kTracks) / sizeof(kTracks[0]));

QVariantMap contact(const QString &name, const QString &number)
{
    return { { QStringLiteral("name"), name }, { QStringLiteral("number"), number } };
}

QVariantMap call(const QString &name, const QString &number, const QString &kind, const QString &time)
{
    return { { QStringLiteral("name"), name }, { QStringLiteral("number"), number },
             { QStringLiteral("kind"), kind }, { QStringLiteral("time"), time } };
}

} // namespace

MockPhone::MockPhone(QObject *parent)
    : PhoneBackend(parent)
    , m_callTimer(new QTimer(this))
    , m_pairingTimer(new QTimer(this))
{
    m_callTimer->setSingleShot(true);
    m_pairingTimer->setSingleShot(true);
    m_pairingTimer->setInterval(120000);
    connect(m_pairingTimer, &QTimer::timeout, this, [this] { setPairing(false); });
    loadExampleData();
}

void MockPhone::loadExampleData()
{
    setConnection(true, true, QStringLiteral("Моят телефон"), 78);
    setContacts({
        contact(QStringLiteral("Автосервиз"), QStringLiteral("0899 111 222")),
        contact(QStringLiteral("Иван"), QStringLiteral("0877 654 321")),
        contact(QStringLiteral("Мария"), QStringLiteral("0888 123 456")),
        contact(QStringLiteral("Офис"), QStringLiteral("02 987 6543")),
        contact(QStringLiteral("Петър"), QStringLiteral("0886 333 444")),
    });
    setRecent({
        call(QStringLiteral("Мария"), QStringLiteral("0888 123 456"), QStringLiteral("in"), QStringLiteral("14:05")),
        call(QStringLiteral("Иван"), QStringLiteral("0877 654 321"), QStringLiteral("out"), QStringLiteral("12:40")),
        call(QStringLiteral("Офис"), QStringLiteral("02 987 6543"), QStringLiteral("missed"), QStringLiteral("10:12")),
        call(QStringLiteral("Автосервиз"), QStringLiteral("0899 111 222"), QStringLiteral("out"), QStringLiteral("вчера")),
        call(QStringLiteral("Петър"), QStringLiteral("0886 333 444"), QStringLiteral("in"), QStringLiteral("вчера")),
    });
    const QDateTime now = QDateTime::currentDateTime();
    addMessage(QStringLiteral("0899 111 222"), {}, QStringLiteral("Колата ви е готова, може да я вземете утре след 9:00."), false, now.addDays(-1));
    addMessage(QStringLiteral("02 987 6543"), {}, QStringLiteral("Документите са готови за подпис."), false, now.addSecs(-3 * 3600));
    addMessage(QStringLiteral("0877 654 321"), {}, QStringLiteral("Срещата се мести за 16:00."), false, now.addSecs(-45 * 60));
    addMessage(QStringLiteral("0888 123 456"), {}, QStringLiteral("Тръгна ли вече?"), false, now.addSecs(-19 * 60));
    addMessage(QStringLiteral("0888 123 456"), {}, QStringLiteral("Да, ще съм там след половин час."), true, now.addSecs(-16 * 60));
    addMessage(QStringLiteral("0888 123 456"), {}, QStringLiteral("Ще купиш ли хляб на връщане?"), false, now.addSecs(-60));
    // the older example conversations are read already
    for (int i = 2; i < conversations().size(); ++i)
        markRead(i);
    showTrack();
}

void MockPhone::showTrack()
{
    const Track &t = kTracks[m_track];
    setMedia(true, QString::fromUtf8(t.title), QString::fromUtf8(t.artist), QStringLiteral("Албум"),
             t.seconds * 1000, 0, m_playing);
}

void MockPhone::dial(const QString &number)
{
    if (!connected() || number.isEmpty())
        return;
    setCall(QStringLiteral("dialing"), nameFor(number), number);
    m_callTimer->disconnect();
    connect(m_callTimer, &QTimer::timeout, this, [this] {
        if (callState() == QLatin1String("dialing")) {
            setCall(QStringLiteral("alerting"), callName(), callNumber());
            m_callTimer->start(1500);
        } else if (callState() == QLatin1String("alerting")) {
            setCall(QStringLiteral("active"), callName(), callNumber());
        }
    });
    m_callTimer->start(800);
}

void MockPhone::answer()
{
    if (callState() == QLatin1String("incoming"))
        setCall(QStringLiteral("active"), callName(), callNumber());
}

void MockPhone::hangup()
{
    m_callTimer->stop();
    setCall({}, {}, {});
}

void MockPhone::sendMessage(int conversation, const QString &text)
{
    const QVariantList list = conversations();
    if (conversation < 0 || conversation >= list.size() || text.isEmpty())
        return;
    const QVariantMap c = list.at(conversation).toMap();
    addMessage(c.value(QStringLiteral("number")).toString(), c.value(QStringLiteral("name")).toString(),
               text, true, QDateTime::currentDateTime());
    emit notify(QStringLiteral("Изпратено до ") + c.value(QStringLiteral("name")).toString(), text);
}

void MockPhone::mediaPlay() { m_playing = true; showTrack(); }
void MockPhone::mediaPause() { m_playing = false; showTrack(); }
void MockPhone::mediaNext() { m_track = (m_track + 1) % kTrackCount; showTrack(); }
void MockPhone::mediaPrevious() { m_track = (m_track + kTrackCount - 1) % kTrackCount; showTrack(); }

void MockPhone::setPairing(bool on)
{
    setPairingState(on);
    setStatus(on ? QStringLiteral("Видим като „RT3“ за 2 минути") : QString());
    if (on)
        m_pairingTimer->start();
    else
        m_pairingTimer->stop();
}

void MockPhone::simulate(const QString &action)
{
    if (action == QLatin1String("call")) {
        if (callState().isEmpty())
            setCall(QStringLiteral("incoming"), QStringLiteral("Мария"), QStringLiteral("0888 123 456"));
    } else if (action == QLatin1String("msg")) {
        addMessage(QStringLiteral("0877 654 321"), {}, QStringLiteral("Тръгвам след 5 минути."), false,
                   QDateTime::currentDateTime());
    } else if (action == QLatin1String("connect")) {
        const bool on = !connected();
        setConnection(true, on, on ? QStringLiteral("Моят телефон") : QString(), on ? 78 : -1);
        if (!on)
            hangup();
    }
}
