#include "aasession.h"

#include <aasdk/Channel/Control/ControlServiceChannel.hpp>
#include <aasdk/Channel/Control/IControlServiceChannelEventHandler.hpp>
#include <aasdk/Channel/InputSource/IInputSourceServiceEventHandler.hpp>
#include <aasdk/Channel/InputSource/InputSourceService.hpp>
#include <aasdk/Channel/MediaSink/Audio/Channel/GuidanceAudioChannel.hpp>
#include <aasdk/Channel/MediaSink/Audio/Channel/MediaAudioChannel.hpp>
#include <aasdk/Channel/MediaSink/Audio/Channel/SystemAudioChannel.hpp>
#include <aasdk/Channel/MediaSink/Audio/IAudioMediaSinkServiceEventHandler.hpp>
#include <aasdk/Channel/MediaSink/Video/Channel/VideoChannel.hpp>
#include <aasdk/Channel/MediaSink/Video/IVideoMediaSinkServiceEventHandler.hpp>
#include <aasdk/Channel/MediaSource/Audio/MicrophoneAudioChannel.hpp>
#include <aasdk/Channel/MediaSource/IMediaSourceServiceEventHandler.hpp>
#include <aasdk/Channel/SensorSource/ISensorSourceServiceEventHandler.hpp>
#include <aasdk/Channel/SensorSource/SensorSourceService.hpp>
#include <aasdk/Messenger/Cryptor.hpp>
#include <aasdk/Messenger/MessageInStream.hpp>
#include <aasdk/Messenger/MessageOutStream.hpp>
#include <aasdk/Messenger/Messenger.hpp>
#include <aasdk/TCP/TCPEndpoint.hpp>
#include <aasdk/TCP/TCPWrapper.hpp>
#include <aasdk/Transport/SSLWrapper.hpp>
#include <aasdk/Transport/TCPTransport.hpp>

#include <aap_protobuf/service/control/message/AudioFocusRequestType.pb.h>
#include <aap_protobuf/service/control/message/AudioFocusStateType.pb.h>
#include <aap_protobuf/service/control/message/NavFocusType.pb.h>
#include <aap_protobuf/service/control/message/ServiceDiscoveryResponse.pb.h>
#include <aap_protobuf/service/media/sink/message/KeyCode.pb.h>
#include <aap_protobuf/service/media/sink/message/VideoCodecResolutionType.pb.h>
#include <aap_protobuf/service/media/sink/message/VideoFrameRateType.pb.h>
#include <aap_protobuf/service/sensorsource/message/DrivingStatus.pb.h>
#include <aap_protobuf/service/sensorsource/message/SensorType.pb.h>
#include <aap_protobuf/shared/MessageStatus.pb.h>

#include <boost/endian/conversion.hpp>

#include <atomic>
#include <future>
#include <chrono>
#include <iostream>
#include <mutex>

#include <sys/socket.h>
#include <unistd.h>

namespace aa {

namespace ctl = aap_protobuf::service::control::message;
namespace msg = aap_protobuf::service::media::shared::message;
namespace sinkmsg = aap_protobuf::service::media::sink::message;
namespace srcmsg = aap_protobuf::service::media::source::message;
namespace vidmsg = aap_protobuf::service::media::video::message;
namespace inmsg = aap_protobuf::service::inputsource::message;
namespace sensmsg = aap_protobuf::service::sensorsource::message;
using aap_protobuf::shared::MessageStatus;
using Strand = boost::asio::io_service::strand;
using aasdk::channel::SendPromise;

AudioFormat audioFormat(Stream s)
{
    return s == MediaAudio ? AudioFormat { 48000, 2 } : AudioFormat { 16000, 1 };
}

const std::vector<uint32_t> &supportedKeys()
{
    static const std::vector<uint32_t> keys { KeyHome, KeyBack, KeyCall, KeyEndCall, KeyUp, KeyDown, KeyLeft, KeyRight,
                                              KeyCenter, KeySearch, KeyPlayPause, KeyNext, KeyPrevious, KeyRotary,
                                              KeyNavigation };
    return keys;
}

static uint64_t nowUs()
{
    return uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now().time_since_epoch()).count());
}

static void log(const std::string &text)
{
    std::cerr << "android auto: " << text << std::endl;
}

// A send whose failure goes to the service's error handler.
template <class Self>
SendPromise::Pointer sendPromise(Strand &strand, std::shared_ptr<Self> self)
{
    auto p = SendPromise::defer(strand);
    p->then([]() {}, [self](const aasdk::error::Error &e) { self->onChannelError(e); });
    return p;
}

// ================================================================ services

class Service
{
public:
    virtual ~Service() = default;
    virtual void start() = 0;
    virtual void fill(ctl::ServiceDiscoveryResponse &response) = 0;
};

// ---------------------------------------------------------------- video

class VideoService : public Service, public aasdk::channel::mediasink::video::IVideoMediaSinkServiceEventHandler,
                     public std::enable_shared_from_this<VideoService>
{
public:
    VideoService(boost::asio::io_service &io, aasdk::messenger::IMessenger::Pointer messenger, AaBackend &backend,
                 const Display &display)
        : m_strand(io), m_channel(std::make_shared<aasdk::channel::mediasink::video::channel::VideoChannel>(m_strand, std::move(messenger))),
          m_backend(backend), m_display(display)
    {
    }

    void start() override
    {
        m_strand.dispatch([self = shared_from_this()] { self->m_channel->receive(self); });
    }

    void fill(ctl::ServiceDiscoveryResponse &response) override
    {
        auto *service = response.add_channels();
        service->set_id(int32_t(m_channel->getId()));
        auto *video = service->mutable_media_sink_service();
        video->set_available_type(msg::MediaCodecType::MEDIA_CODEC_VIDEO_H264_BP);
        video->set_available_while_in_call(true);
        auto *config = video->add_video_configs();
        config->set_codec_resolution(sinkmsg::VideoCodecResolutionType(m_display.resolution));
        config->set_frame_rate(m_display.fps >= 60 ? sinkmsg::VideoFrameRateType::VIDEO_FPS_60
                                                   : sinkmsg::VideoFrameRateType::VIDEO_FPS_30);
        config->set_height_margin(uint32_t(m_display.heightMargin));
        config->set_width_margin(uint32_t(m_display.widthMargin));
        config->set_density(uint32_t(m_display.dpi));
    }

    void onChannelOpenRequest(const ctl::ChannelOpenRequest &) override
    {
        ctl::ChannelOpenResponse response;
        response.set_status(MessageStatus::STATUS_SUCCESS);
        m_channel->sendChannelOpenResponse(response, sendPromise(m_strand, shared_from_this()));
        m_channel->receive(shared_from_this());
    }

    void onMediaChannelSetupRequest(const msg::Setup &) override
    {
        msg::Config response;
        response.set_status(msg::Config::STATUS_READY);
        response.set_max_unacked(1);
        response.add_configuration_indices(0);
        auto self = shared_from_this();
        auto p = SendPromise::defer(m_strand);
        p->then([self] { self->sendFocus(); }, [self](const aasdk::error::Error &e) { self->onChannelError(e); });
        m_channel->sendChannelSetupResponse(response, std::move(p));
        m_channel->receive(self);
    }

    void onMediaChannelStartIndication(const msg::Start &indication) override
    {
        m_session = indication.session_id();
        m_backend.projecting();
        m_channel->receive(shared_from_this());
    }

    void onMediaChannelStopIndication(const msg::Stop &) override { m_channel->receive(shared_from_this()); }

    void onMediaWithTimestampIndication(aasdk::messenger::Timestamp::ValueType ts, const aasdk::common::DataConstBuffer &buffer) override
    {
        m_backend.videoData(buffer.cdata, buffer.size, ts);
        srcmsg::Ack ack;
        ack.set_session_id(m_session);
        ack.set_ack(1);
        m_channel->sendMediaAckIndication(ack, sendPromise(m_strand, shared_from_this()));
        m_channel->receive(shared_from_this());
    }

    void onMediaIndication(const aasdk::common::DataConstBuffer &buffer) override { onMediaWithTimestampIndication(0, buffer); }

    void onVideoFocusRequest(const vidmsg::VideoFocusRequestNotification &) override
    {
        sendFocus();
        m_channel->receive(shared_from_this());
    }

    void onChannelError(const aasdk::error::Error &e) override
    {
        if (e.getCode() != aasdk::error::ErrorCode::OPERATION_ABORTED)
            log(std::string("video: ") + e.what());
    }

private:
    void sendFocus()
    {
        vidmsg::VideoFocusNotification focus;
        focus.set_focus(vidmsg::VideoFocusMode::VIDEO_FOCUS_PROJECTED);
        focus.set_unsolicited(false);
        m_channel->sendVideoFocusIndication(focus, sendPromise(m_strand, shared_from_this()));
    }

    Strand m_strand;
    aasdk::channel::mediasink::video::IVideoMediaSinkService::Pointer m_channel;
    AaBackend &m_backend;
    Display m_display;
    int32_t m_session = -1;
};

// ---------------------------------------------------------------- audio out

template <class Channel>
class AudioService : public Service, public aasdk::channel::mediasink::audio::IAudioMediaSinkServiceEventHandler,
                     public std::enable_shared_from_this<AudioService<Channel>>
{
public:
    AudioService(boost::asio::io_service &io, aasdk::messenger::IMessenger::Pointer messenger, AaBackend &backend, Stream stream)
        : m_strand(io), m_channel(std::make_shared<Channel>(m_strand, std::move(messenger))), m_backend(backend), m_stream(stream)
    {
    }

    void start() override
    {
        auto self = this->shared_from_this();
        m_strand.dispatch([self] { self->m_channel->receive(self); });
    }

    void fill(ctl::ServiceDiscoveryResponse &response) override
    {
        auto *service = response.add_channels();
        service->set_id(int32_t(m_channel->getId()));
        auto *audio = service->mutable_media_sink_service();
        audio->set_available_type(msg::MediaCodecType::MEDIA_CODEC_AUDIO_PCM);
        audio->set_audio_type(m_stream == MediaAudio ? sinkmsg::AudioStreamType::AUDIO_STREAM_MEDIA
                              : m_stream == GuidanceAudio ? sinkmsg::AudioStreamType::AUDIO_STREAM_GUIDANCE
                                                          : sinkmsg::AudioStreamType::AUDIO_STREAM_SYSTEM_AUDIO);
        audio->set_available_while_in_call(true);
        const AudioFormat f = audioFormat(m_stream);
        auto *config = audio->add_audio_configs();
        config->set_sampling_rate(uint32_t(f.rate));
        config->set_number_of_bits(16);
        config->set_number_of_channels(uint32_t(f.channels));
    }

    void onChannelOpenRequest(const ctl::ChannelOpenRequest &) override
    {
        ctl::ChannelOpenResponse response;
        response.set_status(MessageStatus::STATUS_SUCCESS);
        m_channel->sendChannelOpenResponse(response, sendPromise(m_strand, this->shared_from_this()));
        m_channel->receive(this->shared_from_this());
    }

    void onMediaChannelSetupRequest(const msg::Setup &) override
    {
        msg::Config response;
        response.set_status(msg::Config::STATUS_READY);
        response.set_max_unacked(1);
        response.add_configuration_indices(0);
        m_channel->sendChannelSetupResponse(response, sendPromise(m_strand, this->shared_from_this()));
        m_channel->receive(this->shared_from_this());
    }

    void onMediaChannelStartIndication(const msg::Start &indication) override
    {
        m_session = indication.session_id();
        m_backend.audioStart(m_stream);
        m_channel->receive(this->shared_from_this());
    }

    void onMediaChannelStopIndication(const msg::Stop &) override
    {
        m_session = -1;
        m_backend.audioStop(m_stream);
        m_channel->receive(this->shared_from_this());
    }

    void onMediaWithTimestampIndication(aasdk::messenger::Timestamp::ValueType, const aasdk::common::DataConstBuffer &buffer) override
    {
        m_backend.audioData(m_stream, buffer.cdata, buffer.size);
        srcmsg::Ack ack;
        ack.set_session_id(m_session);
        ack.set_ack(1);
        m_channel->sendMediaAckIndication(ack, sendPromise(m_strand, this->shared_from_this()));
        m_channel->receive(this->shared_from_this());
    }

    void onMediaIndication(const aasdk::common::DataConstBuffer &buffer) override { onMediaWithTimestampIndication(0, buffer); }

    void onChannelError(const aasdk::error::Error &e) override
    {
        if (e.getCode() != aasdk::error::ErrorCode::OPERATION_ABORTED)
            log(std::string("audio: ") + e.what());
    }

private:
    Strand m_strand;
    std::shared_ptr<Channel> m_channel;
    AaBackend &m_backend;
    Stream m_stream;
    int32_t m_session = -1;
};

// ---------------------------------------------------------------- microphone

class MicrophoneService : public Service, public aasdk::channel::mediasource::IMediaSourceServiceEventHandler,
                          public std::enable_shared_from_this<MicrophoneService>
{
public:
    MicrophoneService(boost::asio::io_service &io, aasdk::messenger::IMessenger::Pointer messenger, AaBackend &backend)
        : m_strand(io), m_channel(std::make_shared<aasdk::channel::mediasource::audio::MicrophoneAudioChannel>(m_strand, std::move(messenger))),
          m_backend(backend)
    {
    }

    void start() override
    {
        m_strand.dispatch([self = shared_from_this()] { self->m_channel->receive(self); });
    }

    void fill(ctl::ServiceDiscoveryResponse &response) override
    {
        auto *service = response.add_channels();
        service->set_id(int32_t(m_channel->getId()));
        auto *mic = service->mutable_media_source_service();
        mic->set_available_type(msg::MediaCodecType::MEDIA_CODEC_AUDIO_PCM);
        auto *config = mic->mutable_audio_config();
        config->set_sampling_rate(16000);
        config->set_number_of_bits(16);
        config->set_number_of_channels(1);
    }

    void onChannelOpenRequest(const ctl::ChannelOpenRequest &) override
    {
        ctl::ChannelOpenResponse response;
        response.set_status(MessageStatus::STATUS_SUCCESS);
        m_channel->sendChannelOpenResponse(response, sendPromise(m_strand, shared_from_this()));
        m_channel->receive(shared_from_this());
    }

    void onMediaChannelSetupRequest(const msg::Setup &) override
    {
        msg::Config response;
        response.set_status(msg::Config::STATUS_READY);
        response.set_max_unacked(1);
        response.add_configuration_indices(0);
        m_channel->sendChannelSetupResponse(response, sendPromise(m_strand, shared_from_this()));
        m_channel->receive(shared_from_this());
    }

    void onMediaSourceOpenRequest(const srcmsg::MicrophoneRequest &request) override
    {
        m_open = request.open();
        m_backend.microphone(m_open);
        if (m_open) {
            srcmsg::MicrophoneResponse response;
            response.set_session_id(m_session);
            response.set_status(MessageStatus::STATUS_SUCCESS);
            m_channel->sendMicrophoneOpenResponse(response, sendPromise(m_strand, shared_from_this()));
        }
        m_channel->receive(shared_from_this());
    }

    void onMediaChannelAckIndication(const srcmsg::Ack &) override { m_channel->receive(shared_from_this()); }

    void onChannelError(const aasdk::error::Error &e) override
    {
        if (e.getCode() != aasdk::error::ErrorCode::OPERATION_ABORTED)
            log(std::string("microphone: ") + e.what());
    }

    void send(std::vector<uint8_t> pcm)
    {
        m_strand.dispatch([self = shared_from_this(), pcm = std::move(pcm)]() mutable {
            if (!self->m_open)
                return;
            aasdk::common::Data data(pcm.begin(), pcm.end());
            self->m_channel->sendMediaSourceWithTimestampIndication(nowUs(), data, sendPromise(self->m_strand, self));
        });
    }

private:
    Strand m_strand;
    aasdk::channel::mediasource::IMediaSourceService::Pointer m_channel;
    AaBackend &m_backend;
    bool m_open = false;
    int32_t m_session = 0;
};

// ---------------------------------------------------------------- RT3 keys and knob

class InputService : public Service, public aasdk::channel::inputsource::IInputSourceServiceEventHandler,
                     public std::enable_shared_from_this<InputService>
{
public:
    InputService(boost::asio::io_service &io, aasdk::messenger::IMessenger::Pointer messenger)
        : m_strand(io), m_channel(std::make_shared<aasdk::channel::inputsource::InputSourceService>(m_strand, std::move(messenger)))
    {
    }

    void start() override
    {
        m_strand.dispatch([self = shared_from_this()] { self->m_channel->receive(self); });
    }

    void fill(ctl::ServiceDiscoveryResponse &response) override
    {
        auto *service = response.add_channels();
        service->set_id(int32_t(m_channel->getId()));
        auto *input = service->mutable_input_source_service();
        for (uint32_t k : supportedKeys())
            input->add_keycodes_supported(int32_t(k));
    }

    void onChannelOpenRequest(const ctl::ChannelOpenRequest &) override
    {
        ctl::ChannelOpenResponse response;
        response.set_status(MessageStatus::STATUS_SUCCESS);
        m_channel->sendChannelOpenResponse(response, sendPromise(m_strand, shared_from_this()));
        m_channel->receive(shared_from_this());
    }

    void onKeyBindingRequest(const sinkmsg::KeyBindingRequest &) override
    {
        sinkmsg::KeyBindingResponse response;
        response.set_status(MessageStatus::STATUS_SUCCESS);
        m_channel->sendKeyBindingResponse(response, sendPromise(m_strand, shared_from_this()));
        m_bound = true;
        m_channel->receive(shared_from_this());
    }

    void onChannelError(const aasdk::error::Error &e) override
    {
        if (e.getCode() != aasdk::error::ErrorCode::OPERATION_ABORTED)
            log(std::string("input: ") + e.what());
    }

    void key(uint32_t code, bool down)
    {
        m_strand.dispatch([self = shared_from_this(), code, down] {
            inmsg::InputReport report;
            report.set_timestamp(nowUs());
            auto *k = report.mutable_key_event()->add_keys();
            k->set_keycode(code);
            k->set_down(down);
            k->set_metastate(0);
            k->set_longpress(false);
            self->m_channel->sendInputReport(report, sendPromise(self->m_strand, self));
        });
    }

    void rotate(int delta)
    {
        m_strand.dispatch([self = shared_from_this(), delta] {
            inmsg::InputReport report;
            report.set_timestamp(nowUs());
            auto *r = report.mutable_relative_event()->add_data();
            r->set_keycode(KeyRotary);
            r->set_delta(delta);
            self->m_channel->sendInputReport(report, sendPromise(self->m_strand, self));
        });
    }

private:
    Strand m_strand;
    aasdk::channel::inputsource::IInputSourceService::Pointer m_channel;
    bool m_bound = false;
};

// ---------------------------------------------------------------- sensors: driving and night

class SensorService : public Service, public aasdk::channel::sensorsource::ISensorSourceServiceEventHandler,
                      public std::enable_shared_from_this<SensorService>
{
public:
    SensorService(boost::asio::io_service &io, aasdk::messenger::IMessenger::Pointer messenger)
        : m_strand(io), m_channel(std::make_shared<aasdk::channel::sensorsource::SensorSourceService>(m_strand, std::move(messenger)))
    {
    }

    void start() override
    {
        m_strand.dispatch([self = shared_from_this()] { self->m_channel->receive(self); });
    }

    void fill(ctl::ServiceDiscoveryResponse &response) override
    {
        auto *service = response.add_channels();
        service->set_id(int32_t(m_channel->getId()));
        auto *sensors = service->mutable_sensor_source_service();
        sensors->add_sensors()->set_sensor_type(sensmsg::SensorType::SENSOR_DRIVING_STATUS_DATA);
        sensors->add_sensors()->set_sensor_type(sensmsg::SensorType::SENSOR_NIGHT_MODE);
    }

    void onChannelOpenRequest(const ctl::ChannelOpenRequest &) override
    {
        ctl::ChannelOpenResponse response;
        response.set_status(MessageStatus::STATUS_SUCCESS);
        m_channel->sendChannelOpenResponse(response, sendPromise(m_strand, shared_from_this()));
        m_channel->receive(shared_from_this());
    }

    void onSensorStartRequest(const sensmsg::SensorRequest &request) override
    {
        sensmsg::SensorStartResponseMessage response;
        response.set_status(MessageStatus::STATUS_SUCCESS);
        auto self = shared_from_this();
        const auto type = request.type();
        auto p = SendPromise::defer(m_strand);
        p->then([self, type] {
                    if (type == sensmsg::SensorType::SENSOR_DRIVING_STATUS_DATA)
                        self->sendDriving();
                    else if (type == sensmsg::SensorType::SENSOR_NIGHT_MODE) {
                        self->m_nightStarted = true;
                        self->sendNight();
                    }
                },
                [self](const aasdk::error::Error &e) { self->onChannelError(e); });
        m_channel->sendSensorStartResponse(response, std::move(p));
        m_channel->receive(self);
    }

    void onChannelError(const aasdk::error::Error &e) override
    {
        if (e.getCode() != aasdk::error::ErrorCode::OPERATION_ABORTED)
            log(std::string("sensors: ") + e.what());
    }

    void setNight(bool night)
    {
        m_strand.dispatch([self = shared_from_this(), night] {
            if (self->m_night == night)
                return;
            self->m_night = night;
            if (self->m_nightStarted)
                self->sendNight();
        });
    }

private:
    void sendDriving()
    {
        sensmsg::SensorBatch batch;
        // the head unit does not limit the phone; the driver decides, as with the radio
        batch.add_driving_status_data()->set_status(sensmsg::DrivingStatus::DRIVE_STATUS_UNRESTRICTED);
        m_channel->sendSensorEventIndication(batch, sendPromise(m_strand, shared_from_this()));
    }

    void sendNight()
    {
        sensmsg::SensorBatch batch;
        batch.add_night_mode_data()->set_night_mode(m_night);
        m_channel->sendSensorEventIndication(batch, sendPromise(m_strand, shared_from_this()));
    }

    Strand m_strand;
    aasdk::channel::sensorsource::ISensorSourceService::Pointer m_channel;
    bool m_night = false;
    bool m_nightStarted = false;
};

// ================================================================ the session (control channel)

class Session : public aasdk::channel::control::IControlServiceChannelEventHandler, public std::enable_shared_from_this<Session>
{
public:
    Session(boost::asio::io_service &io, int fd, AaBackend &backend, const Display &display, const std::string &carName)
        : m_io(io), m_strand(io), m_backend(backend), m_carName(carName), m_pingTimer(io)
    {
        // the phone's TCP connection, taken over from Qt
        sockaddr_storage addr {};
        socklen_t len = sizeof addr;
        ::getsockname(fd, reinterpret_cast<sockaddr *>(&addr), &len);
        auto socket = std::make_shared<boost::asio::ip::tcp::socket>(io);
        socket->assign(addr.ss_family == AF_INET6 ? boost::asio::ip::tcp::v6() : boost::asio::ip::tcp::v4(), fd);
        auto endpoint = std::make_shared<aasdk::tcp::TCPEndpoint>(m_tcp, std::move(socket));
        m_transport = std::make_shared<aasdk::transport::TCPTransport>(io, std::move(endpoint));

        m_cryptor = std::make_shared<aasdk::messenger::Cryptor>(std::make_shared<aasdk::transport::SSLWrapper>());
        m_cryptor->init();
        m_messenger = std::make_shared<aasdk::messenger::Messenger>(
            io, std::make_shared<aasdk::messenger::MessageInStream>(io, m_transport, m_cryptor),
            std::make_shared<aasdk::messenger::MessageOutStream>(io, m_transport, m_cryptor));
        m_control = std::make_shared<aasdk::channel::control::ControlServiceChannel>(m_strand, m_messenger);

        m_video = std::make_shared<VideoService>(io, m_messenger, backend, display);
        m_input = std::make_shared<InputService>(io, m_messenger);
        m_mic = std::make_shared<MicrophoneService>(io, m_messenger, backend);
        m_sensors = std::make_shared<SensorService>(io, m_messenger);
        m_services = {
            m_video,
            std::make_shared<AudioService<aasdk::channel::mediasink::audio::channel::MediaAudioChannel>>(io, m_messenger, backend, MediaAudio),
            std::make_shared<AudioService<aasdk::channel::mediasink::audio::channel::GuidanceAudioChannel>>(io, m_messenger, backend, GuidanceAudio),
            std::make_shared<AudioService<aasdk::channel::mediasink::audio::channel::SystemAudioChannel>>(io, m_messenger, backend, SystemAudio),
            m_mic, m_input, m_sensors,
        };
    }

    void start()
    {
        m_strand.dispatch([self = shared_from_this()] {
            for (auto &s : self->m_services)
                s->start();
            self->m_control->sendVersionRequest(sendPromise(self->m_strand, self));
            self->m_control->receive(self);
            self->schedulePing();
        });
    }

    // Ends the session from our side: says bye-bye to the phone, then closes
    // the connection. The future is ready once the connection is closed.
    std::shared_future<void> stop()
    {
        auto done = std::make_shared<std::promise<void>>();
        std::shared_future<void> result = done->get_future().share();
        if (m_stopping.exchange(true)) {
            done->set_value();
            return result;
        }
        m_strand.dispatch([self = shared_from_this(), done] {
            boost::system::error_code ec;
            self->m_pingTimer.cancel(ec);
            auto close = [self, done] {
                self->m_messenger->stop();
                self->m_transport->stop();
                self->m_cryptor->deinit();
                done->set_value();
            };
            if (self->m_ended) {          // the phone is already gone
                close();
                return;
            }
            ctl::ByeByeRequest bye;
            bye.set_reason(ctl::ByeByeReason::USER_SELECTION);
            auto p = SendPromise::defer(self->m_strand);
            p->then(close, [close](const aasdk::error::Error &) { close(); });
            self->m_control->sendShutdownRequest(bye, std::move(p));
        });
        return result;
    }

    // ---- start-up

    void onVersionResponse(uint16_t major, uint16_t minor, aap_protobuf::shared::MessageStatus status) override
    {
        // aasdk passes the two numbers as they are on the wire (big-endian)
        log("phone protocol " + std::to_string(boost::endian::big_to_native(major)) + "." +
            std::to_string(boost::endian::big_to_native(minor)));
        if (status == MessageStatus::STATUS_NO_COMPATIBLE_VERSION) {
            end("the phone's Android Auto version is not compatible");
            return;
        }
        try {
            m_cryptor->doHandshake();
            m_control->sendHandshake(m_cryptor->readHandshakeBuffer(), sendPromise(m_strand, shared_from_this()));
            m_control->receive(shared_from_this());
        } catch (const aasdk::error::Error &e) {
            onChannelError(e);
        }
    }

    void onHandshake(const aasdk::common::DataConstBuffer &payload) override
    {
        try {
            m_cryptor->writeHandshakeBuffer(payload);
            if (!m_cryptor->doHandshake()) {
                m_control->sendHandshake(m_cryptor->readHandshakeBuffer(), sendPromise(m_strand, shared_from_this()));
            } else {
                ctl::AuthResponse auth;
                auth.set_status(MessageStatus::STATUS_SUCCESS);
                m_control->sendAuthComplete(auth, sendPromise(m_strand, shared_from_this()));
            }
            m_control->receive(shared_from_this());
        } catch (const aasdk::error::Error &e) {
            onChannelError(e);
        }
    }

    void onServiceDiscoveryRequest(const ctl::ServiceDiscoveryRequest &request) override
    {
        log("phone: " + request.device_name() + " (" + request.label_text() + ")");
        ctl::ServiceDiscoveryResponse response;
        fillDiscovery(response);
        m_control->sendServiceDiscoveryResponse(response, sendPromise(m_strand, shared_from_this()));
        m_control->receive(shared_from_this());
    }

    void fillDiscovery(ctl::ServiceDiscoveryResponse &response) const
    {
        response.set_driver_position(ctl::DriverPosition::DRIVER_POSITION_LEFT);
        response.set_display_name(m_carName);
        response.set_probe_for_support(false);
        auto *ping = response.mutable_connection_configuration()->mutable_ping_configuration();
        ping->set_tracked_ping_count(5);
        ping->set_timeout_ms(3000);
        ping->set_interval_ms(1000);
        ping->set_high_latency_threshold_ms(200);
        auto *info = response.mutable_headunit_info();
        info->set_make("Citroen");
        info->set_model("C5");
        info->set_year("2006");
        info->set_vehicle_id("rt3ui");
        info->set_head_unit_make("DIY");
        info->set_head_unit_model("RT3 replacement");
        info->set_head_unit_software_build("1");
        info->set_head_unit_software_version("0.1");
        for (auto &s : m_services)
            s->fill(response);
    }

    // ---- while running

    void onAudioFocusRequest(const ctl::AudioFocusRequest &request) override
    {
        using T = ctl::AudioFocusRequestType;
        using S = ctl::AudioFocusStateType;
        ctl::AudioFocusNotification response;
        switch (request.audio_focus_type()) {
        case T::AUDIO_FOCUS_RELEASE: response.set_focus_state(S::AUDIO_FOCUS_STATE_LOSS); break;
        case T::AUDIO_FOCUS_GAIN: response.set_focus_state(S::AUDIO_FOCUS_STATE_GAIN); break;
        default: response.set_focus_state(S::AUDIO_FOCUS_STATE_GAIN_TRANSIENT); break;
        }
        response.set_unsolicited(false);
        m_control->sendAudioFocusResponse(response, sendPromise(m_strand, shared_from_this()));
        m_control->receive(shared_from_this());
    }

    void onNavigationFocusRequest(const ctl::NavFocusRequestNotification &) override
    {
        ctl::NavFocusNotification response;
        response.set_focus_type(ctl::NavFocusType::NAV_FOCUS_PROJECTED);
        m_control->sendNavigationFocusResponse(response, sendPromise(m_strand, shared_from_this()));
        m_control->receive(shared_from_this());
    }

    void onVoiceSessionRequest(const ctl::VoiceSessionNotification &) override { m_control->receive(shared_from_this()); }
    void onBatteryStatusNotification(const ctl::BatteryStatusNotification &) override { m_control->receive(shared_from_this()); }

    void onPingRequest(const ctl::PingRequest &request) override
    {
        ctl::PingResponse response;
        response.set_timestamp(request.timestamp());
        m_control->sendPingResponse(response, sendPromise(m_strand, shared_from_this()));
        m_control->receive(shared_from_this());
    }

    void onPingResponse(const ctl::PingResponse &) override
    {
        m_missedPings = 0;
        m_control->receive(shared_from_this());
    }

    void onByeByeRequest(const ctl::ByeByeRequest &) override
    {
        ctl::ByeByeResponse response;
        auto self = shared_from_this();
        auto p = SendPromise::defer(m_strand);
        p->then([self] { self->end("the phone ended Android Auto"); },
                [self](const aasdk::error::Error &e) { self->onChannelError(e); });
        m_control->sendShutdownResponse(response, std::move(p));
    }

    void onByeByeResponse(const ctl::ByeByeResponse &) override { end("Android Auto ended"); }

    void onChannelError(const aasdk::error::Error &e) override
    {
        if (e.getCode() == aasdk::error::ErrorCode::OPERATION_ABORTED || m_stopping)
            return;
        end(e.what());
    }

    // ---- from the app

    void key(uint32_t code, bool down) { m_input->key(code, down); }
    void rotate(int delta) { m_input->rotate(delta); }
    void microphoneData(std::vector<uint8_t> pcm) { m_mic->send(std::move(pcm)); }
    void setNight(bool night) { m_sensors->setNight(night); }

private:
    void schedulePing()
    {
        m_pingTimer.expires_from_now(boost::posix_time::milliseconds(1000));
        m_pingTimer.async_wait(m_strand.wrap([self = shared_from_this()](const boost::system::error_code &ec) {
            if (ec || self->m_stopping)
                return;
            if (++self->m_missedPings > 5) {
                self->end("the phone stopped answering");
                return;
            }
            ctl::PingRequest ping;
            ping.set_timestamp(int64_t(nowUs()));
            self->m_control->sendPingRequest(ping, sendPromise(self->m_strand, self));
            self->schedulePing();
        }));
    }

    void end(const std::string &reason)
    {
        if (m_ended.exchange(true))
            return;
        log("ended: " + reason);
        m_backend.ended(reason);
    }

    boost::asio::io_service &m_io;
    Strand m_strand;
    AaBackend &m_backend;
    std::string m_carName;
    aasdk::tcp::TCPWrapper m_tcp;
    aasdk::transport::ITransport::Pointer m_transport;
    aasdk::messenger::ICryptor::Pointer m_cryptor;
    aasdk::messenger::IMessenger::Pointer m_messenger;
    aasdk::channel::control::IControlServiceChannel::Pointer m_control;
    std::shared_ptr<VideoService> m_video;
    std::shared_ptr<InputService> m_input;
    std::shared_ptr<MicrophoneService> m_mic;
    std::shared_ptr<SensorService> m_sensors;
    std::vector<std::shared_ptr<Service>> m_services;
    boost::asio::deadline_timer m_pingTimer;
    int m_missedPings = 0;
    std::atomic<bool> m_stopping { false };
    std::atomic<bool> m_ended { false };
};

// ================================================================ AaSession

AaSession::AaSession(boost::asio::io_service &io, int socketFd, AaBackend &backend, const Display &display,
                     const std::string &carName)
    : m_session(std::make_shared<Session>(io, socketFd, backend, display, carName))
{
}

AaSession::~AaSession()
{
    stop();
}

void AaSession::start() { m_session->start(); }
// Waits (at most 1.5 s) until the bye-bye is sent and the connection closed,
// so the phone knows at once; called from the Qt thread, never from aasdk's.
void AaSession::stop()
{
    m_session->stop().wait_for(std::chrono::milliseconds(1500));
}
void AaSession::key(uint32_t code, bool down) { m_session->key(code, down); }
void AaSession::rotate(int delta) { m_session->rotate(delta); }
void AaSession::microphoneData(std::vector<uint8_t> pcm) { m_session->microphoneData(std::move(pcm)); }
void AaSession::setNight(bool night) { m_session->setNight(night); }

std::string AaSession::serviceDiscoveryText() const
{
    ctl::ServiceDiscoveryResponse response;
    m_session->fillDiscovery(response);
    return response.DebugString();
}

} // namespace aa
