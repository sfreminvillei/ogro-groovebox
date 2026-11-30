#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

#include "groovebox/audio/AudioEngine.hpp"
#include "groovebox/audio/MidiInputProcessor.hpp"

namespace groovebox::midi {

class MidiPadController final : public audio::MidiInputProcessor {
public:
    static constexpr std::uint8_t kPadChannel = 9U;
    static constexpr std::uint8_t kFirstPadNote = 36U;

    MidiPadController(
        audio::AudioEngine& engine,
        std::size_t mappedPadCount) noexcept;

    void setEnabled(bool enabled) noexcept;
    void processMidiEvent(
        const std::uint8_t* data,
        std::size_t size) noexcept override;

    [[nodiscard]] std::uint64_t eventCount() const noexcept;
    [[nodiscard]] std::uint64_t acceptedNoteOnCount() const noexcept;
    [[nodiscard]] std::uint64_t ignoredEventCount() const noexcept;
    [[nodiscard]] std::uint64_t malformedEventCount() const noexcept;
    [[nodiscard]] std::uint64_t visualTriggerSequence() const noexcept;
    [[nodiscard]] std::uint8_t lastPadIndex() const noexcept;
    [[nodiscard]] std::uint8_t lastVelocity() const noexcept;

private:
    audio::AudioEngine& engine_;
    std::size_t mappedPadCount_{0U};
    std::atomic<bool> enabled_{false};
    std::atomic<std::uint64_t> events_{0U};
    std::atomic<std::uint64_t> acceptedNoteOns_{0U};
    std::atomic<std::uint64_t> ignoredEvents_{0U};
    std::atomic<std::uint64_t> malformedEvents_{0U};
    std::atomic<std::uint64_t> visualTriggerSequence_{0U};
    std::atomic<std::uint8_t> lastPadIndex_{0U};
    std::atomic<std::uint8_t> lastVelocity_{0U};
};

} // namespace groovebox::midi
