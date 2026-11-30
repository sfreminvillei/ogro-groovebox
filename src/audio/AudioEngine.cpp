#include "groovebox/audio/AudioEngine.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace groovebox::audio {

AudioEngine::AudioEngine(
    const std::vector<sampler::SampleData>& samples) noexcept
    : samples_(samples)
{
    for (std::size_t index = 0U; index < pitchRatios_.size(); ++index) {
        pitchRatios_[index] = std::pow(2.0,
            (static_cast<double>(index) - 24.0) / 12.0);
    }
}

void AudioEngine::setOutputSampleRate(const std::uint32_t sampleRate) noexcept
{
    outputSampleRate_ = sampleRate == 0U ? 48000U : sampleRate;
    sequencer_.setSampleRate(outputSampleRate_);
}

bool AudioEngine::triggerPad(
    const std::size_t padIndex,
    const std::uint8_t velocity) noexcept
{
    if (padIndex >= samples_.size() || padIndex >= kMaximumPads || velocity == 0U) {
        return false;
    }
    const EngineCommand command{
        CommandType::TriggerPad,
        static_cast<std::uint8_t>(padIndex),
        static_cast<std::uint8_t>(std::min<std::uint16_t>(velocity, 127U)),
        0U};
    if (!enqueueCommand(command)) {
        droppedTriggers_.fetch_add(1U, std::memory_order_relaxed);
        return false;
    }
    acceptedTriggers_.fetch_add(1U, std::memory_order_relaxed);
    return true;
}

bool AudioEngine::toggleSequencerStep(
    const std::size_t padIndex,
    const std::size_t stepIndex) noexcept
{
    if (padIndex >= samples_.size() || padIndex >= kMaximumPads
        || stepIndex >= sequencer::StepSequencer::kStepCount) {
        return false;
    }
    return enqueueCommand(EngineCommand{
        CommandType::ToggleStep,
        static_cast<std::uint8_t>(padIndex),
        static_cast<std::uint8_t>(stepIndex),
        0U});
}

bool AudioEngine::clearSequencerPad(const std::size_t padIndex) noexcept
{
    if (padIndex >= samples_.size() || padIndex >= kMaximumPads) {
        return false;
    }
    return enqueueCommand(EngineCommand{
        CommandType::ClearPad,
        static_cast<std::uint8_t>(padIndex),
        0U,
        0U});
}

bool AudioEngine::setSequencerRunning(const bool running) noexcept
{
    return enqueueCommand(EngineCommand{
        CommandType::SetRunning,
        static_cast<std::uint8_t>(running ? 1U : 0U),
        0U,
        0U});
}

bool AudioEngine::setSequencerTempo(const std::uint16_t beatsPerMinute) noexcept
{
    if (beatsPerMinute < sequencer::StepSequencer::kMinimumTempo
        || beatsPerMinute > sequencer::StepSequencer::kMaximumTempo) {
        return false;
    }
    return enqueueCommand(EngineCommand{
        CommandType::SetTempo,
        0U,
        0U,
        beatsPerMinute});
}

bool AudioEngine::rewindSequencer() noexcept
{
    return enqueueCommand(EngineCommand{
        CommandType::Rewind,
        0U,
        0U,
        0U});
}

bool AudioEngine::stopSequencer() noexcept
{
    return enqueueCommand(EngineCommand{CommandType::StopSequencer});
}

bool AudioEngine::panic() noexcept
{
    return enqueueCommand(EngineCommand{CommandType::Panic});
}

bool AudioEngine::stopPad(const std::size_t padIndex) noexcept
{
    if (padIndex >= samples_.size() || padIndex >= kMaximumPads) {
        return false;
    }
    return enqueueCommand(EngineCommand{
        CommandType::StopPad,
        static_cast<std::uint8_t>(padIndex)});
}

bool AudioEngine::releasePad(const std::size_t padIndex) noexcept
{
    if (padIndex >= samples_.size() || padIndex >= kMaximumPads) {
        return false;
    }
    return enqueueCommand(EngineCommand{
        CommandType::ReleasePad,
        static_cast<std::uint8_t>(padIndex)});
}

bool AudioEngine::setPadRegion(
    const std::size_t padIndex,
    const std::uint16_t startPermille,
    const std::uint16_t endPermille) noexcept
{
    if (padIndex >= samples_.size() || padIndex >= kMaximumPads
        || startPermille >= endPermille) {
        return false;
    }
    return enqueueCommand(EngineCommand{
        CommandType::SetRegion,
        static_cast<std::uint8_t>(padIndex),
        0U,
        startPermille,
        endPermille});
}

bool AudioEngine::setPadPlaybackMode(
    const std::size_t padIndex,
    const PlaybackMode mode) noexcept
{
    if (padIndex >= samples_.size() || padIndex >= kMaximumPads) {
        return false;
    }
    return enqueueCommand(EngineCommand{
        CommandType::SetPlaybackMode,
        static_cast<std::uint8_t>(padIndex),
        static_cast<std::uint8_t>(mode)});
}

bool AudioEngine::setPadEnvelope(
    const std::size_t padIndex,
    const std::uint16_t attackMs,
    const std::uint16_t sustainPermille,
    const std::uint16_t releaseMs) noexcept
{
    if (padIndex >= samples_.size() || padIndex >= kMaximumPads
        || attackMs > 2000U || sustainPermille > 1000U || releaseMs > 4000U) {
        return false;
    }
    return enqueueCommand(EngineCommand{CommandType::SetEnvelope,
        static_cast<std::uint8_t>(padIndex), 0U,
        attackMs, sustainPermille, releaseMs});
}

bool AudioEngine::setPadMixer(const std::size_t padIndex,
                              const std::uint16_t volumePermille,
                              const std::int16_t panPercent,
                              const std::int16_t pitchSemitones) noexcept
{
    if (padIndex >= samples_.size() || padIndex >= kMaximumPads
        || volumePermille > 1000U || panPercent < -100 || panPercent > 100
        || pitchSemitones < -24 || pitchSemitones > 24) return false;
    return enqueueCommand(EngineCommand{CommandType::SetMixer,
        static_cast<std::uint8_t>(padIndex), 0U, volumePermille,
        static_cast<std::uint16_t>(panPercent + 100),
        static_cast<std::uint16_t>(pitchSemitones + 24)});
}

void AudioEngine::resetAfterSampleReload(const std::size_t padIndex) noexcept
{
    stopAllVoices();
    sequencer_.setRunning(false);
    sequencer_.rewind();
    if (padIndex < padConfigurations_.size()) {
        padConfigurations_[padIndex] = PadConfiguration{};
    }
    publishVoiceCounts();
    sequencerRunningSnapshot_.store(false, std::memory_order_relaxed);
    sequencerStepSnapshot_.store(0U, std::memory_order_relaxed);
}

bool AudioEngine::triggerPadFromAudioThread(
    const std::size_t padIndex,
    const std::uint8_t velocity) noexcept
{
    if (padIndex >= samples_.size() || padIndex >= kMaximumPads || velocity == 0U) {
        return false;
    }
    handleTrigger(padIndex, static_cast<std::uint8_t>(
        std::min<std::uint16_t>(velocity, 127U)), false);
    acceptedTriggers_.fetch_add(1U, std::memory_order_relaxed);
    return true;
}

bool AudioEngine::releasePadFromAudioThread(const std::size_t padIndex) noexcept
{
    if (padIndex >= samples_.size() || padIndex >= kMaximumPads) {
        return false;
    }
    if (padConfigurations_[padIndex].mode == PlaybackMode::Gate) {
        releaseVoicesForPad(padIndex);
    }
    return true;
}

void AudioEngine::process(
    float* const outputLeft,
    float* const outputRight,
    const std::uint32_t frameCount) noexcept
{
    std::fill_n(outputLeft, static_cast<std::size_t>(frameCount), 0.0F);
    std::fill_n(outputRight, static_cast<std::size_t>(frameCount), 0.0F);

    consumeCommands();

    for (std::uint32_t outputFrame = 0; outputFrame < frameCount; ++outputFrame) {
        const std::uint16_t sequencerMask = sequencer_.advanceOneFrame();
        if (sequencerMask != 0U) {
            for (std::size_t padIndex = 0U; padIndex < samples_.size(); ++padIndex) {
                const auto padBit = static_cast<std::uint16_t>(1U << padIndex);
                if ((sequencerMask & padBit) != 0U) {
                    handleTrigger(padIndex, 127U, true);
                    sequencerTriggers_.fetch_add(1U, std::memory_order_relaxed);
                }
            }
        }

        float mixedLeft = 0.0F;
        float mixedRight = 0.0F;

        for (auto& voice : voices_) {
            if (!voice.active || voice.sample == nullptr) {
                continue;
            }

            const auto& sample = *voice.sample;
            if (voice.sourcePosition >= static_cast<double>(voice.endFrame)) {
                if (voice.loop && voice.endFrame > voice.startFrame) {
                    voice.sourcePosition = static_cast<double>(voice.startFrame);
                } else {
                    voice.active = false;
                    continue;
                }
            }

            const auto firstFrame = static_cast<std::uint64_t>(voice.sourcePosition);
            const auto secondFrame = std::min(firstFrame + 1U, sample.frameCount - 1U);
            const float fraction = static_cast<float>(
                voice.sourcePosition - static_cast<double>(firstFrame));

            const float leftFirst = sampleAt(sample, firstFrame, 0U);
            const float leftSecond = sampleAt(sample, secondFrame, 0U);
            const float left = leftFirst + (leftSecond - leftFirst) * fraction;

            float right = left;
            if (sample.channels == 2U) {
                const float rightFirst = sampleAt(sample, firstFrame, 1U);
                const float rightSecond = sampleAt(sample, secondFrame, 1U);
                right = rightFirst + (rightSecond - rightFirst) * fraction;
            }

            float envelope = voice.sustainLevel;
            if (voice.attackFrames > 0U && voice.elapsedFrames < voice.attackFrames) {
                envelope *= static_cast<float>(voice.elapsedFrames + 1U)
                    / static_cast<float>(voice.attackFrames);
            }
            if (voice.releasing) {
                envelope = voice.releaseStartGain
                    * static_cast<float>(voice.releaseRemaining)
                    / static_cast<float>(voice.releaseFrames);
                if (--voice.releaseRemaining == 0U) voice.active = false;
            } else if (!voice.loop && voice.releaseFrames > 0U) {
                const auto remainingFrames = (static_cast<double>(voice.endFrame)
                    - voice.sourcePosition) / voice.sourceIncrement;
                envelope *= static_cast<float>(std::min(1.0,
                    remainingFrames / static_cast<double>(voice.releaseFrames)));
            }
            const auto& configuration = padConfigurations_[voice.padIndex];
            const float padGain = static_cast<float>(configuration.volumePermille) / 1000.0F;
            const float leftPan = configuration.panPercent > 0
                ? static_cast<float>(100 - configuration.panPercent) / 100.0F : 1.0F;
            const float rightPan = configuration.panPercent < 0
                ? static_cast<float>(100 + configuration.panPercent) / 100.0F : 1.0F;
            mixedLeft += left * voice.gain * envelope * padGain * leftPan;
            mixedRight += right * voice.gain * envelope * padGain * rightPan;
            voice.sourcePosition += voice.sourceIncrement;
            ++voice.elapsedFrames;
        }

        outputLeft[outputFrame] = clampSample(mixedLeft);
        outputRight[outputFrame] = clampSample(mixedRight);
    }

    publishVoiceCounts();
    sequencerSteps_.store(
        sequencer_.advancedStepCount(), std::memory_order_relaxed);
    sequencerTempoSnapshot_.store(
        sequencer_.tempo(), std::memory_order_relaxed);
    sequencerStepSnapshot_.store(
        sequencer_.currentStep(), std::memory_order_relaxed);
    sequencerRunningSnapshot_.store(
        sequencer_.isRunning(), std::memory_order_relaxed);
}

std::uint64_t AudioEngine::acceptedTriggerCount() const noexcept
{
    return acceptedTriggers_.load(std::memory_order_relaxed);
}

std::uint64_t AudioEngine::droppedTriggerCount() const noexcept
{
    return droppedTriggers_.load(std::memory_order_relaxed);
}

std::uint64_t AudioEngine::voiceStealCount() const noexcept
{
    return voiceSteals_.load(std::memory_order_relaxed);
}

std::uint32_t AudioEngine::activeVoiceCount() const noexcept
{
    return activeVoices_.load(std::memory_order_relaxed);
}

std::uint32_t AudioEngine::peakActiveVoiceCount() const noexcept
{
    return peakActiveVoices_.load(std::memory_order_relaxed);
}

std::uint64_t AudioEngine::sequencerTriggerCount() const noexcept
{
    return sequencerTriggers_.load(std::memory_order_relaxed);
}

std::uint64_t AudioEngine::sequencerStepCount() const noexcept
{
    return sequencerSteps_.load(std::memory_order_relaxed);
}

std::uint64_t AudioEngine::droppedCommandCount() const noexcept
{
    return droppedCommands_.load(std::memory_order_relaxed);
}

std::uint16_t AudioEngine::sequencerTempo() const noexcept
{
    return sequencerTempoSnapshot_.load(std::memory_order_relaxed);
}

std::uint8_t AudioEngine::sequencerCurrentStep() const noexcept
{
    return sequencerStepSnapshot_.load(std::memory_order_relaxed);
}

bool AudioEngine::sequencerIsRunning() const noexcept
{
    return sequencerRunningSnapshot_.load(std::memory_order_relaxed);
}

std::uint16_t AudioEngine::activePadMask() const noexcept
{
    return activePadMaskSnapshot_.load(std::memory_order_relaxed);
}

std::uint16_t AudioEngine::padPlayheadPosition(const std::size_t padIndex) const noexcept
{
    return padIndex < kMaximumPads
        ? padPlayheadSnapshots_[padIndex].load(std::memory_order_relaxed) : 0U;
}

AudioEngine::PlaybackMode AudioEngine::padPlaybackMode(
    const std::size_t padIndex) const noexcept
{
    return padIndex < padConfigurations_.size()
        ? padConfigurations_[padIndex].mode
        : PlaybackMode::Toggle;
}

bool AudioEngine::enqueueCommand(const EngineCommand& command) noexcept
{
    if (commands_.push(command)) {
        return true;
    }
    droppedCommands_.fetch_add(1U, std::memory_order_relaxed);
    return false;
}

void AudioEngine::consumeCommands() noexcept
{
    EngineCommand command;
    while (commands_.pop(command)) {
        switch (command.type) {
        case CommandType::TriggerPad:
            handleTrigger(
                static_cast<std::size_t>(command.primary),
                command.secondary,
                false);
            break;
        case CommandType::ToggleStep:
            sequencer_.toggleStep(
                static_cast<std::size_t>(command.primary),
                static_cast<std::size_t>(command.secondary));
            break;
        case CommandType::ClearPad:
            sequencer_.clearPad(static_cast<std::size_t>(command.primary));
            break;
        case CommandType::SetRunning:
            sequencer_.setRunning(command.primary != 0U);
            break;
        case CommandType::SetTempo:
            sequencer_.setTempo(command.value);
            break;
        case CommandType::Rewind:
            sequencer_.rewind();
            break;
        case CommandType::StopSequencer:
            sequencer_.setRunning(false);
            sequencer_.rewind();
            stopSequencerVoices();
            break;
        case CommandType::Panic:
            sequencer_.setRunning(false);
            sequencer_.rewind();
            stopAllVoices();
            break;
        case CommandType::StopPad:
            stopVoicesForPad(static_cast<std::size_t>(command.primary));
            break;
        case CommandType::ReleasePad:
            if (padConfigurations_[command.primary].mode == PlaybackMode::Gate) {
                releaseVoicesForPad(static_cast<std::size_t>(command.primary));
            }
            break;
        case CommandType::SetRegion:
            stopVoicesForPad(static_cast<std::size_t>(command.primary));
            padConfigurations_[command.primary].startPermille = command.value;
            padConfigurations_[command.primary].endPermille = command.secondValue;
            break;
        case CommandType::SetPlaybackMode:
            stopVoicesForPad(static_cast<std::size_t>(command.primary));
            padConfigurations_[command.primary].mode =
                static_cast<PlaybackMode>(command.secondary);
            break;
        case CommandType::SetEnvelope:
            padConfigurations_[command.primary].attackMs = command.value;
            padConfigurations_[command.primary].sustainPermille = command.secondValue;
            padConfigurations_[command.primary].releaseMs = command.thirdValue;
            break;
        case CommandType::SetMixer: {
            auto& configuration = padConfigurations_[command.primary];
            configuration.volumePermille = command.value;
            configuration.panPercent = static_cast<std::int16_t>(command.secondValue) - 100;
            configuration.pitchSemitones = static_cast<std::int16_t>(command.thirdValue) - 24;
            const auto ratio = pitchRatios_[static_cast<std::size_t>(command.thirdValue)];
            for (auto& voice : voices_) {
                if (voice.active && voice.padIndex == command.primary && voice.sample != nullptr) {
                    voice.sourceIncrement = static_cast<double>(voice.sample->sampleRate)
                        / static_cast<double>(outputSampleRate_) * ratio;
                }
            }
            break;
        }
        }
    }
}

void AudioEngine::handleTrigger(
    const std::size_t padIndex,
    const std::uint8_t velocity,
    const bool fromSequencer) noexcept
{
    if (padIndex >= samples_.size() || !samples_[padIndex].isLoaded()) {
        return;
    }
    const auto mode = padConfigurations_[padIndex].mode;
    if (!fromSequencer && (mode == PlaybackMode::Toggle || mode == PlaybackMode::Loop)
        && padHasActiveVoice(padIndex)) {
        releaseVoicesForPad(padIndex);
        return;
    }
    startVoice(padIndex, velocity, fromSequencer);
}

void AudioEngine::startVoice(
    const std::size_t padIndex,
    const std::uint8_t velocity,
    const bool fromSequencer) noexcept
{
    if (padIndex >= samples_.size() || !samples_[padIndex].isLoaded()) {
        return;
    }

    Voice& voice = selectVoice();
    voice.sample = &samples_[padIndex];
    const auto& configuration = padConfigurations_[padIndex];
    const auto startFrame = configuration.startPermille * voice.sample->frameCount
        / kRegionResolution;
    const auto requestedEnd = configuration.endPermille * voice.sample->frameCount
        / kRegionResolution;
    const auto endFrame = std::max<std::uint64_t>(
        startFrame + 1U, std::min(requestedEnd, voice.sample->frameCount));
    voice.startFrame = startFrame;
    voice.endFrame = endFrame;
    voice.sourcePosition = static_cast<double>(startFrame);
    voice.sourceIncrement = static_cast<double>(voice.sample->sampleRate)
        / static_cast<double>(outputSampleRate_)
            * pitchRatios_[static_cast<std::size_t>(configuration.pitchSemitones + 24)];
    voice.gain = static_cast<float>(velocity) / 127.0F;
    voice.age = nextVoiceAge_++;
    voice.padIndex = static_cast<std::uint8_t>(padIndex);
    voice.fromSequencer = fromSequencer;
    voice.loop = configuration.mode == PlaybackMode::Loop;
    voice.attackFrames = configuration.attackMs * outputSampleRate_ / 1000U;
    voice.releaseFrames = configuration.releaseMs * outputSampleRate_ / 1000U;
    voice.elapsedFrames = 0U;
    voice.releaseRemaining = 0U;
    voice.sustainLevel = static_cast<float>(configuration.sustainPermille) / 1000.0F;
    voice.releaseStartGain = voice.sustainLevel;
    voice.releasing = false;
    voice.active = endFrame > startFrame;
}

void AudioEngine::releaseVoicesForPad(const std::size_t padIndex) noexcept
{
    for (auto& voice : voices_) {
        if (!voice.active || voice.padIndex != padIndex || voice.releasing) continue;
        if (voice.releaseFrames == 0U) {
            voice.active = false;
            continue;
        }
        voice.releaseStartGain = voice.sustainLevel;
        if (voice.attackFrames > 0U && voice.elapsedFrames < voice.attackFrames) {
            voice.releaseStartGain *= static_cast<float>(voice.elapsedFrames)
                / static_cast<float>(voice.attackFrames);
        }
        voice.releaseRemaining = voice.releaseFrames;
        voice.releasing = true;
    }
}

void AudioEngine::stopVoicesForPad(const std::size_t padIndex) noexcept
{
    for (auto& voice : voices_) {
        if (voice.active && voice.padIndex == padIndex) {
            voice.active = false;
        }
    }
}

void AudioEngine::stopSequencerVoices() noexcept
{
    for (auto& voice : voices_) {
        if (voice.active && voice.fromSequencer) {
            voice.active = false;
        }
    }
}

void AudioEngine::stopAllVoices() noexcept
{
    for (auto& voice : voices_) {
        voice.active = false;
    }
}

bool AudioEngine::padHasActiveVoice(const std::size_t padIndex) const noexcept
{
    return std::any_of(voices_.begin(), voices_.end(), [padIndex](const Voice& voice) {
        return voice.active && !voice.releasing && voice.padIndex == padIndex;
    });
}

AudioEngine::Voice& AudioEngine::selectVoice() noexcept
{
    for (auto& voice : voices_) {
        if (!voice.active) {
            return voice;
        }
    }

    auto* oldest = &voices_.front();
    for (auto& voice : voices_) {
        if (voice.age < oldest->age) {
            oldest = &voice;
        }
    }
    voiceSteals_.fetch_add(1U, std::memory_order_relaxed);
    return *oldest;
}

float AudioEngine::clampSample(const float value) noexcept
{
    return std::max(-1.0F, std::min(value, 1.0F));
}

float AudioEngine::sampleAt(
    const sampler::SampleData& sample,
    const std::uint64_t frame,
    const std::uint32_t channel) noexcept
{
    const auto index = frame * static_cast<std::uint64_t>(sample.channels) + channel;
    return sample.interleaved[static_cast<std::size_t>(index)];
}

void AudioEngine::publishVoiceCounts() noexcept
{
    std::uint32_t active = 0U;
    std::uint16_t activePadMask = 0U;
    std::array<std::uint64_t, kMaximumPads> newestAges{};
    for (const auto& voice : voices_) {
        if (voice.active) {
            ++active;
            activePadMask |= static_cast<std::uint16_t>(1U << voice.padIndex);
            if (voice.age >= newestAges[voice.padIndex] && voice.sample != nullptr
                && voice.sample->frameCount != 0U) {
                newestAges[voice.padIndex] = voice.age;
                const auto frame = static_cast<std::uint64_t>(
                    std::max(0.0, voice.sourcePosition));
                const auto position = static_cast<std::uint16_t>(
                    std::min<std::uint64_t>(kRegionResolution,
                        frame * kRegionResolution / voice.sample->frameCount));
                padPlayheadSnapshots_[voice.padIndex].store(position,
                    std::memory_order_relaxed);
            }
        }
    }
    activeVoices_.store(active, std::memory_order_relaxed);
    activePadMaskSnapshot_.store(activePadMask, std::memory_order_relaxed);

    auto peak = peakActiveVoices_.load(std::memory_order_relaxed);
    while (active > peak
           && !peakActiveVoices_.compare_exchange_weak(
               peak, active, std::memory_order_relaxed, std::memory_order_relaxed)) {
    }
}

} // namespace groovebox::audio
