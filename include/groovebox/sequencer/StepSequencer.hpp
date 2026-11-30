#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace groovebox::sequencer {

class StepSequencer final {
public:
    static constexpr std::size_t kStepCount = 16U;
    static constexpr std::size_t kMaximumStepCount = 64U;
    static constexpr std::size_t kPadCount = 16U;
    static constexpr std::uint16_t kMinimumTempo = 40U;
    static constexpr std::uint16_t kMaximumTempo = 240U;

    void setSampleRate(std::uint32_t sampleRate) noexcept;
    void setTempo(std::uint16_t beatsPerMinute) noexcept;
    void setRunning(bool running) noexcept;
    bool setActiveStepCount(std::size_t stepCount) noexcept;
    void toggleStep(std::size_t padIndex, std::size_t stepIndex) noexcept;
    void clearPad(std::size_t padIndex) noexcept;
    void rewind() noexcept;

    [[nodiscard]] std::uint16_t advanceOneFrame() noexcept;
    [[nodiscard]] std::uint16_t tempo() const noexcept;
    [[nodiscard]] bool isRunning() const noexcept;
    [[nodiscard]] std::uint8_t currentStep() const noexcept;
    [[nodiscard]] std::uint8_t activeStepCount() const noexcept;
    [[nodiscard]] std::uint64_t advancedStepCount() const noexcept;

private:
    void updateFramesPerStep() noexcept;

    std::array<std::uint16_t, kMaximumStepCount> stepMasks_{};
    std::uint32_t sampleRate_{48000U};
    std::uint16_t tempo_{120U};
    std::uint8_t nextStep_{0U};
    std::uint8_t currentStep_{0U};
    std::uint8_t activeStepCount_{static_cast<std::uint8_t>(kStepCount)};
    double framesPerStep_{6000.0};
    double framesUntilNextStep_{0.0};
    std::uint64_t advancedSteps_{0U};
    bool running_{false};
};

} // namespace groovebox::sequencer
