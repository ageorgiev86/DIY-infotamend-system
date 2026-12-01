#include "aaprojection.h"

#include "aasession.h"
#include "h264decoder.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QAudioSource>
#include <QGuiApplication>
#include <QWindow>
#include <QMediaDevices>
#include <QMetaObject>

#include <thread>

#include <unistd.h>

// aasdk side: its I/O threads and the session; calls the projection back on
// the Qt main thread (except the video, which the decoder takes from any thread).
struct AaProjection::Impl : public aa::AaBackend
{
    explicit Impl(AaProjection *q) : q(q) {}

    AaProjection *q;
    boost::asio::io_service io;
    std::unique_ptr<boost::asio::io_service::work> work;
    std::vector<std::thread> threads;
    std::unique_ptr<aa::AaSession> session;

    template <class F>
    void onQt(F f) { QMetaObject::invokeMethod(q, std::move(f), Qt::QueuedConnection); }

    void videoData(const uint8_t *data, size_t size, uint64_t ts) override { q->m_decoder->push(data, size, ts); }
    void audioStart(aa::Stream s) override { onQt([this, s] { q->audioStart(s); }); }
    void audioData(aa::Stream s, const uint8_t *data, size_t size) override
    {
        QByteArray pcm(reinterpret_cast<const char *>(data), qsizetype(size));
        onQt([this, s, pcm] { q->audioData(s, pcm); });
    }
    void audioStop(aa::Stream s) override { onQt([this, s] { q->audioStop(s); }); }
    void microphone(bool open) override { onQt([this, open] { q->microphone(open); }); }
    void projecting() override { onQt([this] { emit q->projecting(); }); }
    void ended(const std::string &reason) override
    {
        const QString r = QString::fromStdString(reason);
        onQt([this, r] { q->finished(r); });
    }

    void run()
    {
        work = std::make_unique<boost::asio::io_service::work>(io);
        for (int i = 0; i < 2; ++i)
            threads.emplace_back([this] { io.run(); });
    }

    void halt()
    {
        if (session) {
            session->stop();
            session.reset();
        }
        work.reset();
        io.stop();
        for (auto &t : threads)
            t.join();
        threads.clear();
        io.restart();
    }
};

AaProjection::AaProjection(QObject *parent)
    : Projection(parent), d(std::make_unique<Impl>(this)), m_decoder(new H264Decoder(this))
{
}

AaProjection::~AaProjection()
{
    stop();
}

bool AaProjection::start(int fd)
{
    stop();
    QString error;
    if (!m_decoder->start(&error)) {
        qWarning("android auto: %s", qPrintable(error));
        ::close(fd);
        return false;
    }
    // The phone's picture follows the panel: 800 x 480 (7" basic), 1280 x 720 or
    // 1920 x 1080 (7" Full HD). The margins leave the space of our two bars
    // (80 of every 480 lines) empty, and the density keeps Android Auto's
    // buttons the same physical size on every panel.
    aa::Display display;
    // the app's window (full screen in the car), in physical pixels
    int lines = 480;
    if (!QGuiApplication::topLevelWindows().isEmpty()) {
        const QWindow *w = QGuiApplication::topLevelWindows().first();
        lines = int(w->height() * w->devicePixelRatio());
    }
    if (lines >= 1000) {
        display.resolution = 3;          // 1920 x 1080
        display.heightMargin = 180;
        display.dpi = 315;
    } else if (lines >= 700) {
        display.resolution = 2;          // 1280 x 720
        display.heightMargin = 120;
        display.dpi = 210;
    } else {
        display.resolution = 1;          // 800 x 480
        display.heightMargin = 80;
        display.dpi = 140;
    }
    qInfo("android auto: asking the phone for %s", display.resolution == 3 ? "1920x1080" : display.resolution == 2 ? "1280x720" : "800x480");
    d->run();
    d->session = std::make_unique<aa::AaSession>(d->io, fd, *d, display, "Citroen C5");
    d->session->setNight(m_night);
    d->session->start();
    m_active = true;
    qInfo("android auto: session started");
    return true;
}

void AaProjection::stop()
{
    if (!m_active)
        return;
    m_active = false;
    d->halt();
    m_decoder->stop();
    for (int s = 0; s < 3; ++s)
        audioStop(s);
    microphone(false);
}

void AaProjection::finished(const QString &reason)
{
    stop();
    emit ended(reason);
}

void AaProjection::setVideoSink(QVideoSink *sink)
{
    m_decoder->setVideoSink(sink);
}

void AaProjection::key(uint32_t code, bool down)
{
    if (d->session)
        d->session->key(code, down);
}

void AaProjection::rotate(int delta)
{
    if (d->session)
        d->session->rotate(delta);
}

void AaProjection::setNight(bool night)
{
    m_night = night;
    if (d->session)
        d->session->setNight(night);
}

QString AaProjection::serviceDiscoveryText() const
{
    return d->session ? QString::fromStdString(d->session->serviceDiscoveryText()) : QString();
}

// ---------------------------------------------------------------- sound

void AaProjection::audioStart(int stream)
{
    if (m_out[stream])
        return;
    const aa::AudioFormat f = aa::audioFormat(aa::Stream(stream));
    QAudioFormat format;
    format.setSampleRate(f.rate);
    format.setChannelCount(f.channels);
    format.setSampleFormat(QAudioFormat::Int16);
    const QAudioDevice device = QMediaDevices::defaultAudioOutput();
    if (device.isNull()) {
        qWarning("android auto: no sound output");
        return;
    }
    m_out[stream] = new QAudioSink(device, format, this);
    m_out[stream]->setBufferSize(f.rate * f.channels * 2 / 5);      // 200 ms
    m_outDevice[stream] = m_out[stream]->start();
}

void AaProjection::audioData(int stream, const QByteArray &pcm)
{
    if (!m_out[stream])
        audioStart(stream);
    if (m_outDevice[stream])
        m_outDevice[stream]->write(pcm);
}

void AaProjection::audioStop(int stream)
{
    if (!m_out[stream])
        return;
    m_out[stream]->stop();
    m_out[stream]->deleteLater();
    m_out[stream] = nullptr;
    m_outDevice[stream] = nullptr;
}

// ---------------------------------------------------------------- microphone (the car's, for "Hey Google")

void AaProjection::microphone(bool open)
{
    if (!open) {
        if (m_mic) {
            m_mic->stop();
            m_mic->deleteLater();
            m_mic = nullptr;
            m_micDevice = nullptr;
        }
        return;
    }
    if (m_mic)
        return;
    QAudioFormat format;
    format.setSampleRate(16000);
    format.setChannelCount(1);
    format.setSampleFormat(QAudioFormat::Int16);
    const QAudioDevice device = QMediaDevices::defaultAudioInput();
    if (device.isNull()) {
        qWarning("android auto: no microphone");
        return;
    }
    m_mic = new QAudioSource(device, format, this);
    m_micDevice = m_mic->start();
    connect(m_micDevice, &QIODevice::readyRead, this, [this] {
        const QByteArray pcm = m_micDevice->readAll();
        if (!pcm.isEmpty() && d->session)
            d->session->microphoneData(std::vector<uint8_t>(pcm.begin(), pcm.end()));
    });
}
