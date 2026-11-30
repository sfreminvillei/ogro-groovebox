#include "groovebox/sampler/SamplePlayer.hpp"

#include <algorithm>
#include <cstddef>

namespace groovebox::sampler {

SamplePlayer::SamplePlayer(const SampleData& sample) noexcept
    : sample_(sample)
{
}

void SamplePlayer::setOutputSampleRate(const std::uint32_t sampleRate) noexcept
{
    sourceIncrement_ = sampleRate == 0U
        ? 1.0
        : static_cast<double>(sample_.sampleRate) / static_cast<double>(sampleRate);
}

bool SamplePlayer::trigger() noexcept
{
    if (!commands_.push(Command{})) {
        droppedTriggers_.fetch_add(1U, std::memory_order_relaxed);
        return false;
    }
    acceptedTriggers_.fetch_add(1U, std::memory_order_relaxed);
    return true;
}

void SamplePlayer::process(
    float* const outputLeft,
    float* const outputRight,
    const std::uint32_t frameCount) noexcept
{
    std::fill_n(outputLeft, static_cast<std::size_t>(frameCount), 0.0F);
    std::fill_n(outputRight, static_cast<std::size_t>(frameCount), 0.0F);

    Command command;
    while (commands_.pop(command)) {
        if (command.type == CommandType::Trigger) {
            sourcePosition_ = 0.0;
            playing_ = sample_.frameCount > 0U;
        }
    }

    if (!playing_) {
        playingSnapshot_.store(false, std::memory_order_relaxed);
        return;
    }

    for (std::uint32_t outputFrame = 0; outputFrame < frameCount; ++outputFrame) {
        if (sourcePosition_ >= static_cast<double>(sample_.frameCount)) {
            playing_ = false;
            break;
        }

        const auto firstFrame = static_cast<std::uint64_t>(sourcePosition_);
        const auto secondFrame = std::min(firstFrame + 1U, sample_.frameCount - 1U);
        const float fraction = static_cast<float>(
            sourcePosition_ - static_cast<double>(firstFrame));

        const float leftFirst = sampleAt(firstFrame, 0U);
        const float leftSecond = sampleAt(secondFrame, 0U);
        const float left = leftFirst + (leftSecond - leftFirst) * fraction;

        float right = left;
        if (sample_.channels == 2U) {
            const float rightFirst = sampleAt(firstFrame, 1U);
            const float rightSecond = sampleAt(secondFrame, 1U);
            right = rightFirst + (rightSecond - rightFirst) * fraction;
        }

        outputLeft[outputFrame] = clampSample(left);
        outputRight[outputFrame] = clampSample(right);
        sourcePosition_ += sourceIncrement_;
    }

    playingSnapshot_.store(playing_, std::memory_order_relaxed);
}

std::uint64_t SamplePlayer::acceptedTriggerCount() const noexcept
{
    return acceptedTriggers_.load(std::memory_order_relaxed);
}

std::uint64_t SamplePlayer::droppedTriggerCount() const noexcept
{
    return droppedTriggers_.load(std::memory_order_relaxed);
}

bool SamplePlayer::isPlaying() const noexcept
{
    return playingSnapshot_.load(std::memory_order_relaxed);
}

float SamplePlayer::clampSample(const float value) noexcept
{
    return std::max(-1.0F, std::min(value, 1.0F));
}

float SamplePlayer::sampleAt(
    const std::uint64_t frame,
    const std::uint32_t channel) const noexcept
{
    const auto index = frame * static_cast<std::uint64_t>(sample_.channels) + channel;
    return sample_.interleaved[static_cast<std::size_t>(index)];
}

} // namespace groovebox::sampler
