#pragma once

#include <atomic>
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

#include <jack/jack.h>

#include "groovebox/audio/AudioProcessor.hpp"
#include "groovebox/audio/MidiInputProcessor.hpp"

namespace groovebox::audio {

class JackAudioBackend final {
public:
    struct CaptureSource final {
        std::string name;
        std::string left;
        std::string right;
    };
    enum class CaptureState : std::uint8_t { Idle, Recording, StopRequested, Finished };
    explicit JackAudioBackend(
        AudioProcessor* processor = nullptr,
        MidiInputProcessor* midiProcessor = nullptr) noexcept;
    ~JackAudioBackend();

    JackAudioBackend(const JackAudioBackend&) = delete;
    JackAudioBackend& operator=(const JackAudioBackend&) = delete;
    JackAudioBackend(JackAudioBackend&&) = delete;
    JackAudioBackend& operator=(JackAudioBackend&&) = delete;

    bool open(std::string& errorMessage);
    bool activate(std::string& errorMessage);
    void close() noexcept;

    void connectToPhysicalPlayback(std::ostream& output);
    bool connectMidiInput(
        std::ostream& output,
        const std::string& preferredPortSubstring = "Arturia MiniLab");
    [[nodiscard]] std::vector<CaptureSource> listCaptureSources() const;
    bool connectCaptureSource(const CaptureSource& source, std::string& errorMessage);
    void setCaptureGainPermille(std::uint16_t gainPermille) noexcept;
    bool setInputMonitoring(bool enabled) noexcept;
    [[nodiscard]] std::uint16_t inputPeakPermille() const noexcept;
    bool startCapture(float* interleaved, std::uint32_t capacityFrames) noexcept;
    void stopCapture() noexcept;
    void releaseCapture() noexcept;
    [[nodiscard]] CaptureState captureState() const noexcept;
    [[nodiscard]] std::uint32_t capturedFrames() const noexcept;
    void printLatency(std::ostream& output) const;

    [[nodiscard]] std::uint32_t sampleRate() const noexcept;
    [[nodiscard]] std::uint32_t advertisedBufferSize() const noexcept;
    [[nodiscard]] std::uint64_t callbackCount() const noexcept;
    [[nodiscard]] std::uint64_t processedFrames() const noexcept;
    [[nodiscard]] std::uint64_t xrunCount() const noexcept;
    [[nodiscard]] std::uint32_t lastCallbackFrames() const noexcept;
    [[nodiscard]] std::uint32_t minimumCallbackFrames() const noexcept;
    [[nodiscard]] std::uint32_t maximumCallbackFrames() const noexcept;
    [[nodiscard]] float serverCpuLoad() const noexcept;
    [[nodiscard]] bool serverWasShutdown() const noexcept;

private:
    static int processCallback(jack_nframes_t frameCount, void* context) noexcept;
    static int xrunCallback(void* context) noexcept;
    static int sampleRateCallback(jack_nframes_t sampleRate, void* context) noexcept;
    static int bufferSizeCallback(jack_nframes_t bufferSize, void* context) noexcept;
    static void shutdownCallback(void* context) noexcept;

    int process(jack_nframes_t frameCount) noexcept;
    void captureInput(jack_nframes_t frameCount) noexcept;
    void mixInputMonitor(jack_nframes_t frameCount, float* left, float* right) noexcept;

    AudioProcessor* processor_{nullptr};
    MidiInputProcessor* midiProcessor_{nullptr};
    jack_client_t* client_{nullptr};
    jack_port_t* outputLeft_{nullptr};
    jack_port_t* outputRight_{nullptr};
    jack_port_t* midiInput_{nullptr};
    jack_port_t* captureLeft_{nullptr};
    jack_port_t* captureRight_{nullptr};
    std::string connectedCaptureLeft_;
    std::string connectedCaptureRight_;
    float* captureBuffer_{nullptr};
    std::uint32_t captureCapacityFrames_{0U};
    std::atomic<std::uint32_t> capturedFrames_{0U};
    std::atomic<CaptureState> captureState_{CaptureState::Idle};
    std::atomic<std::uint16_t> captureGainPermille_{0U};
    std::atomic<std::uint16_t> inputPeakPermille_{0U};
    std::atomic<bool> captureSourceConnected_{false};
    std::atomic<bool> sourceIsMonitor_{false};
    std::atomic<bool> inputMonitoring_{false};
    bool active_{false};

    std::atomic<std::uint32_t> sampleRate_{0};
    std::atomic<std::uint32_t> advertisedBufferSize_{0};
    std::atomic<std::uint64_t> callbackCount_{0};
    std::atomic<std::uint64_t> processedFrames_{0};
    std::atomic<std::uint64_t> xrunCount_{0};
    std::atomic<std::uint32_t> lastCallbackFrames_{0};
    std::atomic<std::uint32_t> minimumCallbackFrames_{0};
    std::atomic<std::uint32_t> maximumCallbackFrames_{0};
    std::atomic<bool> serverShutdown_{false};
};

} // namespace groovebox::audio
