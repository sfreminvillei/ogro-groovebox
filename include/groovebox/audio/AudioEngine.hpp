#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "groovebox/audio/AudioProcessor.hpp"
#include "groovebox/core/SpscQueue.hpp"
#include "groovebox/sampler/SampleData.hpp"
#include "groovebox/sequencer/StepSequencer.hpp"

namespace groovebox::audio {

class AudioEngine final : public AudioProcessor {
public:
    static constexpr std::size_t kMaximumPads = 16U;
    static constexpr std::size_t kVoiceCount = 16U;
    static constexpr std::uint16_t kRegionResolution = 65535U;

    enum class PlaybackMode : std::uint8_t {
        OneShot,
        Toggle,
        Gate,
        Loop
    };

    explicit AudioEngine(
        const std::vector<sampler::SampleData>& samples) noexcept;

    void setOutputSampleRate(std::uint32_t sampleRate) noexcept;
    bool triggerPad(
        std::size_t padIndex,
        std::uint8_t velocity = 127U) noexcept;
    bool triggerPadFromAudioThread(
        std::size_t padIndex,
        std::uint8_t velocity) noexcept;
    bool toggleSequencerStep(std::size_t padIndex, std::size_t stepIndex) noexcept;
    bool clearSequencerPad(std::size_t padIndex) noexcept;
    bool setSequencerRunning(bool running) noexcept;
    bool setSequencerTempo(std::uint16_t beatsPerMinute) noexcept;
    bool rewindSequencer() noexcept;
    bool stopSequencer() noexcept;
    bool panic() noexcept;
    bool stopPad(std::size_t padIndex) noexcept;
    bool releasePad(std::size_t padIndex) noexcept;
    bool releasePadFromAudioThread(std::size_t padIndex) noexcept;
    bool setPadRegion(
        std::size_t padIndex,
        std::uint16_t startPermille,
        std::uint16_t endPermille) noexcept;
    bool setPadPlaybackMode(
        std::size_t padIndex,
        PlaybackMode mode) noexcept;
    bool setPadEnvelope(
        std::size_t padIndex,
        std::uint16_t attackMs,
        std::uint16_t sustainPermille,
        std::uint16_t releaseMs) noexcept;
    bool setPadMixer(std::size_t padIndex, std::uint16_t volumePermille,
                     std::int16_t panPercent, std::int16_t pitchSemitones) noexcept;
    void resetAfterSampleReload(std::size_t padIndex) noexcept;

    void process(
        float* outputLeft,
        float* outputRight,
        std::uint32_t frameCount) noexcept override;

    [[nodiscard]] std::uint64_t acceptedTriggerCount() const noexcept;
    [[nodiscard]] std::uint64_t droppedTriggerCount() const noexcept;
    [[nodiscard]] std::uint64_t voiceStealCount() const noexcept;
    [[nodiscard]] std::uint32_t activeVoiceCount() const noexcept;
    [[nodiscard]] std::uint32_t peakActiveVoiceCount() const noexcept;
    [[nodiscard]] std::uint64_t sequencerTriggerCount() const noexcept;
    [[nodiscard]] std::uint64_t sequencerStepCount() const noexcept;
    [[nodiscard]] std::uint64_t droppedCommandCount() const noexcept;
    [[nodiscard]] std::uint16_t sequencerTempo() const noexcept;
    [[nodiscard]] std::uint8_t sequencerCurrentStep() const noexcept;
    [[nodiscard]] bool sequencerIsRunning() const noexcept;
    [[nodiscard]] std::uint16_t activePadMask() const noexcept;
    [[nodiscard]] std::uint16_t padPlayheadPosition(std::size_t padIndex) const noexcept;
    [[nodiscard]] PlaybackMode padPlaybackMode(std::size_t padIndex) const noexcept;

private:
    enum class CommandType : std::uint8_t {
        TriggerPad,
        ToggleStep,
        ClearPad,
        SetRunning,
        SetTempo,
        Rewind,
        StopSequencer,
        Panic,
        StopPad,
        ReleasePad,
        SetRegion,
        SetPlaybackMode,
        SetEnvelope,
        SetMixer
    };

    struct EngineCommand final {
        CommandType type{CommandType::TriggerPad};
        std::uint8_t primary{0U};
        std::uint8_t secondary{0U};
        std::uint16_t value{0U};
        std::uint16_t secondValue{0U};
        std::uint16_t thirdValue{0U};
    };

    struct Voice final {
        const sampler::SampleData* sample{nullptr};
        double sourcePosition{0.0};
        double sourceIncrement{1.0};
        float gain{1.0F};
        std::uint64_t age{0};
        std::uint64_t endFrame{0U};
        std::uint64_t startFrame{0U};
        std::uint8_t padIndex{0U};
        bool fromSequencer{false};
        bool loop{false};
        bool active{false};
        bool releasing{false};
        std::uint32_t attackFrames{0U};
        std::uint32_t releaseFrames{0U};
        std::uint32_t elapsedFrames{0U};
        std::uint32_t releaseRemaining{0U};
        float sustainLevel{1.0F};
        float releaseStartGain{1.0F};
    };

    struct PadConfiguration final {
        std::uint16_t startPermille{0U};
        std::uint16_t endPermille{kRegionResolution};
        PlaybackMode mode{PlaybackMode::Toggle};
        std::uint16_t attackMs{0U};
        std::uint16_t sustainPermille{1000U};
        std::uint16_t releaseMs{0U};
        std::uint16_t volumePermille{1000U};
        std::int16_t panPercent{0};
        std::int16_t pitchSemitones{0};
    };

    void handleTrigger(
        std::size_t padIndex,
        std::uint8_t velocity,
        bool fromSequencer) noexcept;
    void startVoice(
        std::size_t padIndex,
        std::uint8_t velocity,
        bool fromSequencer) noexcept;
    void stopVoicesForPad(std::size_t padIndex) noexcept;
    void releaseVoicesForPad(std::size_t padIndex) noexcept;
    void stopSequencerVoices() noexcept;
    void stopAllVoices() noexcept;
    [[nodiscard]] bool padHasActiveVoice(std::size_t padIndex) const noexcept;
    bool enqueueCommand(const EngineCommand& command) noexcept;
    void consumeCommands() noexcept;
    Voice& selectVoice() noexcept;
    static float clampSample(float value) noexcept;
    static float sampleAt(
        const sampler::SampleData& sample,
        std::uint64_t frame,
        std::uint32_t channel) noexcept;
    void publishVoiceCounts() noexcept;

    const std::vector<sampler::SampleData>& samples_;
    core::SpscQueue<EngineCommand, 256U> commands_;
    std::array<Voice, kVoiceCount> voices_{};
    std::array<PadConfiguration, kMaximumPads> padConfigurations_{};
    std::array<double, 49U> pitchRatios_{};
    sequencer::StepSequencer sequencer_;
    std::uint32_t outputSampleRate_{48000U};
    std::uint64_t nextVoiceAge_{1U};
    std::atomic<std::uint64_t> acceptedTriggers_{0};
    std::atomic<std::uint64_t> droppedTriggers_{0};
    std::atomic<std::uint64_t> voiceSteals_{0};
    std::atomic<std::uint32_t> activeVoices_{0};
    std::atomic<std::uint32_t> peakActiveVoices_{0};
    std::atomic<std::uint64_t> sequencerTriggers_{0U};
    std::atomic<std::uint64_t> sequencerSteps_{0U};
    std::atomic<std::uint64_t> droppedCommands_{0U};
    std::atomic<std::uint16_t> sequencerTempoSnapshot_{120U};
    std::atomic<std::uint8_t> sequencerStepSnapshot_{0U};
    std::atomic<bool> sequencerRunningSnapshot_{false};
    std::atomic<std::uint16_t> activePadMaskSnapshot_{0U};
    std::array<std::atomic<std::uint16_t>, kMaximumPads> padPlayheadSnapshots_{};
};

} // namespace groovebox::audio
