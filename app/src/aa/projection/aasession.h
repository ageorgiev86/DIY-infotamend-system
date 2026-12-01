#pragma once

#include <boost/asio.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// The Android Auto session with the phone, on top of aasdk: start-up (version,
// TLS, service list), then the services this head unit offers. Everything here
// runs on aasdk's I/O threads; the app gets the media through AaBackend and
// sends input through the AaSession methods (safe from any thread).
namespace aa {

enum Stream { MediaAudio = 0, GuidanceAudio = 1, SystemAudio = 2 };

struct AudioFormat {
    int rate;
    int channels;
};
AudioFormat audioFormat(Stream s);

class AaBackend
{
public:
    virtual ~AaBackend() = default;
    virtual void videoData(const uint8_t *data, size_t size, uint64_t timestampUs) = 0;
    virtual void audioStart(Stream stream) = 0;
    virtual void audioData(Stream stream, const uint8_t *data, size_t size) = 0;
    virtual void audioStop(Stream stream) = 0;
    virtual void microphone(bool open) = 0;
    virtual void projecting() = 0;                   // the phone's picture is on its way
    virtual void ended(const std::string &reason) = 0;
};

struct Display {
    int resolution = 1;      // VideoCodecResolutionType: 1 = 800x480, 2 = 1280x720
    int fps = 30;            // 30 or 60
    int heightMargin = 0;    // pixels the phone keeps empty (top + bottom)
    int widthMargin = 0;
    int dpi = 140;
};

// Android key codes the head unit sends (KeyCode.proto)
enum Key : uint32_t {
    KeyHome = 3, KeyBack = 4, KeyCall = 5, KeyEndCall = 6,
    KeyUp = 19, KeyDown = 20, KeyLeft = 21, KeyRight = 22, KeyCenter = 23,
    KeySearch = 84, KeyPlayPause = 85, KeyNext = 87, KeyPrevious = 88,
    KeyRotary = 65536, KeyNavigation = 65538
};
const std::vector<uint32_t> &supportedKeys();

class Session;

// Owns the aasdk objects for one phone connection.
class AaSession
{
public:
    AaSession(boost::asio::io_service &io, int socketFd, AaBackend &backend, const Display &display,
              const std::string &carName);
    ~AaSession();

    void start();
    void stop();

    void key(uint32_t code, bool down);
    void rotate(int delta);
    void microphoneData(std::vector<uint8_t> pcm);
    void setNight(bool night);

    // what the head unit tells the phone about itself (for tests)
    std::string serviceDiscoveryText() const;

private:
    std::shared_ptr<Session> m_session;
};

} // namespace aa
