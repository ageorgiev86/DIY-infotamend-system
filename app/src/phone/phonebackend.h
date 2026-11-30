#pragma once

#include <QDateTime>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>

// What the UI knows about the connected phone: calls, contacts, SMS and
// the music player. QML sees one instance as the singleton "Phone".
//
// Two implementations:
//   MockPhone  - example data and simulated calls, for the PC and tests
//   BluezPhone - the real phone over Bluetooth (BlueZ, oFono, obexd)
class PhoneBackend : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString kind READ kind CONSTANT)
    Q_PROPERTY(bool available READ available NOTIFY stateChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY stateChanged)
    Q_PROPERTY(QString deviceName READ deviceName NOTIFY stateChanged)
    Q_PROPERTY(int battery READ battery NOTIFY stateChanged)            // percent, -1 unknown
    Q_PROPERTY(bool pairing READ pairing NOTIFY stateChanged)
    Q_PROPERTY(QString status READ status NOTIFY stateChanged)          // human readable, may be empty

    // "" (no call), "incoming", "dialing", "alerting", "active", "held"
    Q_PROPERTY(QString callState READ callState NOTIFY callChanged)
    Q_PROPERTY(QString callName READ callName NOTIFY callChanged)
    Q_PROPERTY(QString callNumber READ callNumber NOTIFY callChanged)
    Q_PROPERTY(qint64 callStartMs READ callStartMs NOTIFY callChanged)  // 0 until answered

    // [{ name, number, kind: "in" | "out" | "missed", time }]
    Q_PROPERTY(QVariantList recent READ recent NOTIFY listsChanged)
    // [{ name, number }]
    Q_PROPERTY(QVariantList contacts READ contacts NOTIFY listsChanged)
    // [{ name, number, unread, messages: [{ text, me, time }] }], newest first
    Q_PROPERTY(QVariantList conversations READ conversations NOTIFY listsChanged)

    // { available, title, artist, album, duration, position (ms), playing }
    Q_PROPERTY(QVariantMap media READ media NOTIFY mediaChanged)

public:
    explicit PhoneBackend(QObject *parent = nullptr);

    virtual QString kind() const = 0;

    bool available() const { return m_available; }
    bool connected() const { return m_connected; }
    QString deviceName() const { return m_deviceName; }
    int battery() const { return m_battery; }
    bool pairing() const { return m_pairing; }
    QString status() const { return m_status; }

    QString callState() const { return m_callState; }
    QString callName() const { return m_callName; }
    QString callNumber() const { return m_callNumber; }
    qint64 callStartMs() const { return m_callStartMs; }

    QVariantList recent() const { return m_recent; }
    QVariantList contacts() const { return m_contacts; }
    QVariantList conversations() const { return m_conversations; }
    QVariantMap media() const;

    // Contact name for a number, or the number itself.
    Q_INVOKABLE QString nameFor(const QString &number) const;

    Q_INVOKABLE virtual void dial(const QString &number) = 0;
    Q_INVOKABLE virtual void answer() = 0;
    Q_INVOKABLE virtual void hangup() = 0;
    Q_INVOKABLE virtual void sendMessage(int conversation, const QString &text) = 0;
    Q_INVOKABLE virtual void markRead(int conversation);
    Q_INVOKABLE virtual void mediaPlay() = 0;
    Q_INVOKABLE virtual void mediaPause() = 0;
    Q_INVOKABLE virtual void mediaNext() = 0;
    Q_INVOKABLE virtual void mediaPrevious() = 0;
    // Makes the system visible and accepts a new phone for 2 minutes.
    Q_INVOKABLE virtual void setPairing(bool on) = 0;
    // Simulator actions (mock only): "call", "msg", "connect".
    Q_INVOKABLE virtual void simulate(const QString &action) { Q_UNUSED(action) }

signals:
    void stateChanged();
    void callChanged();
    void listsChanged();
    void mediaChanged();
    // Something worth a pop-up window (new SMS, call ended, pairing code...).
    void notify(const QString &title, const QString &value);
    void messageReceived(const QString &name, const QString &text);

protected:
    void setConnection(bool available, bool connected, const QString &deviceName, int battery);
    void setPairingState(bool pairing);
    void setStatus(const QString &status);
    void setCall(const QString &state, const QString &name, const QString &number);
    void setRecent(const QVariantList &list);
    void setContacts(const QVariantList &list);
    void setConversations(const QVariantList &list);
    void setMedia(bool available, const QString &title, const QString &artist, const QString &album,
                  qint64 durationMs, qint64 positionMs, bool playing);
    void addMessage(const QString &number, const QString &name, const QString &text, bool me, const QDateTime &time);

    static QString formatTime(const QDateTime &time);

private:
    bool m_available = false;
    bool m_connected = false;
    QString m_deviceName;
    int m_battery = -1;
    bool m_pairing = false;
    QString m_status;

    QString m_callState;
    QString m_callName;
    QString m_callNumber;
    qint64 m_callStartMs = 0;

    QVariantList m_recent;
    QVariantList m_contacts;
    QVariantList m_conversations;

    bool m_mediaAvailable = false;
    QString m_title, m_artist, m_album;
    qint64 m_duration = 0;
    qint64 m_position = 0;
    qint64 m_positionAt = 0;     // when m_position was reported, to advance it locally
    bool m_playing = false;
};
