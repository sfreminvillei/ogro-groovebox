#pragma once

#include <string>
#include <vector>

#include "groovebox/sampler/SampleData.hpp"

namespace groovebox::sampler {

class SampleLoader final {
public:
    static bool loadWav(
        const std::string& path,
        SampleData& destination,
        std::string& errorMessage);
    static bool crop(
        const SampleData& source,
        std::uint16_t start,
        std::uint16_t end,
        SampleData& destination,
        std::string& errorMessage);
    static bool fromRecording(
        std::vector<float> interleaved,
        std::uint32_t sampleRate,
        const std::string& sourceName,
        SampleData& destination,
        std::string& errorMessage);
};

} // namespace groovebox::sampler
