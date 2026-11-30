#include "groovebox/sampler/SampleLoader.hpp"
#include "groovebox/audio/AudioEngine.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <sstream>
#include <utility>

#include <sndfile.h>

namespace groovebox::sampler {

namespace {

constexpr std::uint64_t kMaximumDecodedBytes = 512ULL * 1024ULL * 1024ULL;

struct SndFileCloser final {
    void operator()(SNDFILE* const file) const noexcept
    {
        if (file != nullptr) {
            static_cast<void>(sf_close(file));
        }
    }
};

using SndFileHandle = std::unique_ptr<SNDFILE, SndFileCloser>;

std::string containerName(const int format)
{
    switch (format & SF_FORMAT_TYPEMASK) {
    case SF_FORMAT_WAV:
        return "WAV";
    case SF_FORMAT_WAVEX:
        return "WAVEX";
    case SF_FORMAT_RF64:
        return "RF64";
    default:
        return "desconocido";
    }
}

std::string subtypeName(const int format)
{
    switch (format & SF_FORMAT_SUBMASK) {
    case SF_FORMAT_PCM_S8:
        return "PCM 8-bit";
    case SF_FORMAT_PCM_16:
        return "PCM 16-bit";
    case SF_FORMAT_PCM_24:
        return "PCM 24-bit";
    case SF_FORMAT_PCM_32:
        return "PCM 32-bit";
    case SF_FORMAT_FLOAT:
        return "float 32-bit";
    case SF_FORMAT_DOUBLE:
        return "float 64-bit";
    case SF_FORMAT_ULAW:
        return "u-law";
    case SF_FORMAT_ALAW:
        return "A-law";
    default: {
        std::ostringstream stream;
        stream << "subtipo 0x" << std::hex << (format & SF_FORMAT_SUBMASK);
        return stream.str();
    }
    }
}

bool isWavContainer(const int format) noexcept
{
    const int type = format & SF_FORMAT_TYPEMASK;
    return type == SF_FORMAT_WAV || type == SF_FORMAT_WAVEX || type == SF_FORMAT_RF64;
}

void buildWaveform(SampleData& loaded)
{
    loaded.waveformMinimum.assign(SampleData::kWaveformPointCount, 0.0F);
    loaded.waveformMaximum.assign(SampleData::kWaveformPointCount, 0.0F);
    for (std::size_t point = 0U; point < SampleData::kWaveformPointCount; ++point) {
        const auto firstFrame = static_cast<std::uint64_t>(
            point * loaded.frameCount / SampleData::kWaveformPointCount);
        const auto lastFrame = std::max<std::uint64_t>(
            firstFrame + 1U,
            (point + 1U) * loaded.frameCount / SampleData::kWaveformPointCount);
        float minimum = 1.0F;
        float maximum = -1.0F;
        for (auto frame = firstFrame; frame < lastFrame && frame < loaded.frameCount; ++frame) {
            float mono = 0.0F;
            for (std::uint32_t channel = 0U; channel < loaded.channels; ++channel) {
                const auto sampleIndex = frame * loaded.channels + channel;
                mono += loaded.interleaved[static_cast<std::size_t>(sampleIndex)];
            }
            mono /= static_cast<float>(loaded.channels);
            minimum = std::min(minimum, mono);
            maximum = std::max(maximum, mono);
        }
        loaded.waveformMinimum[point] = minimum;
        loaded.waveformMaximum[point] = maximum;
    }
}

} // namespace

bool SampleLoader::loadWav(
    const std::string& path,
    SampleData& destination,
    std::string& errorMessage)
{
    SF_INFO info{};
    SndFileHandle file{sf_open(path.c_str(), SFM_READ, &info)};
    if (!file) {
        errorMessage = "No se pudo abrir el archivo: " + std::string{sf_strerror(nullptr)};
        return false;
    }

    if (!isWavContainer(info.format)) {
        errorMessage = "El archivo no es WAV, WAVEX ni RF64.";
        return false;
    }
    if (info.frames <= 0 || info.samplerate <= 0) {
        errorMessage = "El WAV no contiene audio válido.";
        return false;
    }
    if (info.channels < 1 || info.channels > 2) {
        errorMessage = "M1 admite únicamente WAV mono o estéreo.";
        return false;
    }

    const auto frames = static_cast<std::uint64_t>(info.frames);
    const auto channels = static_cast<std::uint64_t>(info.channels);
    if (frames > std::numeric_limits<std::uint64_t>::max() / channels) {
        errorMessage = "El tamaño declarado por el WAV es inválido.";
        return false;
    }
    const auto sampleCount = frames * channels;
    if (sampleCount > kMaximumDecodedBytes / sizeof(float)
        || sampleCount > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max())) {
        errorMessage = "El WAV excede el límite M1 de 512 MiB decodificados.";
        return false;
    }

    SampleData loaded;
    loaded.path = path;
    loaded.container = containerName(info.format);
    loaded.subtype = subtypeName(info.format);
    loaded.sampleRate = static_cast<std::uint32_t>(info.samplerate);
    loaded.channels = static_cast<std::uint32_t>(info.channels);
    loaded.frameCount = frames;

    try {
        loaded.interleaved.resize(static_cast<std::size_t>(sampleCount));
    } catch (const std::bad_alloc&) {
        errorMessage = "No hay memoria suficiente para cargar el WAV.";
        return false;
    }

    const sf_count_t framesRead = sf_readf_float(
        file.get(), loaded.interleaved.data(), info.frames);
    if (framesRead != info.frames) {
        errorMessage = "Lectura WAV incompleta: " + std::string{sf_strerror(file.get())};
        return false;
    }

    buildWaveform(loaded);

    destination = std::move(loaded);
    return true;
}

bool SampleLoader::crop(const SampleData& source,
                        const std::uint16_t start,
                        const std::uint16_t end,
                        SampleData& destination,
                        std::string& errorMessage)
{
    if (!source.isLoaded() || start >= end) {
        errorMessage = "Región de recorte inválida.";
        return false;
    }
    const auto first = source.frameCount * start / audio::AudioEngine::kRegionResolution;
    const auto last = std::max<std::uint64_t>(first + 1U,
        source.frameCount * end / audio::AudioEngine::kRegionResolution);
    if (last > source.frameCount) {
        errorMessage = "Región de recorte fuera del sample.";
        return false;
    }
    SampleData cropped;
    cropped.path = source.path;
    cropped.container = source.container;
    cropped.subtype = source.subtype;
    cropped.sampleRate = source.sampleRate;
    cropped.channels = source.channels;
    cropped.frameCount = last - first;
    const auto begin = source.interleaved.begin()
        + static_cast<std::ptrdiff_t>(first * source.channels);
    const auto finish = source.interleaved.begin()
        + static_cast<std::ptrdiff_t>(last * source.channels);
    cropped.interleaved.assign(begin, finish);
    buildWaveform(cropped);
    destination = std::move(cropped);
    return true;
}

bool SampleLoader::fromRecording(
    std::vector<float> interleaved,
    const std::uint32_t sampleRate,
    const std::string& sourceName,
    SampleData& destination,
    std::string& errorMessage)
{
    if (sampleRate == 0U || interleaved.size() < 2U
        || interleaved.size() % 2U != 0U
        || interleaved.size() * sizeof(float) > kMaximumDecodedBytes) {
        errorMessage = "La grabación no contiene audio estéreo válido.";
        return false;
    }
    SampleData loaded;
    loaded.path = "Grabación en memoria: " + sourceName;
    loaded.container = "MEM";
    loaded.subtype = "float 32-bit";
    loaded.sampleRate = sampleRate;
    loaded.channels = 2U;
    loaded.frameCount = interleaved.size() / 2U;
    loaded.interleaved = std::move(interleaved);
    buildWaveform(loaded);
    destination = std::move(loaded);
    return true;
}

} // namespace groovebox::sampler
