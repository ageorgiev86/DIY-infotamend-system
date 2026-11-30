#include "phonebackend.h"

#include "vcard.h"

PhoneBackend::PhoneBackend(QObject *parent)
    : QObject(parent)
{
}

QVariantMap PhoneBackend::media() const
{
    // The phone reports the position only now and then; move it on locally while playing.
    qint64 position = m_position;
    if (m_playing && m_positionAt > 0)
        position += QDateTime::currentMSecsSinceEpoch() - m_positionAt;
    if (m_duration > 0)
        position = qMin(position, m_duration);
    return {
        { QStringLiteral("available"), m_mediaAvailable },
        { QStringLiteral("title"), m_title },
        { QStringLiteral("artist"), m_artist },
        { QStringLiteral("album"), m_album },
        { QStringLiteral("duration"), m_duration },
        { QStringLiteral("position"), position },
        { QStringLiteral("playing"), m_playing },
    };
}

QString PhoneBackend::nameFor(const QString &number) const
{
    const QString key = Vcard::numberKey(number);
    if (key.isEmpty())
        return number;
    for (const QVariant &v : m_contacts) {
        const QVariantMap c = v.toMap();
        if (Vcard::numberKey(c.value(QStringLiteral("number")).toString()) == key)
            return c.value(QStringLiteral("name")).toString();
    }
    return number;
}

void PhoneBackend::markRead(int conversation)
{
    if (conversation < 0 || conversation >= m_conversations.size())
        return;
    QVariantMap c = m_conversations.at(conversation).toMap();
    if (!c.value(QStringLiteral("unread")).toBool())
        return;
    c[QStringLiteral("unread")] = false;
    m_conversations[conversation] = c;
    emit listsChanged();
}

void PhoneBackend::setConnection(bool available, bool connected, const QString &deviceName, int battery)
{
    if (available == m_available && connected == m_connected && deviceName == m_deviceName && battery == m_battery)
        return;
    const bool wasConnected = m_connected;
    m_available = available;
    m_connected = connected;
    m_deviceName = deviceName;
    m_battery = battery;
    emit stateChanged();
    if (connected && !wasConnected)
        emit notify(QStringLiteral("Bluetooth"), deviceName + QStringLiteral(" е свързан"));
    else if (!connected && wasConnected)
        emit notify(QStringLiteral("Bluetooth"), QStringLiteral("телефонът е изключен"));
}

void PhoneBackend::setPairingState(bool pairing)
{
    if (pairing == m_pairing)
        return;
    m_pairing = pairing;
    emit stateChanged();
}

void PhoneBackend::setStatus(const QString &status)
{
    if (status == m_status)
        return;
    m_status = status;
    emit stateChanged();
}

void PhoneBackend::setCall(const QString &state, const QString &name, const QString &number)
{
    if (state == m_callState && name == m_callName && number == m_callNumber)
        return;
    const QString before = m_callState;
    if (state == QLatin1String("active") && before != QLatin1String("active") && before != QLatin1String("held"))
        m_callStartMs = QDateTime::currentMSecsSinceEpoch();
    if (state.isEmpty() && !before.isEmpty()) {
        if (m_callStartMs > 0) {
            const qint64 secs = (QDateTime::currentMSecsSinceEpoch() - m_callStartMs) / 1000;
            emit notify(QStringLiteral("Разговорът приключи"),
                        QStringLiteral("%1:%2").arg(secs / 60).arg(secs % 60, 2, 10, QLatin1Char('0')));
        } else if (before == QLatin1String("incoming")) {
            emit notify(QStringLiteral("Пропуснато обаждане"), name.isEmpty() ? m_callName : name);
        }
        m_callStartMs = 0;
    }
    m_callState = state;
    m_callName = name;
    m_callNumber = number;
    emit callChanged();
}

void PhoneBackend::setRecent(const QVariantList &list)
{
    m_recent = list;
    emit listsChanged();
}

void PhoneBackend::setContacts(const QVariantList &list)
{
    m_contacts = list;
    emit listsChanged();
}

void PhoneBackend::setConversations(const QVariantList &list)
{
    m_conversations = list;
    emit listsChanged();
}

void PhoneBackend::setMedia(bool available, const QString &title, const QString &artist, const QString &album,
                            qint64 durationMs, qint64 positionMs, bool playing)
{
    m_mediaAvailable = available;
    m_title = title;
    m_artist = artist;
    m_album = album;
    m_duration = durationMs;
    m_position = positionMs;
    m_positionAt = QDateTime::currentMSecsSinceEpoch();
    m_playing = playing;
    emit mediaChanged();
}

void PhoneBackend::addMessage(const QString &number, const QString &name, const QString &text, bool me,
                              const QDateTime &time)
{
    const QString key = Vcard::numberKey(number);
    const QVariantMap message{
        { QStringLiteral("text"), text },
        { QStringLiteral("me"), me },
        { QStringLiteral("time"), formatTime(time) },
    };
    int index = -1;
    for (int i = 0; i < m_conversations.size(); ++i) {
        if (Vcard::numberKey(m_conversations.at(i).toMap().value(QStringLiteral("number")).toString()) == key) {
            index = i;
            break;
        }
    }
    QVariantMap conv;
    if (index >= 0) {
        conv = m_conversations.takeAt(index).toMap();
    } else {
        conv[QStringLiteral("number")] = number;
        conv[QStringLiteral("name")] = name.isEmpty() ? nameFor(number) : name;
    }
    QVariantList messages = conv.value(QStringLiteral("messages")).toList();
    messages.append(message);
    conv[QStringLiteral("messages")] = messages;
    if (!me)
        conv[QStringLiteral("unread")] = true;
    m_conversations.prepend(conv);      // newest conversation first
    emit listsChanged();
    if (!me)
        emit messageReceived(conv.value(QStringLiteral("name")).toString(), text);
}

QString PhoneBackend::formatTime(const QDateTime &time)
{
    if (!time.isValid())
        return {};
    const QDateTime local = time.toLocalTime();
    const QDate today = QDate::currentDate();
    if (local.date() == today)
        return local.toString(QStringLiteral("H:mm"));
    if (local.date() == today.addDays(-1))
        return QStringLiteral("вчера");
    return local.toString(QStringLiteral("dd.MM"));
}
