#pragma once

#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QSize>
#include <QVideoFrame>

#include <atomic>

typedef struct _GstElement GstElement;
class QVideoSink;

// Decodes the phone's H.264 stream (Annex B, one access unit per push) with
// GStreamer and shows the frames in a QVideoSink. Uses the Raspberry Pi's
// hardware decoder (v4l2h264dec) when present, otherwise a software one.
// Frames stay YUV 4:2:0, so the colour conversion is done by the GPU.
// push() may be called from any thread.
class H264Decoder : public QObject
{
    Q_OBJECT
public:
    explicit H264Decoder(QObject *parent = nullptr);
    ~H264Decoder() override;

    bool start(QString *error = nullptr);
    void stop();
    bool running() const { return m_pipeline != nullptr; }
    QString decoderName() const { return m_decoderName; }

    void push(const uint8_t *data, size_t size, quint64 timestampUs);

    void setVideoSink(QVideoSink *sink);
    int frames() const { return m_frames.load(); }
    QSize frameSize() const;

signals:
    void frameReady(const QVideoFrame &frame);

private:
    static int onSample(GstElement *sink, void *self);
    void deliver(const QVideoFrame &frame);

    GstElement *m_pipeline = nullptr;
    GstElement *m_src = nullptr;
    QString m_decoderName;
    QPointer<QVideoSink> m_sink;
    std::atomic<int> m_frames { 0 };
    mutable QMutex m_mutex;
    QSize m_size;
};
