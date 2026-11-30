#include "groovebox/audio/JackAudioBackend.hpp"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <ostream>
#include <sstream>
#include <vector>

#include <jack/midiport.h>

namespace groovebox::audio {

namespace {

std::string describeJackStatus(const jack_status_t status)
{
    std::ostringstream stream;
    stream << "estado JACK 0x" << std::hex << static_cast<unsigned int>(status);
    return stream.str();
}

} // namespace

JackAudioBackend::JackAudioBackend(
    AudioProcessor* const processor,
    MidiInputProcessor* const midiProcessor) noexcept
    : processor_(processor)
    , midiProcessor_(midiProcessor)
{
}

JackAudioBackend::~JackAudioBackend()
{
    close();
}

bool JackAudioBackend::open(std::string& errorMessage)
{
    if (client_ != nullptr) {
        errorMessage = "El backend JACK ya estaba abierto.";
        return false;
    }

    serverShutdown_.store(false, std::memory_order_relaxed);
    jack_status_t status{};
    client_ = jack_client_open("ogro-m6", JackNoStartServer, &status);
    if (client_ == nullptr) {
        errorMessage = "No se pudo abrir el cliente JACK (" + describeJackStatus(status)
            + "). Ejecuta el binario mediante pw-jack.";
        return false;
    }

    sampleRate_.store(
        static_cast<std::uint32_t>(jack_get_sample_rate(client_)),
        std::memory_order_relaxed);
    advertisedBufferSize_.store(
        static_cast<std::uint32_t>(jack_get_buffer_size(client_)),
        std::memory_order_relaxed);

    if (jack_set_process_callback(client_, &JackAudioBackend::processCallback, this) != 0
        || jack_set_xrun_callback(client_, &JackAudioBackend::xrunCallback, this) != 0
        || jack_set_sample_rate_callback(client_, &JackAudioBackend::sampleRateCallback, this) != 0
        || jack_set_buffer_size_callback(client_, &JackAudioBackend::bufferSizeCallback, this) != 0) {
        errorMessage = "No se pudieron registrar los callbacks JACK.";
        close();
        return false;
    }

    jack_on_shutdown(client_, &JackAudioBackend::shutdownCallback, this);

    outputLeft_ = jack_port_register(
        client_, "output_left", JACK_DEFAULT_AUDIO_TYPE, JackPortIsOutput, 0);
    outputRight_ = jack_port_register(
        client_, "output_right", JACK_DEFAULT_AUDIO_TYPE, JackPortIsOutput, 0);
    captureLeft_ = jack_port_register(
        client_, "capture_left", JACK_DEFAULT_AUDIO_TYPE, JackPortIsInput, 0);
    captureRight_ = jack_port_register(
        client_, "capture_right", JACK_DEFAULT_AUDIO_TYPE, JackPortIsInput, 0);

    if (midiProcessor_ != nullptr) {
        midiInput_ = jack_port_register(
            client_, "midi_in", JACK_DEFAULT_MIDI_TYPE, JackPortIsInput, 0);
    }

    if (outputLeft_ == nullptr || outputRight_ == nullptr
        || captureLeft_ == nullptr || captureRight_ == nullptr
        || (midiProcessor_ != nullptr && midiInput_ == nullptr)) {
        errorMessage = "No se pudieron registrar los puertos JACK requeridos.";
        close();
        return false;
    }

    return true;
}

bool JackAudioBackend::activate(std::string& errorMessage)
{
    if (client_ == nullptr) {
        errorMessage = "El backend JACK no está abierto.";
        return false;
    }
    if (active_) {
        return true;
    }
    if (jack_activate(client_) != 0) {
        errorMessage = "JACK rechazó la activación del cliente.";
        return false;
    }

    active_ = true;
    return true;
}

void JackAudioBackend::close() noexcept
{
    if (client_ == nullptr) {
        return;
    }
    if (active_) {
        static_cast<void>(jack_deactivate(client_));
        active_ = false;
    }

    captureState_.store(CaptureState::Idle, std::memory_order_relaxed);
    captureSourceConnected_.store(false, std::memory_order_release);
    sourceIsMonitor_.store(false, std::memory_order_relaxed);
    inputMonitoring_.store(false, std::memory_order_relaxed);
    inputPeakPermille_.store(0U, std::memory_order_relaxed);
    captureBuffer_ = nullptr;
    captureCapacityFrames_ = 0U;

    static_cast<void>(jack_client_close(client_));
    client_ = nullptr;
    outputLeft_ = nullptr;
    outputRight_ = nullptr;
    midiInput_ = nullptr;
    captureLeft_ = nullptr;
    captureRight_ = nullptr;
    connectedCaptureLeft_.clear();
    connectedCaptureRight_.clear();
}

std::vector<JackAudioBackend::CaptureSource> JackAudioBackend::listCaptureSources() const
{
    std::vector<CaptureSource> sources;
    if (client_ == nullptr) return sources;
    const char** ports = jack_get_ports(client_, nullptr, JACK_DEFAULT_AUDIO_TYPE,
                                       JackPortIsOutput);
    if (ports == nullptr) return sources;
    std::vector<std::string> names;
    for (std::size_t index = 0U; ports[index] != nullptr; ++index) {
        const std::string name{ports[index]};
        if (name != jack_port_name(outputLeft_) && name != jack_port_name(outputRight_)) {
            names.push_back(name);
        }
    }
    jack_free(ports);
    for (const auto& name : names) {
        if (name.size() >= 3U && name.compare(name.size() - 3U, 3U, "_FR") == 0) {
            const auto left = name.substr(0U, name.size() - 3U) + "_FL";
            if (std::find(names.begin(), names.end(), left) != names.end()) continue;
        }
        CaptureSource source;
        source.name = name;
        source.left = name;
        source.right = name;
        if (name.size() >= 3U && name.compare(name.size() - 3U, 3U, "_FL") == 0) {
            const auto right = name.substr(0U, name.size() - 3U) + "_FR";
            if (std::find(names.begin(), names.end(), right) != names.end()) {
                source.right = right;
                source.name = name.substr(0U, name.size() - 3U);
            }
        }
        sources.push_back(std::move(source));
    }
    return sources;
}

bool JackAudioBackend::connectCaptureSource(
    const CaptureSource& source, std::string& errorMessage)
{
    if (client_ == nullptr || captureLeft_ == nullptr || captureRight_ == nullptr) {
        errorMessage = "Los puertos de grabación no están disponibles.";
        return false;
    }
    if (captureState() != CaptureState::Idle) {
        errorMessage = "No se puede cambiar la fuente durante la grabación.";
        return false;
    }
    captureSourceConnected_.store(false, std::memory_order_release);
    inputMonitoring_.store(false, std::memory_order_release);
    const char* destinationLeft = jack_port_name(captureLeft_);
    const char* destinationRight = jack_port_name(captureRight_);
    if (!connectedCaptureLeft_.empty()) {
        static_cast<void>(jack_disconnect(client_, connectedCaptureLeft_.c_str(), destinationLeft));
    }
    if (!connectedCaptureRight_.empty()) {
        static_cast<void>(jack_disconnect(client_, connectedCaptureRight_.c_str(), destinationRight));
    }
    connectedCaptureLeft_.clear();
    connectedCaptureRight_.clear();
    const int leftResult = jack_connect(client_, source.left.c_str(), destinationLeft);
    const int rightResult = jack_connect(client_, source.right.c_str(), destinationRight);
    if ((leftResult != 0 && leftResult != EEXIST)
        || (rightResult != 0 && rightResult != EEXIST)) {
        static_cast<void>(jack_disconnect(client_, source.left.c_str(), destinationLeft));
        static_cast<void>(jack_disconnect(client_, source.right.c_str(), destinationRight));
        errorMessage = "No se pudo conectar la fuente JACK: " + source.name;
        return false;
    }
    connectedCaptureLeft_ = source.left;
    connectedCaptureRight_ = source.right;
    sourceIsMonitor_.store(source.name.find("monitor") != std::string::npos,
                           std::memory_order_release);
    captureSourceConnected_.store(true, std::memory_order_release);
    return true;
}

void JackAudioBackend::setCaptureGainPermille(const std::uint16_t gainPermille) noexcept
{
    captureGainPermille_.store(std::min<std::uint16_t>(gainPermille, 1000U),
                               std::memory_order_release);
}

bool JackAudioBackend::setInputMonitoring(const bool enabled) noexcept
{
    if (enabled && (!captureSourceConnected_.load(std::memory_order_acquire)
        || sourceIsMonitor_.load(std::memory_order_acquire))) return false;
    inputMonitoring_.store(enabled, std::memory_order_release);
    return true;
}

std::uint16_t JackAudioBackend::inputPeakPermille() const noexcept
{
    return inputPeakPermille_.load(std::memory_order_relaxed);
}

bool JackAudioBackend::startCapture(
    float* const interleaved, const std::uint32_t capacityFrames) noexcept
{
    if (!active_ || interleaved == nullptr || capacityFrames == 0U
        || captureState() != CaptureState::Idle
        || connectedCaptureLeft_.empty()) return false;
    captureBuffer_ = interleaved;
    captureCapacityFrames_ = capacityFrames;
    capturedFrames_.store(0U, std::memory_order_relaxed);
    captureState_.store(CaptureState::Recording, std::memory_order_release);
    return true;
}

void JackAudioBackend::stopCapture() noexcept
{
    auto expected = CaptureState::Recording;
    static_cast<void>(captureState_.compare_exchange_strong(
        expected, CaptureState::StopRequested, std::memory_order_release));
}

void JackAudioBackend::releaseCapture() noexcept
{
    if (captureState() != CaptureState::Finished) return;
    captureState_.store(CaptureState::Idle, std::memory_order_release);
    captureBuffer_ = nullptr;
    captureCapacityFrames_ = 0U;
}

JackAudioBackend::CaptureState JackAudioBackend::captureState() const noexcept
{
    return captureState_.load(std::memory_order_acquire);
}

std::uint32_t JackAudioBackend::capturedFrames() const noexcept
{
    return capturedFrames_.load(std::memory_order_acquire);
}

void JackAudioBackend::connectToPhysicalPlayback(std::ostream& output)
{
    if (client_ == nullptr || outputLeft_ == nullptr || outputRight_ == nullptr) {
        output << "Conexión automática omitida: cliente o puertos no disponibles.\n";
        return;
    }

    const char** physicalInputs = jack_get_ports(
        client_, nullptr, JACK_DEFAULT_AUDIO_TYPE, JackPortIsPhysical | JackPortIsInput);
    if (physicalInputs == nullptr || physicalInputs[0] == nullptr) {
        output << "No se encontraron puertos físicos de reproducción.\n";
        if (physicalInputs != nullptr) {
            jack_free(physicalInputs);
        }
        return;
    }

    const char* const leftDestination = physicalInputs[0];
    const char* const rightDestination = physicalInputs[1] != nullptr
        ? physicalInputs[1]
        : physicalInputs[0];

    const auto connectPort = [this, &output](const char* source, const char* destination) {
        const int result = jack_connect(client_, source, destination);
        if (result == 0 || result == EEXIST) {
            output << "Conectado: " << source << " -> " << destination << '\n';
        } else {
            output << "Aviso: no se pudo conectar " << source << " -> " << destination
                   << " (código " << result << ").\n";
        }
    };

    connectPort(jack_port_name(outputLeft_), leftDestination);
    connectPort(jack_port_name(outputRight_), rightDestination);
    jack_free(physicalInputs);
}

bool JackAudioBackend::connectMidiInput(
    std::ostream& output,
    const std::string& preferredPortSubstring)
{
    if (client_ == nullptr || midiInput_ == nullptr) {
        output << "Conexión MIDI omitida: el puerto de entrada no está disponible.\n";
        return false;
    }

    const char** midiOutputs = jack_get_ports(
        client_, nullptr, JACK_DEFAULT_MIDI_TYPE, JackPortIsOutput);
    if (midiOutputs == nullptr) {
        output << "No se encontraron puertos de salida MIDI JACK.\n";
        return false;
    }

    bool connected = false;
    const char* const destination = jack_port_name(midiInput_);
    for (std::size_t index = 0U; midiOutputs[index] != nullptr; ++index) {
        const std::string source{midiOutputs[index]};
        if (source.find(preferredPortSubstring) == std::string::npos) {
            continue;
        }

        const int result = jack_connect(client_, source.c_str(), destination);
        if (result == 0 || result == EEXIST) {
            output << "MIDI conectado: " << source << " -> " << destination << '\n';
            connected = true;
        } else {
            output << "Aviso: no se pudo conectar MIDI " << source
                   << " -> " << destination << " (código " << result << ").\n";
        }
    }
    jack_free(midiOutputs);

    if (!connected) {
        output << "No se encontró un puerto MIDI que contenga \""
               << preferredPortSubstring << "\". El teclado de la computadora sigue activo.\n";
    }
    return connected;
}

void JackAudioBackend::printLatency(std::ostream& output) const
{
    if (outputLeft_ == nullptr) {
        return;
    }
    jack_latency_range_t range{};
    jack_port_get_latency_range(outputLeft_, JackPlaybackLatency, &range);
    output << "Latencia JACK reportada por el puerto: " << range.min << "–" << range.max
           << " frames\n";
}

std::uint32_t JackAudioBackend::sampleRate() const noexcept
{
    return sampleRate_.load(std::memory_order_relaxed);
}

std::uint32_t JackAudioBackend::advertisedBufferSize() const noexcept
{
    return advertisedBufferSize_.load(std::memory_order_relaxed);
}

std::uint64_t JackAudioBackend::callbackCount() const noexcept
{
    return callbackCount_.load(std::memory_order_relaxed);
}

std::uint64_t JackAudioBackend::processedFrames() const noexcept
{
    return processedFrames_.load(std::memory_order_relaxed);
}

std::uint64_t JackAudioBackend::xrunCount() const noexcept
{
    return xrunCount_.load(std::memory_order_relaxed);
}

std::uint32_t JackAudioBackend::lastCallbackFrames() const noexcept
{
    return lastCallbackFrames_.load(std::memory_order_relaxed);
}

std::uint32_t JackAudioBackend::minimumCallbackFrames() const noexcept
{
    return minimumCallbackFrames_.load(std::memory_order_relaxed);
}

std::uint32_t JackAudioBackend::maximumCallbackFrames() const noexcept
{
    return maximumCallbackFrames_.load(std::memory_order_relaxed);
}

float JackAudioBackend::serverCpuLoad() const noexcept
{
    return client_ != nullptr ? jack_cpu_load(client_) : 0.0F;
}

bool JackAudioBackend::serverWasShutdown() const noexcept
{
    return serverShutdown_.load(std::memory_order_relaxed);
}

int JackAudioBackend::processCallback(const jack_nframes_t frameCount, void* const context) noexcept
{
    return static_cast<JackAudioBackend*>(context)->process(frameCount);
}

int JackAudioBackend::xrunCallback(void* const context) noexcept
{
    static_cast<JackAudioBackend*>(context)->xrunCount_.fetch_add(
        1, std::memory_order_relaxed);
    return 0;
}

int JackAudioBackend::sampleRateCallback(
    const jack_nframes_t sampleRate,
    void* const context) noexcept
{
    static_cast<JackAudioBackend*>(context)->sampleRate_.store(
        static_cast<std::uint32_t>(sampleRate), std::memory_order_relaxed);
    return 0;
}

int JackAudioBackend::bufferSizeCallback(
    const jack_nframes_t bufferSize,
    void* const context) noexcept
{
    static_cast<JackAudioBackend*>(context)->advertisedBufferSize_.store(
        static_cast<std::uint32_t>(bufferSize), std::memory_order_relaxed);
    return 0;
}

void JackAudioBackend::shutdownCallback(void* const context) noexcept
{
    static_cast<JackAudioBackend*>(context)->serverShutdown_.store(
        true, std::memory_order_relaxed);
}

int JackAudioBackend::process(const jack_nframes_t frameCount) noexcept
{
    captureInput(frameCount);
    auto* const left = static_cast<jack_default_audio_sample_t*>(
        jack_port_get_buffer(outputLeft_, frameCount));
    auto* const right = static_cast<jack_default_audio_sample_t*>(
        jack_port_get_buffer(outputRight_, frameCount));

    if (processor_ != nullptr && left != nullptr && right != nullptr) {
        const auto totalFrames = static_cast<std::uint32_t>(frameCount);
        void* const midiBuffer = midiInput_ != nullptr
            ? jack_port_get_buffer(midiInput_, frameCount)
            : nullptr;

        if (midiProcessor_ == nullptr || midiBuffer == nullptr) {
            processor_->process(left, right, totalFrames);
        } else {
            std::uint32_t processedUntil = 0U;
            const auto eventCount = jack_midi_get_event_count(midiBuffer);
            for (std::uint32_t index = 0U; index < eventCount; ++index) {
                jack_midi_event_t event{};
                if (jack_midi_event_get(&event, midiBuffer, index) != 0
                    || event.time > frameCount) {
                    continue;
                }

                const auto eventFrame = static_cast<std::uint32_t>(event.time);
                if (eventFrame > processedUntil) {
                    processor_->process(
                        left + processedUntil,
                        right + processedUntil,
                        eventFrame - processedUntil);
                    processedUntil = eventFrame;
                }
                midiProcessor_->processMidiEvent(
                    event.buffer,
                    static_cast<std::size_t>(event.size));
            }
            if (processedUntil < totalFrames) {
                processor_->process(
                    left + processedUntil,
                    right + processedUntil,
                    totalFrames - processedUntil);
            }
        }
    } else {
        if (left != nullptr) {
            std::fill_n(left, static_cast<std::size_t>(frameCount), 0.0F);
        }
        if (right != nullptr) {
            std::fill_n(right, static_cast<std::size_t>(frameCount), 0.0F);
        }
    }

    mixInputMonitor(frameCount, left, right);
    callbackCount_.fetch_add(1, std::memory_order_relaxed);
    processedFrames_.fetch_add(
        static_cast<std::uint64_t>(frameCount), std::memory_order_relaxed);

    const auto frames = static_cast<std::uint32_t>(frameCount);
    lastCallbackFrames_.store(frames, std::memory_order_relaxed);

    auto minimum = minimumCallbackFrames_.load(std::memory_order_relaxed);
    while ((minimum == 0U || frames < minimum)
           && !minimumCallbackFrames_.compare_exchange_weak(
               minimum, frames, std::memory_order_relaxed, std::memory_order_relaxed)) {
    }

    auto maximum = maximumCallbackFrames_.load(std::memory_order_relaxed);
    while (frames > maximum
           && !maximumCallbackFrames_.compare_exchange_weak(
               maximum, frames, std::memory_order_relaxed, std::memory_order_relaxed)) {
    }

    return 0;
}

void JackAudioBackend::captureInput(const jack_nframes_t frameCount) noexcept
{
    const auto state = captureState_.load(std::memory_order_acquire);
    if (state == CaptureState::StopRequested) {
        captureState_.store(CaptureState::Finished, std::memory_order_release);
    }
    if (!captureSourceConnected_.load(std::memory_order_acquire)) return;
    const auto* left = static_cast<const jack_default_audio_sample_t*>(
        jack_port_get_buffer(captureLeft_, frameCount));
    const auto* right = static_cast<const jack_default_audio_sample_t*>(
        jack_port_get_buffer(captureRight_, frameCount));
    if (left == nullptr || right == nullptr) return;
    float peak = 0.0F;
    for (std::uint32_t frame = 0U; frame < frameCount; ++frame) {
        peak = std::max(peak, std::max(std::abs(left[frame]), std::abs(right[frame])));
    }
    inputPeakPermille_.store(static_cast<std::uint16_t>(
        std::min(peak, 2.0F) * 1000.0F), std::memory_order_relaxed);
    if (state != CaptureState::Recording || captureBuffer_ == nullptr) return;
    const auto offset = capturedFrames_.load(std::memory_order_relaxed);
    const auto remaining = captureCapacityFrames_ - offset;
    const auto toCopy = std::min<std::uint32_t>(remaining, frameCount);
    const auto gain = static_cast<float>(captureGainPermille_.load(
        std::memory_order_relaxed)) / 1000.0F;
    for (std::uint32_t frame = 0U; frame < toCopy; ++frame) {
        captureBuffer_[2U * (offset + frame)] = std::clamp(left[frame] * gain, -1.0F, 1.0F);
        captureBuffer_[2U * (offset + frame) + 1U] =
            std::clamp(right[frame] * gain, -1.0F, 1.0F);
    }
    capturedFrames_.store(offset + toCopy, std::memory_order_release);
    if (offset + toCopy >= captureCapacityFrames_) {
        captureState_.store(CaptureState::Finished, std::memory_order_release);
    }
}

void JackAudioBackend::mixInputMonitor(const jack_nframes_t frameCount,
                                        float* const left, float* const right) noexcept
{
    if (left == nullptr || right == nullptr
        || !inputMonitoring_.load(std::memory_order_acquire)
        || sourceIsMonitor_.load(std::memory_order_acquire)
        || !captureSourceConnected_.load(std::memory_order_acquire)) return;
    const auto* inputLeft = static_cast<const jack_default_audio_sample_t*>(
        jack_port_get_buffer(captureLeft_, frameCount));
    const auto* inputRight = static_cast<const jack_default_audio_sample_t*>(
        jack_port_get_buffer(captureRight_, frameCount));
    if (inputLeft == nullptr || inputRight == nullptr) return;
    const auto gain = static_cast<float>(captureGainPermille_.load(
        std::memory_order_relaxed)) / 1000.0F;
    for (std::uint32_t frame = 0U; frame < frameCount; ++frame) {
        left[frame] = std::clamp(left[frame] + inputLeft[frame] * gain, -1.0F, 1.0F);
        right[frame] = std::clamp(right[frame] + inputRight[frame] * gain, -1.0F, 1.0F);
    }
}

} // namespace groovebox::audio
