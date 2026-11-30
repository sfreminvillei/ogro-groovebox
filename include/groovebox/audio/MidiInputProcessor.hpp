#pragma once

#include <cstddef>
#include <cstdint>

namespace groovebox::audio {

class MidiInputProcessor {
public:
    virtual ~MidiInputProcessor() = default;

    virtual void processMidiEvent(
        const std::uint8_t* data,
        std::size_t size) noexcept = 0;
};

} // namespace groovebox::audio
