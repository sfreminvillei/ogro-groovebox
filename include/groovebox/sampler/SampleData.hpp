#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace groovebox::sampler {

struct SampleData final {
    static constexpr std::size_t kWaveformPointCount = 32768U;

    std::string path;
    std::string container;
    std::string subtype;
    std::uint32_t sampleRate{0};
    std::uint32_t channels{0};
    std::uint64_t frameCount{0};
    std::vector<float> interleaved;
    std::vector<float> waveformMinimum;
    std::vector<float> waveformMaximum;

    [[nodiscard]] bool isLoaded() const noexcept
    {
        return sampleRate != 0U && channels != 0U && frameCount != 0U
            && !interleaved.empty();
    }

    [[nodiscard]] double durationSeconds() const noexcept
    {
        return sampleRate == 0U
            ? 0.0
            : static_cast<double>(frameCount) / static_cast<double>(sampleRate);
    }
};

} // namespace groovebox::sampler
