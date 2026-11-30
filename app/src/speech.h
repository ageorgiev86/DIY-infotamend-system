#pragma once

#include <QObject>
#include <QString>

class QProcess;

// Reads text aloud with espeak-ng (it has a Bulgarian voice). QML sees it as
// the singleton "Speech". If espeak-ng is not installed nothing is spoken and
// available stays false.
class Speech : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)

public:
    explicit Speech(QObject *parent = nullptr);

    bool available() const { return !m_program.isEmpty(); }

    // Stops what is being said and says text instead.
    Q_INVOKABLE void say(const QString &text);
    Q_INVOKABLE void stop();

private:
    QString m_program;
    QProcess *m_process = nullptr;
};
