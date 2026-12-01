#include "aa/projection/aasession.h"
#include "aa/projection/h264decoder.h"

#include <QSignalSpy>
#include <QTest>
#include <QVideoSink>

#include <gst/app/gstappsink.h>
#include <gst/gst.h>

#include <sys/socket.h>
#include <unistd.h>

class NullBackend : public aa::AaBackend
{
public:
    void videoData(const uint8_t *, size_t, uint64_t) override {}
    void audioStart(aa::Stream) override {}
    void audioData(aa::Stream, const uint8_t *, size_t) override {}
    void audioStop(aa::Stream) override {}
    void microphone(bool) override {}
    void projecting() override {}
    void ended(const std::string &) override {}
};

// H.264 as the phone sends it: Annex B byte stream, one access unit per message.
static QList<QByteArray> encode(int frames, int width, int height)
{
    const QString desc = QStringLiteral(
        "videotestsrc num-buffers=%1 pattern=ball ! video/x-raw,width=%2,height=%3,framerate=30/1 ! "
        "x264enc tune=zerolatency speed-preset=ultrafast key-int-max=15 ! "
        "video/x-h264,stream-format=byte-stream,alignment=au,profile=constrained-baseline ! appsink name=out sync=false")
                             .arg(frames).arg(width).arg(height);
    GstElement *p = gst_parse_launch(desc.toLatin1().constData(), nullptr);
    GstElement *out = gst_bin_get_by_name(GST_BIN(p), "out");
    gst_element_set_state(p, GST_STATE_PLAYING);
    QList<QByteArray> units;
    while (GstSample *s = gst_app_sink_pull_sample(GST_APP_SINK(out))) {
        GstMapInfo map;
        GstBuffer *b = gst_sample_get_buffer(s);
        gst_buffer_map(b, &map, GST_MAP_READ);
        units.append(QByteArray(reinterpret_cast<const char *>(map.data), qsizetype(map.size)));
        gst_buffer_unmap(b, &map);
        gst_sample_unref(s);
    }
    gst_element_set_state(p, GST_STATE_NULL);
    gst_object_unref(out);
    gst_object_unref(p);
    return units;
}

class TestProjection : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { gst_init(nullptr, nullptr); }

    void decodesThePhonesVideo()
    {
        const QList<QByteArray> units = encode(30, 800, 480);
        QCOMPARE(units.size(), 30);
        QVERIFY(units.first().startsWith(QByteArray("\x00\x00\x00\x01", 4)));

        H264Decoder decoder;
        QVideoSink sink;
        decoder.setVideoSink(&sink);
        QSignalSpy shown(&sink, &QVideoSink::videoFrameChanged);
        QString error;
        QVERIFY2(decoder.start(&error), qPrintable(error));
        quint64 ts = 0;
        for (const QByteArray &u : units)
            decoder.push(reinterpret_cast<const uint8_t *>(u.constData()), size_t(u.size()), ts += 33333);
        QTRY_VERIFY_WITH_TIMEOUT(decoder.frames() >= 28, 10000);
        QCOMPARE(decoder.frameSize(), QSize(800, 480));
        QTRY_VERIFY(!shown.isEmpty());
        const QVideoFrame frame = sink.videoFrame();
        QCOMPARE(frame.size(), QSize(800, 480));
        QCOMPARE(frame.pixelFormat(), QVideoFrameFormat::Format_YUV420P);
        decoder.stop();
    }

    void decoderSurvivesGarbage()
    {
        H264Decoder decoder;
        QVERIFY(decoder.start());
        const QByteArray junk(4000, '\x5a');
        decoder.push(reinterpret_cast<const uint8_t *>(junk.constData()), size_t(junk.size()), 0);
        const QList<QByteArray> units = encode(10, 320, 240);
        for (const QByteArray &u : units)
            decoder.push(reinterpret_cast<const uint8_t *>(u.constData()), size_t(u.size()), 0);
        QTRY_VERIFY_WITH_TIMEOUT(decoder.frames() >= 5, 10000);
        QCOMPARE(decoder.frameSize(), QSize(320, 240));
    }

    void tellsThePhoneAboutItself()
    {
        boost::asio::io_service io;
        int sv[2];
        QCOMPARE(::socketpair(AF_UNIX, SOCK_STREAM, 0, sv), 0);
        NullBackend backend;
        aa::Display display;
        display.heightMargin = 80;
        const QString text = [&] {
            aa::AaSession session(io, sv[0], backend, display, "Citroen C5");
            return QString::fromStdString(session.serviceDiscoveryText());
        }();
        ::close(sv[1]);
        // picture: 800 x 480, the phone keeps 80 px free for the bars
        QVERIFY2(text.contains(QStringLiteral("codec_resolution: VIDEO_800x480")), qPrintable(text));
        QVERIFY(text.contains(QStringLiteral("height_margin: 80")));
        QVERIFY(text.contains(QStringLiteral("MEDIA_CODEC_VIDEO_H264_BP")));
        // three sound channels and the microphone
        QVERIFY(text.contains(QStringLiteral("AUDIO_STREAM_MEDIA")));
        QVERIFY(text.contains(QStringLiteral("AUDIO_STREAM_GUIDANCE")));
        QVERIFY(text.contains(QStringLiteral("AUDIO_STREAM_SYSTEM_AUDIO")));
        QVERIFY(text.contains(QStringLiteral("sampling_rate: 48000")));
        QVERIFY(text.contains(QStringLiteral("media_source_service")));
        // no touch screen: keys and the rotary controller
        QVERIFY(text.contains(QStringLiteral("input_source_service")));
        QVERIFY(!text.contains(QStringLiteral("touchscreen")));
        QVERIFY(text.contains(QStringLiteral("65536")));
        QVERIFY(text.contains(QStringLiteral("SENSOR_NIGHT_MODE")));
        QVERIFY(text.contains(QStringLiteral("DRIVER_POSITION_LEFT")));
        QVERIFY(text.contains(QStringLiteral("display_name: \"Citroen C5\"")));
        QCOMPARE(text.count(QStringLiteral("channels {")), 7);
    }
};

QTEST_MAIN(TestProjection)
#include "tst_aaproj.moc"
