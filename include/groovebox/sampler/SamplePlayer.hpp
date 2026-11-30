#pragma once

#include <atomic>
#include <cstdint>

#include "groovebox/audio/AudioProcessor.hpp"
#include "groovebox/core/SpscQueue.hpp"
#include "groovebox/sampler/SampleData.hpp"

namespace groovebox::sampler {

class SamplePlayer final : public audio::AudioProcessor {
public:
    explicit SamplePlayer(const SampleData& sample) noexcept;

    void setOutputSampleRate(std::uint32_t sampleRate) noexcept;
    bool trigger() noexcept;

    void process(
        float* outputLeft,
        float* outputRight,
        std::uint32_t frameCount) noexcept override;

    [[nodiscard]] std::uint64_t acceptedTriggerCount() const noexcept;
    [[nodiscard]] std::uint64_t droppedTriggerCount() const noexcept;
    [[nodiscard]] bool isPlaying() const noexcept;

private:
    enum class CommandType : std::uint8_t {
        Trigger
    };

    struct Command final {
        CommandType type{CommandType::Trigger};
    };

    static float clampSample(float value) noexcept;
    float sampleAt(std::uint64_t frame, std::uint32_t channel) const noexcept;

    const SampleData& sample_;
    core::SpscQueue<Command, 64U> commands_;
    double sourcePosition_{0.0};
    double sourceIncrement_{1.0};
    bool playing_{false};
    std::atomic<std::uint64_t> acceptedTriggers_{0};
    std::atomic<std::uint64_t> droppedTriggers_{0};
    std::atomic<bool> playingSnapshot_{false};
};

} // namespace groovebox::sampler
