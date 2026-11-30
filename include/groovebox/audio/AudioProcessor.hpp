#pragma once

#include <cstdint>

namespace groovebox::audio {

class AudioProcessor {
public:
    virtual ~AudioProcessor() = default;

    virtual void process(
        float* outputLeft,
        float* outputRight,
        std::uint32_t frameCount) noexcept = 0;
};

} // namespace groovebox::audio
