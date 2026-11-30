#pragma once

#include "phonebackend.h"

class QTimer;

// Phone with example data, for the PC and automated tests.
// Calls go dialing -> alerting -> active by themselves; simulate("call")
// rings in, simulate("msg") receives an SMS, simulate("connect") toggles
// the Bluetooth connection.
class MockPhone : public PhoneBackend
{
    Q_OBJECT

public:
    explicit MockPhone(QObject *parent = nullptr);

    QString kind() const override { return QStringLiteral("mock"); }

    void dial(const QString &number) override;
    void answer() override;
    void hangup() override;
    void sendMessage(int conversation, const QString &text) override;
    void mediaPlay() override;
    void mediaPause() override;
    void mediaNext() override;
    void mediaPrevious() override;
    void setPairing(bool on) override;
    void simulate(const QString &action) override;

private:
    void loadExampleData();
    void showTrack();

    int m_track = 0;
    bool m_playing = true;
    QTimer *m_callTimer;
    QTimer *m_pairingTimer;
};
