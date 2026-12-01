#pragma once

#include "aa/androidauto.h"

#include <memory>

class H264Decoder;
class QAudioSink;
class QAudioSource;
class QIODevice;

// Android Auto picture, sound, microphone and controls with aasdk. AndroidAuto
// hands it the phone's TCP connection; aasdk runs on its own threads, and
// everything that touches Qt is brought back to the main thread here.
class AaProjection : public Projection
{
    Q_OBJECT
public:
    explicit AaProjection(QObject *parent = nullptr);
    ~AaProjection() override;

    bool start(int fd) override;
    void stop() override;
    bool active() const override { return m_active; }
    void setVideoSink(QVideoSink *sink) override;
    void key(uint32_t code, bool down) override;
    void rotate(int delta) override;
    void setNight(bool night) override;

    H264Decoder *decoder() const { return m_decoder; }
    QString serviceDiscoveryText() const;     // for tests

private:
    struct Impl;
    friend struct Impl;

    void audioStart(int stream);
    void audioData(int stream, const QByteArray &pcm);
    void audioStop(int stream);
    void microphone(bool open);
    void finished(const QString &reason);

    std::unique_ptr<Impl> d;
    H264Decoder *m_decoder;
    QAudioSink *m_out[3] = { nullptr, nullptr, nullptr };
    QIODevice *m_outDevice[3] = { nullptr, nullptr, nullptr };
    QAudioSource *m_mic = nullptr;
    QIODevice *m_micDevice = nullptr;
    bool m_active = false;
    bool m_night = false;
};
