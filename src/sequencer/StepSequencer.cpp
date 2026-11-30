#include "groovebox/sequencer/StepSequencer.hpp"

#include <algorithm>

namespace groovebox::sequencer {

void StepSequencer::setSampleRate(const std::uint32_t sampleRate) noexcept
{
    sampleRate_ = sampleRate == 0U ? 48000U : sampleRate;
    updateFramesPerStep();
}

void StepSequencer::setTempo(const std::uint16_t beatsPerMinute) noexcept
{
    tempo_ = std::max(
        kMinimumTempo,
        std::min(beatsPerMinute, kMaximumTempo));
    updateFramesPerStep();
    framesUntilNextStep_ = std::min(framesUntilNextStep_, framesPerStep_);
}

void StepSequencer::setRunning(const bool running) noexcept
{
    running_ = running;
}

bool StepSequencer::setActiveStepCount(const std::size_t stepCount) noexcept
{
    if (stepCount != 16U && stepCount != 32U && stepCount != 64U) {
        return false;
    }
    activeStepCount_ = static_cast<std::uint8_t>(stepCount);
    if (nextStep_ >= activeStepCount_) {
        rewind();
    }
    return true;
}

void StepSequencer::toggleStep(
    const std::size_t padIndex,
    const std::size_t stepIndex) noexcept
{
    if (padIndex >= kPadCount || stepIndex >= kMaximumStepCount) {
        return;
    }
    const auto bit = static_cast<std::uint16_t>(1U << padIndex);
    stepMasks_[stepIndex] ^= bit;
}

void StepSequencer::clearPad(const std::size_t padIndex) noexcept
{
    if (padIndex >= kPadCount) {
        return;
    }
    const auto keepMask = static_cast<std::uint16_t>(
        ~static_cast<std::uint16_t>(1U << padIndex));
    for (auto& stepMask : stepMasks_) {
        stepMask &= keepMask;
    }
}

void StepSequencer::rewind() noexcept
{
    nextStep_ = 0U;
    currentStep_ = 0U;
    framesUntilNextStep_ = 0.0;
}

std::uint16_t StepSequencer::advanceOneFrame() noexcept
{
    if (!running_) {
        return 0U;
    }

    std::uint16_t triggers = 0U;
    if (framesUntilNextStep_ <= 0.0) {
        currentStep_ = nextStep_;
        triggers = stepMasks_[currentStep_];
        nextStep_ = static_cast<std::uint8_t>(
            (static_cast<std::size_t>(nextStep_) + 1U) % activeStepCount_);
        framesUntilNextStep_ += framesPerStep_;
        ++advancedSteps_;
    }
    framesUntilNextStep_ -= 1.0;
    return triggers;
}

std::uint16_t StepSequencer::tempo() const noexcept
{
    return tempo_;
}

bool StepSequencer::isRunning() const noexcept
{
    return running_;
}

std::uint8_t StepSequencer::currentStep() const noexcept
{
    return currentStep_;
}

std::uint8_t StepSequencer::activeStepCount() const noexcept
{
    return activeStepCount_;
}

std::uint64_t StepSequencer::advancedStepCount() const noexcept
{
    return advancedSteps_;
}

void StepSequencer::updateFramesPerStep() noexcept
{
    framesPerStep_ = static_cast<double>(sampleRate_) * 60.0
        / (static_cast<double>(tempo_) * 4.0);
}

} // namespace groovebox::sequencer
