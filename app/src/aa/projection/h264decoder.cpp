#include "h264decoder.h"

#include <QVideoFrameFormat>
#include <QVideoSink>

#include <gst/app/gstappsink.h>
#include <gst/app/gstappsrc.h>
#include <gst/gst.h>
#include <gst/video/video.h>

#include <cstring>

H264Decoder::H264Decoder(QObject *parent)
    : QObject(parent)
{
    if (!gst_is_initialized())
        gst_init(nullptr, nullptr);
    connect(this, &H264Decoder::frameReady, this, &H264Decoder::deliver, Qt::QueuedConnection);
}

H264Decoder::~H264Decoder()
{
    stop();
}

bool H264Decoder::start(QString *error)
{
    if (m_pipeline)
        return true;
    // hardware first (Raspberry Pi), then software decoders
    m_decoderName.clear();
    for (const char *name : { "v4l2h264dec", "avdec_h264", "openh264dec" }) {
        GstElementFactory *f = gst_element_factory_find(name);
        if (f) {
            gst_object_unref(f);
            m_decoderName = QString::fromLatin1(name);
            break;
        }
    }
    if (m_decoderName.isEmpty()) {
        if (error)
            *error = QStringLiteral("no H.264 decoder in GStreamer (gstreamer1.0-libav)");
        return false;
    }
    const QString desc = QStringLiteral(
        "appsrc name=src is-live=true format=time do-timestamp=true "
        "caps=video/x-h264,stream-format=byte-stream,alignment=au ! "
        "h264parse ! %1 ! videoconvert ! video/x-raw,format=I420 ! "
        "appsink name=sink sync=false max-buffers=2 drop=true emit-signals=true").arg(m_decoderName);
    GError *err = nullptr;
    m_pipeline = gst_parse_launch(desc.toLatin1().constData(), &err);
    if (!m_pipeline || err) {
        if (error)
            *error = QString::fromUtf8(err ? err->message : "cannot build the decoder");
        if (err)
            g_error_free(err);
        if (m_pipeline)
            gst_object_unref(m_pipeline);
        m_pipeline = nullptr;
        return false;
    }
    m_src = gst_bin_get_by_name(GST_BIN(m_pipeline), "src");
    GstElement *sink = gst_bin_get_by_name(GST_BIN(m_pipeline), "sink");
    g_signal_connect(sink, "new-sample", G_CALLBACK(&H264Decoder::onSample), this);
    gst_object_unref(sink);
    gst_element_set_state(m_pipeline, GST_STATE_PLAYING);
    qInfo("android auto: video decoder %s", qPrintable(m_decoderName));
    return true;
}

void H264Decoder::stop()
{
    if (!m_pipeline)
        return;
    gst_element_set_state(m_pipeline, GST_STATE_NULL);
    gst_object_unref(m_src);
    gst_object_unref(m_pipeline);
    m_src = nullptr;
    m_pipeline = nullptr;
}

void H264Decoder::push(const uint8_t *data, size_t size, quint64)
{
    if (!m_src || !size)
        return;
    GstBuffer *buf = gst_buffer_new_allocate(nullptr, size, nullptr);
    gst_buffer_fill(buf, 0, data, size);
    gst_app_src_push_buffer(GST_APP_SRC(m_src), buf);      // takes the buffer
}

void H264Decoder::setVideoSink(QVideoSink *sink)
{
    m_sink = sink;
}

QSize H264Decoder::frameSize() const
{
    QMutexLocker lock(&m_mutex);
    return m_size;
}

// GStreamer's streaming thread: copy the decoded picture into a QVideoFrame.
int H264Decoder::onSample(GstElement *element, void *selfPtr)
{
    auto *self = static_cast<H264Decoder *>(selfPtr);
    GstSample *sample = gst_app_sink_pull_sample(GST_APP_SINK(element));
    if (!sample)
        return GST_FLOW_OK;
    GstVideoInfo info;
    GstBuffer *buffer = gst_sample_get_buffer(sample);
    if (gst_video_info_from_caps(&info, gst_sample_get_caps(sample))) {
        GstVideoFrame in;
        if (gst_video_frame_map(&in, &info, buffer, GST_MAP_READ)) {
            const QSize size(GST_VIDEO_INFO_WIDTH(&info), GST_VIDEO_INFO_HEIGHT(&info));
            QVideoFrame out(QVideoFrameFormat(size, QVideoFrameFormat::Format_YUV420P));
            if (out.map(QVideoFrame::WriteOnly)) {
                for (int plane = 0; plane < 3; ++plane) {
                    const int rows = plane == 0 ? size.height() : (size.height() + 1) / 2;
                    const int bytes = plane == 0 ? size.width() : (size.width() + 1) / 2;
                    const auto *src = static_cast<const uint8_t *>(GST_VIDEO_FRAME_PLANE_DATA(&in, plane));
                    const int srcStride = GST_VIDEO_FRAME_PLANE_STRIDE(&in, plane);
                    uint8_t *dst = out.bits(plane);
                    const int dstStride = out.bytesPerLine(plane);
                    for (int r = 0; r < rows; ++r)
                        std::memcpy(dst + r * dstStride, src + r * srcStride, size_t(bytes));
                }
                out.unmap();
                {
                    QMutexLocker lock(&self->m_mutex);
                    self->m_size = size;
                }
                self->m_frames++;
                emit self->frameReady(out);
            }
            gst_video_frame_unmap(&in);
        }
    }
    gst_sample_unref(sample);
    return GST_FLOW_OK;
}

void H264Decoder::deliver(const QVideoFrame &frame)
{
    if (m_sink)
        m_sink->setVideoFrame(frame);
}
