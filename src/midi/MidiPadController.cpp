#include "groovebox/midi/MidiPadController.hpp"

#include <algorithm>

namespace groovebox::midi {

MidiPadController::MidiPadController(
    audio::AudioEngine& engine,
    const std::size_t mappedPadCount) noexcept
    : engine_(engine)
    , mappedPadCount_(std::min(mappedPadCount, audio::AudioEngine::kMaximumPads))
{
}

void MidiPadController::setEnabled(const bool enabled) noexcept
{
    enabled_.store(enabled, std::memory_order_release);
}

void MidiPadController::processMidiEvent(
    const std::uint8_t* const data,
    const std::size_t size) noexcept
{
    if (!enabled_.load(std::memory_order_acquire)) {
        return;
    }

    events_.fetch_add(1U, std::memory_order_relaxed);
    if (data == nullptr || size == 0U) {
        malformedEvents_.fetch_add(1U, std::memory_order_relaxed);
        return;
    }

    const std::uint8_t status = data[0];
    if ((status & 0x80U) == 0U) {
        malformedEvents_.fetch_add(1U, std::memory_order_relaxed);
        return;
    }
    const std::uint8_t messageType = static_cast<std::uint8_t>(status & 0xF0U);
    const std::uint8_t channel = static_cast<std::uint8_t>(status & 0x0FU);
    if (messageType != 0x90U && messageType != 0x80U) {
        ignoredEvents_.fetch_add(1U, std::memory_order_relaxed);
        return;
    }
    if (size < 3U) {
        malformedEvents_.fetch_add(1U, std::memory_order_relaxed);
        return;
    }

    const std::uint8_t note = static_cast<std::uint8_t>(data[1] & 0x7FU);
    const std::uint8_t velocity = static_cast<std::uint8_t>(data[2] & 0x7FU);
    if (channel != kPadChannel || note < kFirstPadNote) {
        ignoredEvents_.fetch_add(1U, std::memory_order_relaxed);
        return;
    }

    const auto padIndex = static_cast<std::size_t>(note - kFirstPadNote);
    const bool isRelease = messageType == 0x80U || velocity == 0U;
    if (isRelease) {
        if (padIndex < mappedPadCount_) {
            static_cast<void>(engine_.releasePadFromAudioThread(padIndex));
        }
        ignoredEvents_.fetch_add(1U, std::memory_order_relaxed);
        return;
    }
    if (padIndex >= mappedPadCount_
        || !engine_.triggerPadFromAudioThread(padIndex, velocity)) {
        ignoredEvents_.fetch_add(1U, std::memory_order_relaxed);
        return;
    }

    acceptedNoteOns_.fetch_add(1U, std::memory_order_relaxed);
    lastPadIndex_.store(static_cast<std::uint8_t>(padIndex), std::memory_order_relaxed);
    lastVelocity_.store(velocity, std::memory_order_relaxed);
    visualTriggerSequence_.fetch_add(1U, std::memory_order_release);
}

std::uint64_t MidiPadController::eventCount() const noexcept
{
    return events_.load(std::memory_order_relaxed);
}

std::uint64_t MidiPadController::acceptedNoteOnCount() const noexcept
{
    return acceptedNoteOns_.load(std::memory_order_relaxed);
}

std::uint64_t MidiPadController::ignoredEventCount() const noexcept
{
    return ignoredEvents_.load(std::memory_order_relaxed);
}

std::uint64_t MidiPadController::malformedEventCount() const noexcept
{
    return malformedEvents_.load(std::memory_order_relaxed);
}

std::uint64_t MidiPadController::visualTriggerSequence() const noexcept
{
    return visualTriggerSequence_.load(std::memory_order_acquire);
}

std::uint8_t MidiPadController::lastPadIndex() const noexcept
{
    return lastPadIndex_.load(std::memory_order_relaxed);
}

std::uint8_t MidiPadController::lastVelocity() const noexcept
{
    return lastVelocity_.load(std::memory_order_relaxed);
}

} // namespace groovebox::midi
