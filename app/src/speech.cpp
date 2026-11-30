#include "speech.h"

#include <QProcess>
#include <QStandardPaths>

Speech::Speech(QObject *parent)
    : QObject(parent)
    , m_program(QStandardPaths::findExecutable(QStringLiteral("espeak-ng")))
{
}

void Speech::say(const QString &text)
{
    if (m_program.isEmpty() || text.isEmpty())
        return;
    stop();
    m_process = new QProcess(this);
    connect(m_process, &QProcess::finished, m_process, &QObject::deleteLater);
    // Bulgarian voice, a little slower than default; the text goes as an argument, not through a shell
    m_process->start(m_program, { QStringLiteral("-v"), QStringLiteral("bg"), QStringLiteral("-s"), QStringLiteral("150"), text });
}

void Speech::stop()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->disconnect();
        m_process->kill();
        m_process->waitForFinished(200);
        m_process->deleteLater();
    }
    m_process = nullptr;
}
