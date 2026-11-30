#include "groovebox/audio/AudioEngine.hpp"
#include "groovebox/audio/JackAudioBackend.hpp"
#include "groovebox/core/SpscQueue.hpp"
#include "groovebox/core/TerminalInput.hpp"
#include "groovebox/midi/MidiPadController.hpp"
#include "groovebox/sampler/SampleLoader.hpp"
#include "groovebox/sampler/SamplePlayer.hpp"
#include "groovebox/sequencer/StepSequencer.hpp"
#include "groovebox/ui/SdlInterface.hpp"
#include "groovebox/ui/UiModel.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <future>
#include <iomanip>
#include <iostream>
#include <limits>
#include <new>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

constexpr const char* kVersion = "0.6.0-m6-alpha";
constexpr unsigned int kWarmupSeconds = 5U;
constexpr unsigned int kGuiWarmupMilliseconds = 500U;
constexpr std::uint64_t kMaximumPadBytes = 1024ULL * 1024ULL * 1024ULL;
constexpr std::uint32_t kMaximumRecordingSeconds = 30U;
constexpr std::array<char, groovebox::audio::AudioEngine::kMaximumPads> kPadKeys{
    '1', '2', '3', '4',
    'q', 'w', 'e', 'r',
    'a', 's', 'd', 'f',
    'z', 'x', 'c', 'v'};
volatile std::sig_atomic_t gStopRequested = 0;

extern "C" void handleSignal(int)
{
    gStopRequested = 1;
}

void installSignalHandlers()
{
    gStopRequested = 0;
    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);
}

double bufferDurationMilliseconds(
    const std::uint32_t bufferFrames,
    const std::uint32_t sampleRate)
{
    if (sampleRate == 0U) {
        return 0.0;
    }
    return 1000.0 * static_cast<double>(bufferFrames) / static_cast<double>(sampleRate);
}

void printUsage(const char* const executable)
{
    std::cout
        << "Uso:\n"
        << "  " << executable << " --gui [uno.wav ... hasta 16]\n"
        << "  " << executable << " --pads uno.wav [dos.wav ... hasta 16]\n"
        << "  " << executable << " --sequence uno.wav [dos.wav ... hasta 16]\n"
        << "  " << executable << " archivo.wav\n"
        << "  " << executable << " --play archivo.wav\n"
        << "  " << executable << " --probe [segundos]\n"
        << "  " << executable << " --self-test\n"
        << "  " << executable << " --ui-self-test\n"
        << "  " << executable << " --version\n\n"
        << "M6 GUI: carga WAV, START/END, modos, pads, secuenciador y MIDI.\n"
        << "M4 terminal: --sequence conserva el secuenciador de texto.\n"
        << "M3 pads: MiniLab pads 1–8 o teclas 1234/qwer/asdf/zxcv.\n"
        << "M1 compatible: Espacio dispara o reinicia el sample; q termina.\n"
        << "Ejecuta las funciones de audio mediante pw-jack.\n";
}

bool parseDuration(const char* const text, unsigned int& durationSeconds)
{
    try {
        std::size_t processed = 0;
        const unsigned long parsed = std::stoul(text, &processed, 10);
        if (processed == 0U || text[processed] != '\0' || parsed == 0UL || parsed > 86400UL) {
            return false;
        }
        durationSeconds = static_cast<unsigned int>(parsed);
        return true;
    } catch (...) {
        return false;
    }
}

int runSelfTest()
{
    constexpr double expectedMilliseconds = 21.333333333333332;
    const double calculated = bufferDurationMilliseconds(1024U, 48000U);
    if (std::abs(calculated - expectedMilliseconds) > 0.000001
        || bufferDurationMilliseconds(128U, 0U) != 0.0) {
        std::cerr << "SELF-TEST FALLÓ: cálculo de duración de buffer.\n";
        return EXIT_FAILURE;
    }

    groovebox::core::SpscQueue<int, 4U> queue;
    int value = 0;
    if (!queue.push(7) || !queue.pop(value) || value != 7 || queue.pop(value)) {
        std::cerr << "SELF-TEST FALLÓ: cola SPSC.\n";
        return EXIT_FAILURE;
    }

    groovebox::sampler::SampleData sample;
    sample.sampleRate = 2U;
    sample.channels = 1U;
    sample.frameCount = 2U;
    sample.interleaved = {0.0F, 1.0F};
    groovebox::sampler::SamplePlayer player{sample};
    player.setOutputSampleRate(4U);
    static_cast<void>(player.trigger());
    std::array<float, 4U> left{};
    std::array<float, 4U> right{};
    player.process(left.data(), right.data(), static_cast<std::uint32_t>(left.size()));
    if (std::abs(left[0] - 0.0F) > 0.0001F
        || std::abs(left[1] - 0.5F) > 0.0001F
        || std::abs(left[2] - 1.0F) > 0.0001F
        || left != right) {
        std::cerr << "SELF-TEST FALLÓ: reproducción o interpolación.\n";
        return EXIT_FAILURE;
    }

    groovebox::sampler::SampleData padSample;
    padSample.sampleRate = 48000U;
    padSample.channels = 1U;
    padSample.frameCount = 4U;
    padSample.interleaved = {0.1F, 0.1F, 0.1F, 0.1F};
    std::vector<groovebox::sampler::SampleData> pads;
    pads.push_back(std::move(padSample));
    groovebox::audio::AudioEngine engine{pads};
    engine.setOutputSampleRate(48000U);
    if (!engine.setPadPlaybackMode(
            0U, groovebox::audio::AudioEngine::PlaybackMode::OneShot)) {
        std::cerr << "SELF-TEST FALLÓ: modo ONE SHOT.\n";
        return EXIT_FAILURE;
    }
    for (std::size_t trigger = 0; trigger < 17U; ++trigger) {
        if (!engine.triggerPad(0U)) {
            std::cerr << "SELF-TEST FALLÓ: comando de pad rechazado.\n";
            return EXIT_FAILURE;
        }
    }
    std::array<float, 1U> mixedLeft{};
    std::array<float, 1U> mixedRight{};
    engine.process(mixedLeft.data(), mixedRight.data(), 1U);
    if (std::abs(mixedLeft[0] - 1.0F) > 0.0001F
        || mixedLeft != mixedRight
        || engine.voiceStealCount() != 1U
        || engine.activeVoiceCount() != 16U
        || engine.peakActiveVoiceCount() != 16U) {
        std::cerr << "SELF-TEST FALLÓ: polifonía o robo de voces M2.\n";
        return EXIT_FAILURE;
    }

    groovebox::sampler::SampleData velocitySample;
    velocitySample.sampleRate = 48000U;
    velocitySample.channels = 1U;
    velocitySample.frameCount = 1U;
    velocitySample.interleaved = {0.5F};
    std::vector<groovebox::sampler::SampleData> velocityPads;
    velocityPads.push_back(std::move(velocitySample));
    groovebox::audio::AudioEngine velocityEngine{velocityPads};
    groovebox::midi::MidiPadController midiController{velocityEngine, 1U};
    midiController.setEnabled(true);
    const std::array<std::uint8_t, 3U> padOneNoteOn{0x99U, 36U, 64U};
    const std::array<std::uint8_t, 3U> keyboardNoteOn{0x90U, 48U, 100U};
    const std::array<std::uint8_t, 2U> malformedNoteOn{0x99U, 36U};
    midiController.processMidiEvent(padOneNoteOn.data(), padOneNoteOn.size());
    midiController.processMidiEvent(keyboardNoteOn.data(), keyboardNoteOn.size());
    midiController.processMidiEvent(malformedNoteOn.data(), malformedNoteOn.size());
    std::array<float, 1U> velocityLeft{};
    std::array<float, 1U> velocityRight{};
    velocityEngine.process(
        velocityLeft.data(), velocityRight.data(),
        static_cast<std::uint32_t>(velocityLeft.size()));
    const float expectedVelocitySample = 0.5F * (64.0F / 127.0F);
    if (std::abs(velocityLeft[0] - expectedVelocitySample) > 0.0001F
        || velocityLeft != velocityRight
        || midiController.eventCount() != 3U
        || midiController.acceptedNoteOnCount() != 1U
        || midiController.ignoredEventCount() != 1U
        || midiController.malformedEventCount() != 1U) {
        std::cerr << "SELF-TEST FALLÓ: mapeo MIDI o sensibilidad a velocidad M3.\n";
        return EXIT_FAILURE;
    }

    groovebox::sequencer::StepSequencer futureSequencer;
    if (!futureSequencer.setActiveStepCount(32U)
        || futureSequencer.activeStepCount() != 32U
        || !futureSequencer.setActiveStepCount(64U)
        || futureSequencer.activeStepCount() != 64U
        || futureSequencer.setActiveStepCount(24U)) {
        std::cerr << "SELF-TEST FALLÓ: extensión 16/32/64 del secuenciador.\n";
        return EXIT_FAILURE;
    }

    groovebox::ui::UiModel uiModel{8U};
    if (uiModel.padCount() != 8U
        || !uiModel.selectPad(7U)
        || uiModel.selectPad(8U)
        || !uiModel.toggleStep(15U)
        || uiModel.toggleStep(16U)
        || uiModel.selectedPattern() != static_cast<std::uint16_t>(1U << 15U)
        || !uiModel.setTempo(130U)
        || uiModel.setTempo(39U)) {
        std::cerr << "SELF-TEST FALLÓ: modelo de interfaz M5.\n";
        return EXIT_FAILURE;
    }
    if (uiModel.stepPadMask(15U) != static_cast<std::uint16_t>(1U << 7U)
        || !uiModel.selectStep(4U)
        || !uiModel.togglePadAtSelectedStep(2U)
        || uiModel.stepPadMask(4U) != static_cast<std::uint16_t>(1U << 2U)
        || uiModel.selectedStep() != 4U) {
        std::cerr << "SELF-TEST FALLÓ: snapshot de pads por paso.\n";
        return EXIT_FAILURE;
    }
    uiModel.selectPreviousStep();
    uiModel.selectNextStep();
    if (uiModel.selectedStep() != 4U || uiModel.placeActiveMarker(30000U)
        || uiModel.startPermille(7U) != 0U) {
        std::cerr << "SELF-TEST FALLÓ: clic en onda sin modo de edición.\n";
        return EXIT_FAILURE;
    }
    uiModel.toggleMarkerEditMode(groovebox::ui::MarkerEditMode::Start);
    if (!uiModel.placeActiveMarker(30000U) || uiModel.startPermille(7U) != 30000U) {
        std::cerr << "SELF-TEST FALLÓ: colocación START con I.\n";
        return EXIT_FAILURE;
    }
    uiModel.toggleMarkerEditMode(groovebox::ui::MarkerEditMode::End);
    if (!uiModel.placeActiveMarker(50000U) || uiModel.endPermille(7U) != 50000U) {
        std::cerr << "SELF-TEST FALLÓ: colocación END con K.\n";
        return EXIT_FAILURE;
    }
    uiModel.copyPadSettings(7U, 2U);
    if (uiModel.startPermille(2U) != 30000U
        || uiModel.endPermille(2U) != 50000U) {
        std::cerr << "SELF-TEST FALLÓ: copiar ajustes de pad.\n";
        return EXIT_FAILURE;
    }
    if (!uiModel.setEnvelope(7U, 150U, 750U, 325U)
        || !uiModel.selectPad(7U)
        || !uiModel.adjustEnvelope(0U, 1, false)
        || uiModel.attackMs(7U) != 160U
        || !uiModel.adjustEnvelope(1U, -1, false)
        || uiModel.sustainPermille(7U) != 725U) {
        std::cerr << "SELF-TEST FALLÓ: controles de envelope.\n";
        return EXIT_FAILURE;
    }
    uiModel.copyPadSettings(7U, 2U);
    if (uiModel.attackMs(2U) != 160U || uiModel.sustainPermille(2U) != 725U
        || uiModel.releaseMs(2U) != 325U) {
        std::cerr << "SELF-TEST FALLÓ: copia de envelope.\n";
        return EXIT_FAILURE;
    }
    if (!uiModel.setMixer(7U, 500U, -35, 12)
        || !uiModel.adjustMixer(0U, 1, false)
        || uiModel.volumePermille(7U) != 525U
        || !uiModel.adjustMixer(1U, 1, false)
        || uiModel.panPercent(7U) != -30) {
        std::cerr << "SELF-TEST FALLÓ: controles de volumen/pan/pitch.\n";
        return EXIT_FAILURE;
    }
    uiModel.copyPadSettings(7U, 2U);
    if (uiModel.volumePermille(2U) != 525U || uiModel.panPercent(2U) != -30
        || uiModel.pitchSemitones(2U) != 12) {
        std::cerr << "SELF-TEST FALLÓ: copia de mixer.\n";
        return EXIT_FAILURE;
    }
    uiModel.selectNextPad();
    const auto padAction = groovebox::ui::SdlInterface::actionAt(50, 145, 8U);
    const auto stepAction = groovebox::ui::SdlInterface::actionAt(513, 145, 8U);
    const auto playAction = groovebox::ui::SdlInterface::actionAt(342, 28, 8U);
    const auto loadAction = groovebox::ui::SdlInterface::actionAt(50, 512, 8U);
    const auto modeAction = groovebox::ui::SdlInterface::actionAt(50, 560, 8U);
    const auto startAction = groovebox::ui::SdlInterface::actionAt(256, 520, 8U);
    const auto endAction = groovebox::ui::SdlInterface::actionAt(895, 520, 8U, true);
    const auto emptyAction = groovebox::ui::SdlInterface::actionAt(10, 700, 8U);
    if (uiModel.selectedPad() != 0U
        || padAction.type != groovebox::ui::ActionType::TriggerAndSelectPad
        || padAction.index != 0U
        || stepAction.type != groovebox::ui::ActionType::SelectStep
        || stepAction.index != 0U
        || playAction.type != groovebox::ui::ActionType::TogglePlayback
        || loadAction.type != groovebox::ui::ActionType::LoadSample
        || modeAction.type != groovebox::ui::ActionType::CyclePlaybackMode
        || startAction.type != groovebox::ui::ActionType::PlaceMarker
        || startAction.value != 0U
        || endAction.type != groovebox::ui::ActionType::PlaceMarker
        || endAction.value < 65400U
        || groovebox::ui::SdlInterface::actionAt(52, 548, 8U).type
            != groovebox::ui::ActionType::None
        || groovebox::ui::SdlInterface::actionAt(170, 512, 8U).type
            != groovebox::ui::ActionType::ClearSample
        || groovebox::ui::SdlInterface::actionAt(760, 490, 8U).type
            != groovebox::ui::ActionType::None
        || groovebox::ui::SdlInterface::actionAt(260, 400, 16U).type
            != groovebox::ui::ActionType::TriggerAndSelectPad
        || groovebox::ui::SdlInterface::actionAt(260, 520, 16U).type
            != groovebox::ui::ActionType::PlaceMarker
        || groovebox::ui::SdlInterface::actionAt(392, 472, 16U).type
            != groovebox::ui::ActionType::CopyPad
        || groovebox::ui::SdlInterface::actionAt(496, 472, 16U).type
            != groovebox::ui::ActionType::PastePad
        || groovebox::ui::SdlInterface::actionAt(600, 472, 16U).type
            != groovebox::ui::ActionType::CropPad
        || groovebox::ui::SdlInterface::actionAt(50, 605, 16U).type
            != groovebox::ui::ActionType::ToggleRecordMode
        || groovebox::ui::SdlInterface::actionAt(176, 605, 16U).type
            != groovebox::ui::ActionType::NextCaptureSource
        || groovebox::ui::SdlInterface::actionAt(360, 605, 16U).type
            != groovebox::ui::ActionType::ToggleInputMonitoring
        || groovebox::ui::SdlInterface::actionAt(480, 605, 16U).type
            != groovebox::ui::ActionType::CaptureGainDown
        || groovebox::ui::SdlInterface::actionAt(655, 605, 16U).type
            != groovebox::ui::ActionType::CaptureGainUp
        || groovebox::ui::SdlInterface::actionAt(50, 640, 16U).type
            != groovebox::ui::ActionType::ToggleMixerPage
        || groovebox::ui::SdlInterface::actionAt(50, 670, 16U).type
            != groovebox::ui::ActionType::EnvelopeDown
        || groovebox::ui::SdlInterface::actionAt(440, 420, 16U).type
            != groovebox::ui::ActionType::None
        || emptyAction.type != groovebox::ui::ActionType::None) {
        std::cerr << "SELF-TEST FALLÓ: áreas interactivas M6.\n";
        return EXIT_FAILURE;
    }

    groovebox::sampler::SampleData sequenceSample;
    sequenceSample.sampleRate = 16U;
    sequenceSample.channels = 1U;
    sequenceSample.frameCount = 1U;
    sequenceSample.interleaved = {0.25F};
    std::vector<groovebox::sampler::SampleData> sequencePads;
    sequencePads.push_back(std::move(sequenceSample));
    groovebox::audio::AudioEngine sequenceEngine{sequencePads};
    sequenceEngine.setOutputSampleRate(16U);
    if (!sequenceEngine.toggleSequencerStep(0U, 0U)
        || !sequenceEngine.toggleSequencerStep(0U, 1U)
        || !sequenceEngine.setSequencerTempo(60U)
        || !sequenceEngine.setSequencerRunning(true)) {
        std::cerr << "SELF-TEST FALLÓ: comandos del secuenciador M4.\n";
        return EXIT_FAILURE;
    }
    std::array<float, 9U> sequenceLeft{};
    std::array<float, 9U> sequenceRight{};
    sequenceEngine.process(
        sequenceLeft.data(), sequenceRight.data(),
        static_cast<std::uint32_t>(sequenceLeft.size()));
    if (std::abs(sequenceLeft[0] - 0.25F) > 0.0001F
        || std::abs(sequenceLeft[4] - 0.25F) > 0.0001F
        || sequenceLeft[1] != 0.0F
        || sequenceLeft[5] != 0.0F
        || sequenceLeft != sequenceRight
        || sequenceEngine.sequencerTriggerCount() != 2U
        || sequenceEngine.sequencerStepCount() != 3U
        || sequenceEngine.sequencerTempo() != 60U
        || !sequenceEngine.sequencerIsRunning()
        || sequenceEngine.droppedCommandCount() != 0U) {
        std::cerr << "SELF-TEST FALLÓ: temporización del secuenciador M4.\n";
        return EXIT_FAILURE;
    }
    if (!sequenceEngine.setSequencerRunning(false)) {
        std::cerr << "SELF-TEST FALLÓ: pausa del secuenciador M4.\n";
        return EXIT_FAILURE;
    }
    std::array<float, 8U> pausedLeft{};
    std::array<float, 8U> pausedRight{};
    sequenceEngine.process(
        pausedLeft.data(), pausedRight.data(),
        static_cast<std::uint32_t>(pausedLeft.size()));
    if (sequenceEngine.sequencerStepCount() != 3U
        || sequenceEngine.sequencerTriggerCount() != 2U
        || sequenceEngine.sequencerIsRunning()
        || pausedLeft != pausedRight) {
        std::cerr << "SELF-TEST FALLÓ: transporte pausado M4.\n";
        return EXIT_FAILURE;
    }

    groovebox::sampler::SampleData secondStepSample;
    secondStepSample.sampleRate = 16U;
    secondStepSample.channels = 1U;
    secondStepSample.frameCount = 1U;
    secondStepSample.interleaved = {0.125F};
    std::vector<groovebox::sampler::SampleData> snapshotPads(2U, secondStepSample);
    groovebox::audio::AudioEngine snapshotEngine{snapshotPads};
    snapshotEngine.setOutputSampleRate(16U);
    static_cast<void>(snapshotEngine.toggleSequencerStep(0U, 0U));
    static_cast<void>(snapshotEngine.toggleSequencerStep(1U, 0U));
    static_cast<void>(snapshotEngine.setSequencerRunning(true));
    std::array<float, 1U> snapshotLeft{};
    std::array<float, 1U> snapshotRight{};
    snapshotEngine.process(snapshotLeft.data(), snapshotRight.data(), 1U);
    if (std::abs(snapshotLeft[0] - 0.25F) > 0.0001F
        || snapshotEngine.sequencerTriggerCount() != 2U) {
        std::cerr << "SELF-TEST FALLÓ: múltiples pads en un mismo paso.\n";
        return EXIT_FAILURE;
    }

    groovebox::sampler::SampleData samplerSample;
    samplerSample.sampleRate = 8U;
    samplerSample.channels = 1U;
    samplerSample.frameCount = 8U;
    samplerSample.interleaved.assign(8U, 0.25F);
    groovebox::sampler::SampleData croppedSample;
    std::string cropError;
    if (!groovebox::sampler::SampleLoader::crop(
            samplerSample, 16384U, 49152U, croppedSample, cropError)
        || croppedSample.frameCount != 4U
        || croppedSample.interleaved.size() != 4U
        || croppedSample.waveformMinimum.size()
            != groovebox::sampler::SampleData::kWaveformPointCount) {
        std::cerr << "SELF-TEST FALLÓ: recorte de sample en memoria: "
                  << cropError << '\n';
        return EXIT_FAILURE;
    }
    groovebox::sampler::SampleData recordedSample;
    std::string recordError;
    if (!groovebox::sampler::SampleLoader::fromRecording(
            {0.1F, -0.1F, 0.2F, -0.2F}, 48000U, "test",
            recordedSample, recordError)
        || recordedSample.channels != 2U
        || recordedSample.frameCount != 2U
        || recordedSample.waveformMaximum.size()
            != groovebox::sampler::SampleData::kWaveformPointCount) {
        std::cerr << "SELF-TEST FALLÓ: preparación de grabación: "
                  << recordError << '\n';
        return EXIT_FAILURE;
    }
    std::vector<groovebox::sampler::SampleData> samplerPads;
    samplerPads.push_back(std::move(samplerSample));
    groovebox::audio::AudioEngine samplerEngine{samplerPads};
    samplerEngine.setOutputSampleRate(8U);
    std::array<float, 1U> samplerLeft{};
    std::array<float, 1U> samplerRight{};
    static_cast<void>(samplerEngine.triggerPad(0U));
    samplerEngine.process(samplerLeft.data(), samplerRight.data(), 1U);
    if (samplerEngine.activePadMask() != 1U
        || samplerEngine.padPlayheadPosition(0U) == 0U) {
        std::cerr << "SELF-TEST FALLÓ: cursor de reproducción del pad.\n";
        return EXIT_FAILURE;
    }
    static_cast<void>(samplerEngine.triggerPad(0U));
    samplerEngine.process(samplerLeft.data(), samplerRight.data(), 1U);
    if (samplerEngine.activeVoiceCount() != 0U
        || !samplerEngine.setPadRegion(0U, 16384U, 49151U)
        || !samplerEngine.setPadPlaybackMode(
            0U, groovebox::audio::AudioEngine::PlaybackMode::Loop)) {
        std::cerr << "SELF-TEST FALLÓ: Toggle o configuración START/END M6.\n";
        return EXIT_FAILURE;
    }
    static_cast<void>(samplerEngine.triggerPad(0U));
    samplerEngine.process(samplerLeft.data(), samplerRight.data(), 1U);
    static_cast<void>(samplerEngine.panic());
    samplerEngine.process(samplerLeft.data(), samplerRight.data(), 1U);
    if (samplerEngine.activeVoiceCount() != 0U) {
        std::cerr << "SELF-TEST FALLÓ: Panic M6.\n";
        return EXIT_FAILURE;
    }

    groovebox::sampler::SampleData envelopeSample;
    envelopeSample.sampleRate = 1000U;
    envelopeSample.channels = 1U;
    envelopeSample.frameCount = 20U;
    envelopeSample.interleaved.assign(20U, 1.0F);
    std::vector<groovebox::sampler::SampleData> envelopePads;
    envelopePads.push_back(std::move(envelopeSample));
    groovebox::audio::AudioEngine envelopeEngine{envelopePads};
    envelopeEngine.setOutputSampleRate(1000U);
    static_cast<void>(envelopeEngine.setPadPlaybackMode(
        0U, groovebox::audio::AudioEngine::PlaybackMode::Gate));
    static_cast<void>(envelopeEngine.setPadEnvelope(0U, 4U, 500U, 4U));
    static_cast<void>(envelopeEngine.triggerPad(0U));
    std::array<float, 4U> attackLeft{};
    std::array<float, 4U> attackRight{};
    envelopeEngine.process(attackLeft.data(), attackRight.data(), 4U);
    if (std::abs(attackLeft[0] - 0.125F) > 0.001F
        || std::abs(attackLeft[3] - 0.5F) > 0.001F) {
        std::cerr << "SELF-TEST FALLÓ: ataque/sustain por pad.\n";
        return EXIT_FAILURE;
    }
    static_cast<void>(envelopeEngine.releasePad(0U));
    std::array<float, 4U> releaseLeft{};
    std::array<float, 4U> releaseRight{};
    envelopeEngine.process(releaseLeft.data(), releaseRight.data(), 4U);
    if (std::abs(releaseLeft[0] - 0.5F) > 0.001F
        || std::abs(releaseLeft[3] - 0.125F) > 0.001F
        || envelopeEngine.activeVoiceCount() != 0U) {
        std::cerr << "SELF-TEST FALLÓ: release por pad.\n";
        return EXIT_FAILURE;
    }
    groovebox::sampler::SampleData mixerSample;
    mixerSample.sampleRate = 8U;
    mixerSample.channels = 1U;
    mixerSample.frameCount = 8U;
    mixerSample.interleaved = {0.1F, 0.2F, 0.3F, 0.4F,
                               0.5F, 0.6F, 0.7F, 0.8F};
    std::vector<groovebox::sampler::SampleData> mixerPads;
    mixerPads.push_back(std::move(mixerSample));
    groovebox::audio::AudioEngine mixerEngine{mixerPads};
    mixerEngine.setOutputSampleRate(8U);
    static_cast<void>(mixerEngine.setPadMixer(0U, 500U, 100, 12));
    static_cast<void>(mixerEngine.triggerPad(0U));
    std::array<float, 1U> mixerLeft{};
    std::array<float, 1U> mixerRight{};
    mixerEngine.process(mixerLeft.data(), mixerRight.data(), 1U);
    if (std::abs(mixerLeft[0]) > 0.0001F
        || std::abs(mixerRight[0] - 0.05F) > 0.0001F) {
        std::cerr << "SELF-TEST FALLÓ: volumen/pan del pad.\n";
        return EXIT_FAILURE;
    }
    mixerEngine.process(mixerLeft.data(), mixerRight.data(), 1U);
    if (std::abs(mixerRight[0] - 0.15F) > 0.0001F) {
        std::cerr << "SELF-TEST FALLÓ: pitch +12 semitonos.\n";
        return EXIT_FAILURE;
    }
    static_cast<void>(mixerEngine.setPadMixer(0U, 1000U, -100, 0));
    mixerEngine.process(mixerLeft.data(), mixerRight.data(), 1U);
    if (std::abs(mixerLeft[0] - 0.5F) > 0.0001F
        || std::abs(mixerRight[0]) > 0.0001F) {
        std::cerr << "SELF-TEST FALLÓ: mixer no actualiza la voz activa.\n";
        return EXIT_FAILURE;
    }
    if (!samplerEngine.setPadPlaybackMode(
            0U, groovebox::audio::AudioEngine::PlaybackMode::Gate)
        || !samplerEngine.triggerPad(0U)) {
        std::cerr << "SELF-TEST FALLÓ: activación Gate.\n";
        return EXIT_FAILURE;
    }
    samplerEngine.process(samplerLeft.data(), samplerRight.data(), 1U);
    if (samplerEngine.activeVoiceCount() != 1U || !samplerEngine.releasePad(0U)) {
        std::cerr << "SELF-TEST FALLÓ: Gate activo.\n";
        return EXIT_FAILURE;
    }
    samplerEngine.process(samplerLeft.data(), samplerRight.data(), 1U);
    if (samplerEngine.activeVoiceCount() != 0U) {
        std::cerr << "SELF-TEST FALLÓ: Gate no se detuvo al soltar.\n";
        return EXIT_FAILURE;
    }
    if (!samplerEngine.setPadPlaybackMode(
            0U, groovebox::audio::AudioEngine::PlaybackMode::Loop)
        || !samplerEngine.triggerPad(0U)) {
        std::cerr << "SELF-TEST FALLÓ: activación Loop.\n";
        return EXIT_FAILURE;
    }
    std::array<float, 9U> loopLeft{};
    std::array<float, 9U> loopRight{};
    samplerEngine.process(loopLeft.data(), loopRight.data(), 9U);
    if (samplerEngine.activeVoiceCount() != 1U || !samplerEngine.triggerPad(0U)) {
        std::cerr << "SELF-TEST FALLÓ: Loop no se mantiene activo.\n";
        return EXIT_FAILURE;
    }
    samplerEngine.process(samplerLeft.data(), samplerRight.data(), 1U);
    if (samplerEngine.activeVoiceCount() != 0U) {
        std::cerr << "SELF-TEST FALLÓ: Loop no se detuvo al segundo toque.\n";
        return EXIT_FAILURE;
    }

    groovebox::ui::UiModel markerModel{1U};
    markerModel.toggleMarkerEditMode(groovebox::ui::MarkerEditMode::Start);
    markerModel.zoomIn();
    if (markerModel.viewEnd() - markerModel.viewStart() >=
            groovebox::audio::AudioEngine::kRegionResolution
        || !markerModel.moveActiveMarker(1, true)
        || markerModel.startPermille(0U) != 1U) {
        std::cerr << "SELF-TEST FALLÓ: zoom o edición fina del marcador.\n";
        return EXIT_FAILURE;
    }

    std::cout << "SELF-TEST OK\n";
    return EXIT_SUCCESS;
}

int runUiSelfTest()
{
    groovebox::ui::SdlInterface interface;
    std::string errorMessage;
    if (!interface.open(errorMessage)) {
        std::cerr << "UI-SELF-TEST FALLÓ: " << errorMessage << '\n';
        return EXIT_FAILURE;
    }

    SDL_Event ignoredMotion{};
    ignoredMotion.type = SDL_MOUSEMOTION;
    for (int index = 0; index < 128; ++index) {
        static_cast<void>(SDL_PushEvent(&ignoredMotion));
    }
    SDL_Event click{};
    click.type = SDL_MOUSEBUTTONDOWN;
    click.button.button = SDL_BUTTON_LEFT;
    click.button.x = 342;
    click.button.y = 28;
    static_cast<void>(SDL_PushEvent(&click));
    if (interface.waitAction(8U, 0).type
        != groovebox::ui::ActionType::TogglePlayback) {
        std::cerr << "UI-SELF-TEST FALLÓ: cola de eventos congestionada.\n";
        return EXIT_FAILURE;
    }

    const auto expectKeyAction = [&](const Uint32 eventType, const SDL_Keycode key,
                                     const SDL_Keymod modifiers,
                                     const groovebox::ui::ActionType expected) {
        SDL_Event keyEvent{};
        keyEvent.type = eventType;
        keyEvent.key.keysym.sym = key;
        keyEvent.key.keysym.mod = modifiers;
        const auto pushed = SDL_PushEvent(&keyEvent);
        const auto actual = interface.waitAction(16U, 10).type;
        if (actual != expected) {
            std::cerr << "Tecla " << SDL_GetKeyName(key)
                      << " pushed=" << pushed
                      << ": esperado=" << static_cast<int>(expected)
                      << " recibido=" << static_cast<int>(actual) << '\n';
        }
        return actual == expected;
    };
    if (!expectKeyAction(SDL_KEYDOWN, SDLK_i, KMOD_NONE,
            groovebox::ui::ActionType::ToggleStartEdit)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_k, KMOD_NONE,
            groovebox::ui::ActionType::ToggleEndEdit)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_F10, KMOD_NONE,
            groovebox::ui::ActionType::ZoomIn)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_DELETE, KMOD_SHIFT,
            groovebox::ui::ActionType::ClearSample)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_TAB, KMOD_NONE,
            groovebox::ui::ActionType::ToggleStepEditMode)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_F2, KMOD_NONE,
            groovebox::ui::ActionType::CopyPad)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_F3, KMOD_NONE,
            groovebox::ui::ActionType::PastePad)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_F4, KMOD_NONE,
            groovebox::ui::ActionType::CropPad)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_F5, KMOD_NONE,
            groovebox::ui::ActionType::ToggleRecordMode)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_F6, KMOD_NONE,
            groovebox::ui::ActionType::NextCaptureSource)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_F7, KMOD_NONE,
            groovebox::ui::ActionType::ToggleMixerPage)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_F12, KMOD_NONE,
            groovebox::ui::ActionType::ToggleInputMonitoring)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_COMMA, KMOD_NONE,
            groovebox::ui::ActionType::CaptureGainDown)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_PERIOD, KMOD_NONE,
            groovebox::ui::ActionType::CaptureGainUp)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_F11, KMOD_NONE,
            groovebox::ui::ActionType::CycleEnvelopeParameter)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_PAGEUP, KMOD_NONE,
            groovebox::ui::ActionType::EnvelopeUp)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_PAGEDOWN, KMOD_NONE,
            groovebox::ui::ActionType::EnvelopeDown)
        || !expectKeyAction(SDL_KEYDOWN, SDLK_1, KMOD_NONE,
            groovebox::ui::ActionType::PadKey)
        || !expectKeyAction(SDL_KEYUP, SDLK_1, KMOD_NONE,
            groovebox::ui::ActionType::ReleasePad)) {
        std::cerr << "UI-SELF-TEST FALLÓ: mapa de teclado M6.\n";
        return EXIT_FAILURE;
    }

    SDL_Event padDown{};
    padDown.type = SDL_MOUSEBUTTONDOWN;
    padDown.button.button = SDL_BUTTON_LEFT;
    padDown.button.x = 50;
    padDown.button.y = 145;
    static_cast<void>(SDL_PushEvent(&padDown));
    const auto pressed = interface.waitAction(16U, 10);
    SDL_Event padUp{};
    padUp.type = SDL_MOUSEBUTTONUP;
    padUp.button.button = SDL_BUTTON_LEFT;
    padUp.button.x = 900;
    padUp.button.y = 700;
    static_cast<void>(SDL_PushEvent(&padUp));
    const auto released = interface.waitAction(16U, 10);
    if (pressed.type != groovebox::ui::ActionType::TriggerAndSelectPad
        || pressed.index != 0U
        || released.type != groovebox::ui::ActionType::ReleasePad
        || released.index != 0U) {
        std::cerr << "UI-SELF-TEST FALLÓ: liberación del pad de mouse.\n";
        return EXIT_FAILURE;
    }
    SDL_Event heldKey{};
    heldKey.type = SDL_KEYDOWN;
    heldKey.key.keysym.sym = SDLK_1;
    static_cast<void>(SDL_PushEvent(&heldKey));
    static_cast<void>(interface.waitAction(16U, 10));
    SDL_Event lostFocus{};
    lostFocus.type = SDL_WINDOWEVENT;
    lostFocus.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
    static_cast<void>(SDL_PushEvent(&lostFocus));
    const auto focusRelease = interface.waitAction(16U, 10);
    if (focusRelease.type != groovebox::ui::ActionType::ReleaseHeldPads
        || focusRelease.value != 1U) {
        std::cerr << "UI-SELF-TEST FALLÓ: liberación al perder foco.\n";
        return EXIT_FAILURE;
    }

    groovebox::ui::UiModel model{8U};
    static_cast<void>(model.toggleStep(0U));
    static_cast<void>(model.toggleStep(4U));
    static_cast<void>(model.setTempo(130U));
    model.setRunning(true);
    groovebox::ui::RuntimeSnapshot runtime{};
    runtime.currentStep = 4U;
    runtime.activeVoices = 3U;
    runtime.midiConnected = true;
    interface.render(model, runtime);
    interface.close();
    std::cout << "UI-SELF-TEST OK\n";
    return EXIT_SUCCESS;
}

int runProbe(const unsigned int durationSeconds)
{
    groovebox::audio::JackAudioBackend backend;
    std::string errorMessage;

    if (!backend.open(errorMessage) || !backend.activate(errorMessage)) {
        std::cerr << "ERROR: " << errorMessage << '\n';
        return EXIT_FAILURE;
    }

    backend.connectToPhysicalPlayback(std::cout);
    const auto sampleRate = backend.sampleRate();
    const auto advertisedBufferSize = backend.advertisedBufferSize();
    std::cout << std::fixed << std::setprecision(2)
              << "\nOGRO M4 — sonda JACK silenciosa compatible con M0\n"
              << "Sample rate: " << sampleRate << " Hz\n"
              << "Buffer anunciado por JACK: " << advertisedBufferSize << " frames\n"
              << "Duración anunciada por bloque: "
              << bufferDurationMilliseconds(advertisedBufferSize, sampleRate) << " ms\n"
              << "Calentamiento: " << kWarmupSeconds << " s\n"
              << "Medición: " << durationSeconds << " s\n";
    backend.printLatency(std::cout);
    std::cout << "No se generará sonido. Ctrl+C termina la prueba limpiamente.\n\n";

    installSignalHandlers();
    std::cout << "Calentando el grafo de audio...\n";
    const auto warmupEnd = std::chrono::steady_clock::now()
        + std::chrono::seconds(kWarmupSeconds);
    while (gStopRequested == 0 && !backend.serverWasShutdown()
           && std::chrono::steady_clock::now() < warmupEnd) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    const auto baselineCallbacks = backend.callbackCount();
    const auto baselineFrames = backend.processedFrames();
    const auto startupXruns = backend.xrunCount();
    const auto actualCallbackFrames = backend.lastCallbackFrames();
    std::cout << "Calentamiento terminado"
              << " | callbacks=" << baselineCallbacks
              << " | xruns de arranque=" << startupXruns
              << " | frames por callback=" << actualCallbackFrames << "\n";

    if (actualCallbackFrames != 0U && actualCallbackFrames != advertisedBufferSize) {
        std::cout << "AVISO: JACK anunció " << advertisedBufferSize
                  << " frames, pero process() recibió " << actualCallbackFrames << ".\n";
    }
    if (gStopRequested != 0 || backend.serverWasShutdown()) {
        const bool serverShutdown = backend.serverWasShutdown();
        backend.close();
        std::cout << "Prueba detenida durante el calentamiento.\n";
        return serverShutdown ? EXIT_FAILURE : EXIT_SUCCESS;
    }

    std::cout << "\nComienza la medición estable.\n";
    const auto start = std::chrono::steady_clock::now();
    auto nextReport = start + std::chrono::seconds(1);
    while (gStopRequested == 0 && !backend.serverWasShutdown()) {
        std::this_thread::sleep_until(nextReport);
        const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now() - start);
        const auto measuredCallbacks = backend.callbackCount() - baselineCallbacks;
        const auto measuredFrames = backend.processedFrames() - baselineFrames;
        const auto measuredXruns = backend.xrunCount() - startupXruns;

        if (elapsed.count() == 1 || elapsed.count() % 5 == 0
            || elapsed.count() >= static_cast<std::int64_t>(durationSeconds)) {
            std::cout << "t=" << elapsed.count() << " s"
                      << " | callbacks=" << measuredCallbacks
                      << " | frames=" << measuredFrames
                      << " | callback=" << backend.lastCallbackFrames() << " frames"
                      << " | xruns medición=" << measuredXruns
                      << " | carga JACK=" << std::setprecision(2)
                      << backend.serverCpuLoad() << "%\n";
        }
        if (elapsed.count() >= static_cast<std::int64_t>(durationSeconds)) {
            break;
        }
        nextReport += std::chrono::seconds(1);
    }

    const bool serverShutdown = backend.serverWasShutdown();
    const auto callbacks = backend.callbackCount() - baselineCallbacks;
    const auto frames = backend.processedFrames() - baselineFrames;
    const auto measuredXruns = backend.xrunCount() - startupXruns;
    const auto minimumCallbackFrames = backend.minimumCallbackFrames();
    const auto maximumCallbackFrames = backend.maximumCallbackFrames();
    const double averageFrames = callbacks == 0U
        ? 0.0
        : static_cast<double>(frames) / static_cast<double>(callbacks);
    backend.close();

    std::cout << "\nResumen M0 — fase medida\n"
              << "Callbacks medidos: " << callbacks << '\n'
              << "Frames medidos: " << frames << '\n'
              << "Frames por callback, promedio: " << std::setprecision(2)
              << averageFrames << '\n'
              << "Frames por callback, rango total: " << minimumCallbackFrames
              << "–" << maximumCallbackFrames << '\n'
              << "Xruns durante calentamiento: " << startupXruns << '\n'
              << "Xruns durante medición: " << measuredXruns << '\n'
              << "Servidor desconectado inesperadamente: "
              << (serverShutdown ? "sí" : "no") << '\n';
    return serverShutdown ? EXIT_FAILURE : EXIT_SUCCESS;
}

int runPlayer(const std::string& path)
{
    groovebox::sampler::SampleData sample;
    std::string errorMessage;
    if (!groovebox::sampler::SampleLoader::loadWav(path, sample, errorMessage)) {
        std::cerr << "ERROR WAV: " << errorMessage << '\n';
        return EXIT_FAILURE;
    }

    std::cout << std::fixed << std::setprecision(3)
              << "WAV cargado completamente antes de iniciar audio\n"
              << "Archivo: " << sample.path << '\n'
              << "Formato: " << sample.container << " / " << sample.subtype << '\n'
              << "Canales: " << sample.channels << '\n'
              << "Sample rate original: " << sample.sampleRate << " Hz\n"
              << "Frames: " << sample.frameCount << '\n'
              << "Duración: " << sample.durationSeconds() << " s\n";

    groovebox::sampler::SamplePlayer player{sample};
    groovebox::audio::JackAudioBackend backend{&player};
    if (!backend.open(errorMessage)) {
        std::cerr << "ERROR: " << errorMessage << '\n';
        return EXIT_FAILURE;
    }
    player.setOutputSampleRate(backend.sampleRate());
    if (!backend.activate(errorMessage)) {
        std::cerr << "ERROR: " << errorMessage << '\n';
        return EXIT_FAILURE;
    }
    backend.connectToPhysicalPlayback(std::cout);

    groovebox::core::TerminalInput terminal;
    if (!terminal.isInteractive()) {
        backend.close();
        std::cerr << "ERROR: la reproducción interactiva necesita una terminal TTY.\n";
        return EXIT_FAILURE;
    }

    installSignalHandlers();
    std::cout << "\nOGRO M1 lista"
              << " | salida=" << backend.sampleRate() << " Hz"
              << " | buffer=" << backend.advertisedBufferSize() << " frames\n"
              << "[Espacio] disparar/reiniciar  [q] salir  [Ctrl+C] salir\n";

    while (gStopRequested == 0 && !backend.serverWasShutdown()) {
        char key = '\0';
        if (!terminal.readKey(key, 50)) {
            continue;
        }
        if (key == ' ') {
            if (!player.trigger()) {
                std::cout << "Aviso: cola de disparos llena.\n";
            }
        } else if (key == 'q' || key == 'Q') {
            break;
        }
    }

    const bool serverShutdown = backend.serverWasShutdown();
    const auto xruns = backend.xrunCount();
    const auto callbacks = backend.callbackCount();
    backend.close();

    std::cout << "\nResumen M1\n"
              << "Disparos aceptados: " << player.acceptedTriggerCount() << '\n'
              << "Disparos descartados: " << player.droppedTriggerCount() << '\n'
              << "Callbacks: " << callbacks << '\n'
              << "Xruns: " << xruns << '\n'
              << "Servidor desconectado inesperadamente: "
              << (serverShutdown ? "sí" : "no") << '\n';
    return serverShutdown ? EXIT_FAILURE : EXIT_SUCCESS;
}

bool loadPadSamples(
    const std::vector<std::string>& paths,
    const char* const milestone,
    std::vector<groovebox::sampler::SampleData>& samples,
    std::uint64_t& totalDecodedBytes)
{
    if (paths.empty() || paths.size() > groovebox::audio::AudioEngine::kMaximumPads) {
        std::cerr << milestone << " necesita entre 1 y 16 rutas WAV.\n";
        return false;
    }

    samples.clear();
    samples.reserve(paths.size());
    totalDecodedBytes = 0U;

    std::cout << "OGRO " << milestone
              << " — cargando pads antes de activar audio\n";
    for (std::size_t index = 0; index < paths.size(); ++index) {
        groovebox::sampler::SampleData sample;
        std::string errorMessage;
        if (!groovebox::sampler::SampleLoader::loadWav(
                paths[index], sample, errorMessage)) {
            std::cerr << "ERROR WAV en pad " << (index + 1U)
                      << " [" << kPadKeys[index] << "]: " << errorMessage << '\n';
            return false;
        }

        const auto decodedBytes = static_cast<std::uint64_t>(sample.interleaved.size())
            * static_cast<std::uint64_t>(sizeof(float));
        if (decodedBytes > kMaximumPadBytes - totalDecodedBytes) {
            std::cerr << "ERROR: los pads exceden el límite de 1 GiB decodificado.\n";
            return false;
        }
        totalDecodedBytes += decodedBytes;

        std::cout << "Pad " << (index + 1U) << " [" << kPadKeys[index] << "]"
                  << " | " << sample.container << ' ' << sample.subtype
                  << " | " << sample.channels << " canal(es)"
                  << " | " << sample.sampleRate << " Hz"
                  << " | " << std::fixed << std::setprecision(3)
                  << sample.durationSeconds() << " s"
                  << " | " << sample.path << '\n';
        samples.push_back(std::move(sample));
    }
    return true;
}

int runPads(const std::vector<std::string>& paths)
{
    std::vector<groovebox::sampler::SampleData> samples;
    std::uint64_t totalDecodedBytes = 0U;
    if (!loadPadSamples(paths, "M3", samples, totalDecodedBytes)) {
        return EXIT_FAILURE;
    }

    groovebox::audio::AudioEngine engine{samples};
    groovebox::midi::MidiPadController midiController{engine, samples.size()};
    groovebox::audio::JackAudioBackend backend{&engine, &midiController};
    std::string errorMessage;
    if (!backend.open(errorMessage)) {
        std::cerr << "ERROR: " << errorMessage << '\n';
        return EXIT_FAILURE;
    }
    engine.setOutputSampleRate(backend.sampleRate());
    if (!backend.activate(errorMessage)) {
        std::cerr << "ERROR: " << errorMessage << '\n';
        return EXIT_FAILURE;
    }
    backend.connectToPhysicalPlayback(std::cout);
    const bool midiConnected = backend.connectMidiInput(std::cout);

    installSignalHandlers();
    std::cout << "Calentamiento M3: " << kWarmupSeconds
              << " s de silencio antes de habilitar los pads...\n";
    const auto warmupEnd = std::chrono::steady_clock::now()
        + std::chrono::seconds(kWarmupSeconds);
    while (gStopRequested == 0 && !backend.serverWasShutdown()
           && std::chrono::steady_clock::now() < warmupEnd) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    const auto baselineCallbacks = backend.callbackCount();
    const auto startupXruns = backend.xrunCount();
    std::cout << "Calentamiento terminado"
              << " | callbacks=" << baselineCallbacks
              << " | xruns de arranque=" << startupXruns << '\n';

    if (gStopRequested != 0 || backend.serverWasShutdown()) {
        const bool serverShutdown = backend.serverWasShutdown();
        backend.close();
        std::cout << "Modo pads detenido durante el calentamiento.\n";
        return serverShutdown ? EXIT_FAILURE : EXIT_SUCCESS;
    }

    midiController.setEnabled(true);

    groovebox::core::TerminalInput terminal;
    if (!terminal.isInteractive()) {
        backend.close();
        std::cerr << "ERROR: el modo pads necesita una terminal TTY.\n";
        return EXIT_FAILURE;
    }

    std::cout << "\nOGRO M3 lista"
              << " | pads=" << samples.size()
              << " | voces=" << groovebox::audio::AudioEngine::kVoiceCount
              << " | memoria=" << std::setprecision(2)
              << static_cast<double>(totalDecodedBytes) / (1024.0 * 1024.0) << " MiB"
              << " | salida=" << backend.sampleRate() << " Hz"
              << " | buffer=" << backend.advertisedBufferSize() << " frames\n"
              << "MiniLab: pads 1–8 (MIDI canal 10, notas 36–43, con velocidad)\n"
              << "Teclado: 1234 / qwer / asdf / zxcv  [Escape] salir  [Ctrl+C] salir\n";

    while (gStopRequested == 0 && !backend.serverWasShutdown()) {
        char key = '\0';
        if (!terminal.readKey(key, 50)) {
            continue;
        }
        if (key == 27) {
            break;
        }

        for (std::size_t index = 0; index < samples.size(); ++index) {
            if (key == kPadKeys[index]) {
                if (!engine.triggerPad(index)) {
                    std::cout << "Aviso: no se pudo encolar el pad "
                              << (index + 1U) << ".\n";
                }
                break;
            }
        }
    }

    midiController.setEnabled(false);
    const bool serverShutdown = backend.serverWasShutdown();
    const auto callbacks = backend.callbackCount() - baselineCallbacks;
    const auto sessionXruns = backend.xrunCount() - startupXruns;
    backend.close();

    std::cout << "\nResumen M3\n"
              << "Pads cargados: " << samples.size() << '\n'
              << "MiniLab conectado automáticamente: "
              << (midiConnected ? "sí" : "no") << '\n'
              << "Eventos MIDI recibidos: " << midiController.eventCount() << '\n'
              << "Note On MIDI aceptados: "
              << midiController.acceptedNoteOnCount() << '\n'
              << "Eventos MIDI ignorados: "
              << midiController.ignoredEventCount() << '\n'
              << "Eventos MIDI malformados: "
              << midiController.malformedEventCount() << '\n'
              << "Disparos aceptados: " << engine.acceptedTriggerCount() << '\n'
              << "Disparos descartados: " << engine.droppedTriggerCount() << '\n'
              << "Robos de voz: " << engine.voiceStealCount() << '\n'
              << "Pico de voces simultáneas: " << engine.peakActiveVoiceCount() << '\n'
              << "Callbacks durante sesión: " << callbacks << '\n'
              << "Xruns durante calentamiento: " << startupXruns << '\n'
              << "Xruns durante sesión: " << sessionXruns << '\n'
              << "Servidor desconectado inesperadamente: "
              << (serverShutdown ? "sí" : "no") << '\n';
    return serverShutdown ? EXIT_FAILURE : EXIT_SUCCESS;
}

void printSequenceState(
    const std::size_t selectedPad,
    const std::uint16_t pattern,
    const std::uint16_t tempo,
    const bool running)
{
    std::cout << "\nPad seleccionado: " << (selectedPad + 1U)
              << " | BPM: " << tempo
              << " | transporte: " << (running ? "PLAY" : "PAUSA")
              << "\nPasos: ";
    for (std::size_t step = 0U;
         step < groovebox::sequencer::StepSequencer::kStepCount;
         ++step) {
        const auto bit = static_cast<std::uint16_t>(1U << step);
        std::cout << ((pattern & bit) != 0U ? 'X' : '.');
        if ((step + 1U) % 4U == 0U && step + 1U < 16U) {
            std::cout << ' ';
        }
    }
    std::cout << "\nTeclas: 1234/qwer/asdf/zxcv alternan pasos | [ ] cambian pad\n"
              << "[Espacio] play/pausa | -/+ tempo | [R] reiniciar | "
              << "[Backspace] limpiar pad | [Escape] salir\n";
}

int runSequence(const std::vector<std::string>& paths)
{
    std::vector<groovebox::sampler::SampleData> samples;
    std::uint64_t totalDecodedBytes = 0U;
    if (!loadPadSamples(paths, "M4", samples, totalDecodedBytes)) {
        return EXIT_FAILURE;
    }

    groovebox::audio::AudioEngine engine{samples};
    groovebox::midi::MidiPadController midiController{engine, samples.size()};
    groovebox::audio::JackAudioBackend backend{&engine, &midiController};
    std::string errorMessage;
    if (!backend.open(errorMessage)) {
        std::cerr << "ERROR: " << errorMessage << '\n';
        return EXIT_FAILURE;
    }
    engine.setOutputSampleRate(backend.sampleRate());
    if (!backend.activate(errorMessage)) {
        std::cerr << "ERROR: " << errorMessage << '\n';
        return EXIT_FAILURE;
    }
    backend.connectToPhysicalPlayback(std::cout);
    const bool midiConnected = backend.connectMidiInput(std::cout);

    installSignalHandlers();
    std::cout << "Calentamiento M4: " << kWarmupSeconds
              << " s de silencio antes de habilitar secuenciador y MIDI...\n";
    const auto warmupEnd = std::chrono::steady_clock::now()
        + std::chrono::seconds(kWarmupSeconds);
    while (gStopRequested == 0 && !backend.serverWasShutdown()
           && std::chrono::steady_clock::now() < warmupEnd) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    const auto baselineCallbacks = backend.callbackCount();
    const auto startupXruns = backend.xrunCount();
    std::cout << "Calentamiento terminado"
              << " | callbacks=" << baselineCallbacks
              << " | xruns de arranque=" << startupXruns << '\n';

    if (gStopRequested != 0 || backend.serverWasShutdown()) {
        const bool serverShutdown = backend.serverWasShutdown();
        backend.close();
        std::cout << "Secuenciador detenido durante el calentamiento.\n";
        return serverShutdown ? EXIT_FAILURE : EXIT_SUCCESS;
    }

    groovebox::core::TerminalInput terminal;
    if (!terminal.isInteractive()) {
        backend.close();
        std::cerr << "ERROR: el secuenciador necesita una terminal TTY.\n";
        return EXIT_FAILURE;
    }

    midiController.setEnabled(true);
    std::array<std::uint16_t, groovebox::audio::AudioEngine::kMaximumPads>
        patterns{};
    std::size_t selectedPad = 0U;
    std::uint16_t tempo = 120U;
    bool running = false;

    std::cout << "\nOGRO M4 lista"
              << " | pads=" << samples.size()
              << " | pasos=" << groovebox::sequencer::StepSequencer::kStepCount
              << " | voces=" << groovebox::audio::AudioEngine::kVoiceCount
              << " | memoria=" << std::fixed << std::setprecision(2)
              << static_cast<double>(totalDecodedBytes) / (1024.0 * 1024.0) << " MiB"
              << " | salida=" << backend.sampleRate() << " Hz"
              << " | buffer=" << backend.advertisedBufferSize() << " frames\n"
              << "MiniLab disponible para disparos manuales con velocidad.\n";
    printSequenceState(selectedPad, patterns[selectedPad], tempo, running);

    while (gStopRequested == 0 && !backend.serverWasShutdown()) {
        char key = '\0';
        if (!terminal.readKey(key, 50)) {
            continue;
        }
        if (key == 27) {
            break;
        }

        bool changed = false;
        if (key == ' ') {
            const bool requested = !running;
            if (engine.setSequencerRunning(requested)) {
                running = requested;
                changed = true;
            }
        } else if (key == '[') {
            selectedPad = (selectedPad + samples.size() - 1U) % samples.size();
            changed = true;
        } else if (key == ']') {
            selectedPad = (selectedPad + 1U) % samples.size();
            changed = true;
        } else if (key == '+' || key == '=') {
            const auto maximum = groovebox::sequencer::StepSequencer::kMaximumTempo;
            const auto requested = static_cast<std::uint16_t>(
                std::min<unsigned int>(tempo + 5U, maximum));
            if (engine.setSequencerTempo(requested)) {
                tempo = requested;
                changed = true;
            }
        } else if (key == '-') {
            const auto minimum = groovebox::sequencer::StepSequencer::kMinimumTempo;
            const auto requested = static_cast<std::uint16_t>(
                tempo > minimum + 5U ? tempo - 5U : minimum);
            if (engine.setSequencerTempo(requested)) {
                tempo = requested;
                changed = true;
            }
        } else if (key == 'R') {
            changed = engine.rewindSequencer();
        } else if (key == 127 || key == 8) {
            if (engine.clearSequencerPad(selectedPad)) {
                patterns[selectedPad] = 0U;
                changed = true;
            }
        } else {
            for (std::size_t step = 0U; step < kPadKeys.size(); ++step) {
                if (key == kPadKeys[step]) {
                    if (engine.toggleSequencerStep(selectedPad, step)) {
                        patterns[selectedPad] ^= static_cast<std::uint16_t>(1U << step);
                        changed = true;
                    }
                    break;
                }
            }
        }

        if (changed) {
            printSequenceState(selectedPad, patterns[selectedPad], tempo, running);
        }
    }

    midiController.setEnabled(false);
    const bool serverShutdown = backend.serverWasShutdown();
    const auto callbacks = backend.callbackCount() - baselineCallbacks;
    const auto sessionXruns = backend.xrunCount() - startupXruns;
    backend.close();

    std::cout << "\nResumen M4\n"
              << "Pads cargados: " << samples.size() << '\n'
              << "Tempo final: " << tempo << " BPM\n"
              << "Pasos avanzados: " << engine.sequencerStepCount() << '\n'
              << "Disparos del secuenciador: "
              << engine.sequencerTriggerCount() << '\n'
              << "MiniLab conectado automáticamente: "
              << (midiConnected ? "sí" : "no") << '\n'
              << "Note On MIDI aceptados: "
              << midiController.acceptedNoteOnCount() << '\n'
              << "Disparos manuales aceptados: "
              << engine.acceptedTriggerCount() << '\n'
              << "Disparos manuales descartados: "
              << engine.droppedTriggerCount() << '\n'
              << "Comandos descartados: " << engine.droppedCommandCount() << '\n'
              << "Robos de voz: " << engine.voiceStealCount() << '\n'
              << "Pico de voces simultáneas: "
              << engine.peakActiveVoiceCount() << '\n'
              << "Callbacks durante sesión: " << callbacks << '\n'
              << "Xruns durante calentamiento: " << startupXruns << '\n'
              << "Xruns durante sesión: " << sessionXruns << '\n'
              << "Servidor desconectado inesperadamente: "
              << (serverShutdown ? "sí" : "no") << '\n';
    return serverShutdown ? EXIT_FAILURE : EXIT_SUCCESS;
}

std::string chooseWavFile()
{
    const char* command = nullptr;
    if (std::system("command -v zenity >/dev/null 2>&1") == 0) {
        command = "zenity --file-selection --modal --width=720 --height=480 "
                  "--title='OGRO - Cargar WAV' "
                  "--file-filter='Audio WAV | *.wav *.WAV' 2>/dev/null";
    } else if (std::system("command -v yad >/dev/null 2>&1") == 0) {
        command = "yad --file-selection --center --width=720 --height=480 "
                  "--title='OGRO - Cargar WAV' "
                  "--file-filter='Audio WAV | *.wav *.WAV' 2>/dev/null";
    } else {
        std::cerr << "No se encontró zenity ni yad para mostrar el selector de archivos.\n"
                  << "Instala uno con: sudo apt install zenity\n";
        return {};
    }

    FILE* const pipe = popen(command, "r");
    if (pipe == nullptr) {
        std::cerr << "No se pudo abrir el selector de archivos.\n";
        return {};
    }
    std::string path;
    std::array<char, 4096U> buffer{};
    if (std::fgets(buffer.data(), static_cast<int>(buffer.size()), pipe) != nullptr) {
        path = buffer.data();
    }
    static_cast<void>(pclose(pipe));
    while (!path.empty() && (path.back() == '\n' || path.back() == '\r')) {
        path.pop_back();
    }
    return path;
}

std::size_t loadedPadCount(
    const std::vector<groovebox::sampler::SampleData>& samples) noexcept
{
    return static_cast<std::size_t>(std::count_if(
        samples.begin(), samples.end(),
        [](const groovebox::sampler::SampleData& sample) {
            return sample.isLoaded();
        }));
}

struct LoadedWav final {
    groovebox::sampler::SampleData sample;
    std::string error;
    bool ok{false};
};

enum class PendingSampleOperation : std::uint8_t { Load, Copy, Crop, Record };

std::string shortCaptureSourceName(
    const groovebox::audio::JackAudioBackend::CaptureSource& source)
{
    const auto prefix = source.name.find("monitor") != std::string::npos ? "SYS "
        : source.name.find("capture") != std::string::npos ? "MIC " : "IN ";
    const auto colon = source.name.find(':');
    const auto device = colon == 0U ? std::string{"MIX"}
        : source.name.substr(0U, std::min<std::size_t>(colon, 8U));
    return std::string{prefix} + device;
}

[[maybe_unused]] int runGui(const std::vector<std::string>& paths)
{
    std::vector<groovebox::sampler::SampleData> samples;
    std::uint64_t totalDecodedBytes = 0U;
    if (!loadPadSamples(paths, "M5", samples, totalDecodedBytes)) {
        return EXIT_FAILURE;
    }

    groovebox::ui::SdlInterface interface;
    std::string errorMessage;
    if (!interface.open(errorMessage)) {
        std::cerr << "ERROR GUI: " << errorMessage << '\n';
        return EXIT_FAILURE;
    }

    groovebox::audio::AudioEngine engine{samples};
    groovebox::midi::MidiPadController midiController{engine, samples.size()};
    groovebox::audio::JackAudioBackend backend{&engine, &midiController};
    if (!backend.open(errorMessage)) {
        std::cerr << "ERROR: " << errorMessage << '\n';
        return EXIT_FAILURE;
    }
    engine.setOutputSampleRate(backend.sampleRate());
    if (!backend.activate(errorMessage)) {
        std::cerr << "ERROR: " << errorMessage << '\n';
        return EXIT_FAILURE;
    }
    backend.connectToPhysicalPlayback(std::cout);
    const bool midiConnected = backend.connectMidiInput(std::cout);

    installSignalHandlers();
    groovebox::ui::UiModel model{samples.size()};
    groovebox::ui::RuntimeSnapshot runtime{};
    runtime.midiConnected = midiConnected;
    for (std::size_t index = 0U; index < samples.size(); ++index) {
        if (samples[index].isLoaded()) {
            runtime.loadedPadMask |= static_cast<std::uint16_t>(1U << index);
        }
    }

    std::cout << "Preparando GUI M5: " << kGuiWarmupMilliseconds << " ms...\n";
    bool quitRequested = false;
    const auto warmupEnd = std::chrono::steady_clock::now()
        + std::chrono::milliseconds(kGuiWarmupMilliseconds);
    while (gStopRequested == 0 && !backend.serverWasShutdown()
           && std::chrono::steady_clock::now() < warmupEnd) {
        runtime.xruns = backend.xrunCount();
        interface.render(model, runtime);
        if (interface.waitAction(samples.size(), 33).type
            == groovebox::ui::ActionType::Quit) {
            quitRequested = true;
            break;
        }
    }

    const auto baselineCallbacks = backend.callbackCount();
    const auto startupXruns = backend.xrunCount();
    std::cout << "Calentamiento terminado"
              << " | callbacks=" << baselineCallbacks
              << " | xruns de arranque=" << startupXruns << '\n';

    if (quitRequested || gStopRequested != 0 || backend.serverWasShutdown()) {
        const bool serverShutdown = backend.serverWasShutdown();
        backend.close();
        std::cout << "OGRO M5 detenido durante el calentamiento.\n";
        return serverShutdown ? EXIT_FAILURE : EXIT_SUCCESS;
    }

    midiController.setEnabled(true);
    std::uint64_t renderedFrames = 0U;
    std::cout << "\nOGRO M5 lista"
              << " | pads=" << samples.size()
              << " | pasos=16"
              << " | voces=" << groovebox::audio::AudioEngine::kVoiceCount
              << " | memoria=" << std::fixed << std::setprecision(2)
              << static_cast<double>(totalDecodedBytes) / (1024.0 * 1024.0) << " MiB"
              << " | salida=" << backend.sampleRate() << " Hz"
              << " | buffer=" << backend.advertisedBufferSize() << " frames\n"
              << "Mouse: pads, pasos y controles. Teclado: pads 1234/qwer/asdf/zxcv,"
              << " Espacio, flechas, -/+, Shift+R, Backspace y Escape.\n";

    while (gStopRequested == 0 && !backend.serverWasShutdown()) {
        runtime.currentStep = engine.sequencerCurrentStep();
        runtime.activeVoices = engine.activeVoiceCount();
        runtime.xruns = backend.xrunCount() - startupXruns;
        interface.render(model, runtime);
        ++renderedFrames;

        const auto action = interface.waitAction(samples.size(), 33);
        using groovebox::ui::ActionType;
        if (action.type == ActionType::Quit) {
            break;
        }
        if (action.type == ActionType::TriggerAndSelectPad
            || action.type == ActionType::PadKey) {
            static_cast<void>(model.selectPad(action.index));
            static_cast<void>(engine.triggerPad(action.index, 127U));
        } else if (action.type == ActionType::SelectPreviousPad) {
            model.selectPreviousPad();
        } else if (action.type == ActionType::SelectNextPad) {
            model.selectNextPad();
        } else if (action.type == ActionType::ToggleStep) {
            if (engine.toggleSequencerStep(model.selectedPad(), action.index)) {
                static_cast<void>(model.toggleStep(action.index));
            }
        } else if (action.type == ActionType::TogglePlayback) {
            const bool requested = !model.isRunning();
            if (engine.setSequencerRunning(requested)) {
                model.setRunning(requested);
            }
        } else if (action.type == ActionType::TempoDown) {
            const auto requested = static_cast<std::uint16_t>(
                model.tempo() > groovebox::ui::UiModel::kMinimumTempo + 5U
                    ? model.tempo() - 5U
                    : groovebox::ui::UiModel::kMinimumTempo);
            if (engine.setSequencerTempo(requested)) {
                static_cast<void>(model.setTempo(requested));
            }
        } else if (action.type == ActionType::TempoUp) {
            const auto requested = static_cast<std::uint16_t>(
                std::min<unsigned int>(
                    model.tempo() + 5U,
                    groovebox::ui::UiModel::kMaximumTempo));
            if (engine.setSequencerTempo(requested)) {
                static_cast<void>(model.setTempo(requested));
            }
        } else if (action.type == ActionType::Rewind) {
            static_cast<void>(engine.rewindSequencer());
        } else if (action.type == ActionType::ClearPattern) {
            if (engine.clearSequencerPad(model.selectedPad())) {
                model.clearSelectedPattern();
            }
        }
    }

    midiController.setEnabled(false);
    const bool serverShutdown = backend.serverWasShutdown();
    const auto callbacks = backend.callbackCount() - baselineCallbacks;
    const auto sessionXruns = backend.xrunCount() - startupXruns;
    backend.close();

    std::cout << "\nResumen M5\n"
              << "Pads cargados: " << samples.size() << '\n'
              << "Tempo final: " << model.tempo() << " BPM\n"
              << "Frames visuales: " << renderedFrames << '\n'
              << "Pasos avanzados: " << engine.sequencerStepCount() << '\n'
              << "Disparos del secuenciador: "
              << engine.sequencerTriggerCount() << '\n'
              << "MiniLab conectado automáticamente: "
              << (midiConnected ? "sí" : "no") << '\n'
              << "Note On MIDI aceptados: "
              << midiController.acceptedNoteOnCount() << '\n'
              << "Disparos manuales aceptados: "
              << engine.acceptedTriggerCount() << '\n'
              << "Disparos manuales descartados: "
              << engine.droppedTriggerCount() << '\n'
              << "Comandos descartados: " << engine.droppedCommandCount() << '\n'
              << "Robos de voz: " << engine.voiceStealCount() << '\n'
              << "Pico de voces simultáneas: "
              << engine.peakActiveVoiceCount() << '\n'
              << "Callbacks durante sesión: " << callbacks << '\n'
              << "Xruns durante calentamiento: " << startupXruns << '\n'
              << "Xruns durante sesión: " << sessionXruns << '\n'
              << "Servidor desconectado inesperadamente: "
              << (serverShutdown ? "sí" : "no") << '\n';
    return serverShutdown ? EXIT_FAILURE : EXIT_SUCCESS;
}

int runGuiSampler(const std::vector<std::string>& paths)
{
    std::vector<groovebox::sampler::SampleData> samples;
    std::uint64_t totalDecodedBytes = 0U;
    if (!paths.empty() && !loadPadSamples(paths, "M6", samples, totalDecodedBytes)) {
        return EXIT_FAILURE;
    }
    samples.resize(groovebox::audio::AudioEngine::kMaximumPads);

    groovebox::ui::SdlInterface interface;
    std::string errorMessage;
    if (!interface.open(errorMessage)) {
        std::cerr << "ERROR GUI: " << errorMessage << '\n';
        return EXIT_FAILURE;
    }

    groovebox::audio::AudioEngine engine{samples};
    groovebox::midi::MidiPadController midiController{engine, samples.size()};
    groovebox::audio::JackAudioBackend backend{&engine, &midiController};
    const auto startBackend = [&]() {
        if (!backend.open(errorMessage)) {
            std::cerr << "ERROR: " << errorMessage << '\n';
            return false;
        }
        engine.setOutputSampleRate(backend.sampleRate());
        if (!backend.activate(errorMessage)) {
            std::cerr << "ERROR: " << errorMessage << '\n';
            backend.close();
            return false;
        }
        backend.connectToPhysicalPlayback(std::cout);
        return true;
    };

    if (!startBackend()) {
        return EXIT_FAILURE;
    }
    bool midiConnected = backend.connectMidiInput(std::cout);

    installSignalHandlers();
    groovebox::ui::UiModel model{samples.size()};
    groovebox::ui::RuntimeSnapshot runtime{};
    runtime.midiConnected = midiConnected;
    bool recordMode = false;
    std::size_t recordingPad = samples.size();
    std::vector<float> recordingBuffer;
    std::string recordedSourceName;
    std::vector<groovebox::audio::JackAudioBackend::CaptureSource> captureSources;
    std::size_t captureSourceIndex = 0U;
    std::string selectedCaptureName;
    std::uint16_t captureGainPermille = 0U;
    bool monitoring = false;
    const auto refreshCaptureSources = [&]() {
        captureSources = backend.listCaptureSources();
        if (captureSources.empty()) {
            runtime.captureSourceLabel = "SIN FUENTE";
            captureSourceIndex = 0U;
            monitoring = false;
            runtime.monitoring = false;
            return;
        }
        auto found = std::find_if(captureSources.begin(), captureSources.end(),
            [&](const auto& source) { return source.name == selectedCaptureName; });
        if (found == captureSources.end()) {
            found = std::find_if(captureSources.begin(), captureSources.end(),
                [](const auto& source) {
                    return source.name.find("capture") != std::string::npos;
                });
        }
        captureSourceIndex = found == captureSources.end() ? 0U
            : static_cast<std::size_t>(found - captureSources.begin());
        const auto nextName = captureSources[captureSourceIndex].name;
        if (nextName != selectedCaptureName) {
            captureGainPermille = nextName.find("monitor") != std::string::npos
                ? 1000U : 0U;
            monitoring = false;
        }
        selectedCaptureName = nextName;
        runtime.captureIsSystemMonitor =
            selectedCaptureName.find("monitor") != std::string::npos;
        runtime.captureGainPermille = captureGainPermille;
        runtime.monitoring = monitoring;
        backend.setCaptureGainPermille(captureGainPermille);
        runtime.captureSourceLabel = shortCaptureSourceName(
            captureSources[captureSourceIndex]);
        if (recordMode && !backend.connectCaptureSource(
                captureSources[captureSourceIndex], errorMessage)) {
            std::cerr << "ERROR REC: " << errorMessage << '\n';
            recordMode = false;
            runtime.recordMode = false;
            monitoring = false;
            runtime.monitoring = false;
        } else if (recordMode && monitoring) {
            monitoring = backend.setInputMonitoring(true);
            runtime.monitoring = monitoring;
        }
    };
    refreshCaptureSources();

    for (std::size_t index = 0U; index < samples.size(); ++index) {
        if (samples[index].isLoaded()) {
            runtime.loadedPadMask |= static_cast<std::uint16_t>(1U << index);
        }
    }

    std::cout << "Preparando GUI M6: " << kGuiWarmupMilliseconds << " ms...\n";
    bool quitRequested = false;
    const auto warmupEnd = std::chrono::steady_clock::now()
        + std::chrono::milliseconds(kGuiWarmupMilliseconds);
    while (gStopRequested == 0 && !backend.serverWasShutdown()
           && std::chrono::steady_clock::now() < warmupEnd) {
        runtime.xruns = backend.xrunCount();
        runtime.selectedSample = &samples[model.selectedPad()];
        interface.render(model, runtime);
        if (interface.waitAction(samples.size(), 33).type
            == groovebox::ui::ActionType::Quit) {
            quitRequested = true;
            break;
        }
    }

    const auto baselineCallbacks = backend.callbackCount();
    const auto startupXruns = backend.xrunCount();
    std::cout << "Calentamiento terminado"
              << " | callbacks=" << baselineCallbacks
              << " | xruns de arranque=" << startupXruns << '\n';

    if (quitRequested || gStopRequested != 0 || backend.serverWasShutdown()) {
        const bool serverShutdown = backend.serverWasShutdown();
        backend.close();
        std::cout << "OGRO M6 detenido durante el calentamiento.\n";
        return serverShutdown ? EXIT_FAILURE : EXIT_SUCCESS;
    }

    midiController.setEnabled(true);
    std::uint64_t renderedFrames = 0U;
    std::uint64_t lastVisualTrigger = midiController.visualTriggerSequence();
    auto flashUntil = std::chrono::steady_clock::time_point::min();
    std::future<LoadedWav> pendingLoad;
    std::size_t pendingPad = 0U;
    std::size_t copiedPad = samples.size();
    PendingSampleOperation pendingOperation = PendingSampleOperation::Load;
    std::uint16_t pendingStart = 0U;
    std::uint16_t pendingEnd = groovebox::audio::AudioEngine::kRegionResolution;
    auto pendingMode = groovebox::audio::AudioEngine::PlaybackMode::Toggle;
    std::uint16_t pendingAttack = 0U;
    std::uint16_t pendingSustain = 1000U;
    std::uint16_t pendingRelease = 0U;
    std::uint16_t pendingVolume = 1000U;
    std::int16_t pendingPan = 0;
    std::int16_t pendingPitch = 0;
    std::cout << "\nOGRO M6 sampler lista"
              << " | pads cargados=" << loadedPadCount(samples)
              << " | pasos=16"
              << " | voces=" << groovebox::audio::AudioEngine::kVoiceCount
              << " | memoria=" << std::fixed << std::setprecision(2)
              << static_cast<double>(totalDecodedBytes) / (1024.0 * 1024.0) << " MiB"
              << " | salida=" << backend.sampleRate() << " Hz"
              << " | buffer=" << backend.advertisedBufferSize() << " frames\n"
              << "Mouse: pads y pasos. CARGAR abre un WAV. I/K activan el cursor"
              << " START/END antes de hacer clic en la onda.\n"
              << "Teclado: pads 1234/qwer/asdf/zxcv, Espacio=play/pausa,"
              << " T=stop, P=panic, O=cargar, M=modo, I/K=START/END,"
              << " F2=copiar, F3=pegar, F4=recortar,"
              << " F5=grabar, F6=fuente, F12=monitor, coma/punto=ganancia,"
              << " F7=ENV/MIX, F11=parámetro, PageUp/Down=ajustar,"
              << " F8/F9/F10=zoom, Tab=editar paso, Shift+Delete=vaciar pad,"
              << " F1=ayuda, Escape=salir.\n";

    while (gStopRequested == 0 && !backend.serverWasShutdown()) {
        if (recordingPad < samples.size()
            && backend.captureState()
                == groovebox::audio::JackAudioBackend::CaptureState::Finished) {
            const auto frames = backend.capturedFrames();
            backend.releaseCapture();
            runtime.recording = false;
            recordingPad = samples.size();
            if (frames < 64U) {
                std::cout << "Grabación demasiado corta; pad sin cambios.\n";
                recordingBuffer.clear();
            } else {
                recordingBuffer.resize(static_cast<std::size_t>(frames) * 2U);
                auto captured = std::move(recordingBuffer);
                const auto sampleRate = runtime.captureSampleRate;
                const auto sourceName = recordedSourceName;
                pendingOperation = PendingSampleOperation::Record;
                runtime.loadFailed = false;
                runtime.loadingSample = true;
                pendingLoad = std::async(std::launch::async,
                    [captured = std::move(captured), sampleRate, sourceName]() mutable {
                        LoadedWav result;
                        try {
                            result.ok = groovebox::sampler::SampleLoader::fromRecording(
                                std::move(captured), sampleRate, sourceName,
                                result.sample, result.error);
                        } catch (const std::bad_alloc&) {
                            result.error = "No hay memoria para finalizar la grabación.";
                        } catch (const std::exception& exception) {
                            result.error = exception.what();
                        }
                        return result;
                    });
                std::cout << "Captura finalizada: " << frames << " frames;"
                          << " preparando waveform.\n";
            }
        }
        if (pendingLoad.valid()
            && pendingLoad.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            auto result = pendingLoad.get();
            runtime.loadingSample = false;
            if (!result.ok) {
                runtime.loadFailed = true;
                std::cerr << "ERROR WAV: " << result.error << '\n';
            } else {
                const auto oldBytes = static_cast<std::uint64_t>(
                    samples[pendingPad].interleaved.size()) * sizeof(float);
                const auto newBytes = static_cast<std::uint64_t>(
                    result.sample.interleaved.size()) * sizeof(float);
                if (newBytes > kMaximumPadBytes - (totalDecodedBytes - oldBytes)) {
                    runtime.loadFailed = true;
                    std::cerr << "ERROR: los pads excederían 1 GiB decodificado.\n";
                } else {
                    midiController.setEnabled(false);
                    backend.close();
                    samples[pendingPad] = std::move(result.sample);
                    if (copiedPad == pendingPad) {
                        copiedPad = samples.size();
                        runtime.copiedPad = 255U;
                    }
                    totalDecodedBytes = totalDecodedBytes - oldBytes + newBytes;
                    engine.resetAfterSampleReload(pendingPad);
                    model.setRunning(false);
                    model.resetPadSettings(pendingPad);
                    if (pendingOperation == PendingSampleOperation::Copy) {
                        static_cast<void>(model.setRegion(pendingPad, pendingStart, pendingEnd));
                        model.setPlaybackMode(pendingPad, pendingMode);
                        static_cast<void>(model.setEnvelope(pendingPad, pendingAttack,
                            pendingSustain, pendingRelease));
                        static_cast<void>(model.setMixer(pendingPad, pendingVolume,
                            pendingPan, pendingPitch));
                    } else if (pendingOperation == PendingSampleOperation::Crop) {
                        model.setPlaybackMode(pendingPad, pendingMode);
                        static_cast<void>(model.setEnvelope(pendingPad, pendingAttack,
                            pendingSustain, pendingRelease));
                        static_cast<void>(model.setMixer(pendingPad, pendingVolume,
                            pendingPan, pendingPitch));
                    }
                    runtime.loadedPadMask |= static_cast<std::uint16_t>(1U << pendingPad);
                    if (!startBackend()) return EXIT_FAILURE;
                    refreshCaptureSources();
                    static_cast<void>(engine.setPadRegion(pendingPad,
                        model.startPermille(pendingPad), model.endPermille(pendingPad)));
                    static_cast<void>(engine.setPadPlaybackMode(pendingPad,
                        model.playbackMode(pendingPad)));
                    static_cast<void>(engine.setPadEnvelope(pendingPad,
                        model.attackMs(pendingPad), model.sustainPermille(pendingPad),
                        model.releaseMs(pendingPad)));
                    static_cast<void>(engine.setPadMixer(pendingPad,
                        model.volumePermille(pendingPad), model.panPercent(pendingPad),
                        model.pitchSemitones(pendingPad)));
                    midiConnected = backend.connectMidiInput(std::cout);
                    runtime.midiConnected = midiConnected;
                    midiController.setEnabled(true);
                    std::cout << "Pad " << (pendingPad + 1U)
                              << (pendingOperation == PendingSampleOperation::Copy ? " copiado: "
                                  : pendingOperation == PendingSampleOperation::Crop ? " recortado: "
                                  : pendingOperation == PendingSampleOperation::Record ? " grabado: "
                                  : " cargado: ")
                              << samples[pendingPad].path << '\n';
                }
            }
        }
        const auto visualTrigger = midiController.visualTriggerSequence();
        if (visualTrigger != lastVisualTrigger) {
            lastVisualTrigger = visualTrigger;
            runtime.flashPad = midiController.lastPadIndex();
            runtime.lastMidiVelocity = midiController.lastVelocity();
            flashUntil = std::chrono::steady_clock::now() + std::chrono::milliseconds(180);
        } else if (std::chrono::steady_clock::now() >= flashUntil) {
            runtime.flashPad = 255U;
        }

        runtime.currentStep = engine.sequencerCurrentStep();
        runtime.activeVoices = engine.activeVoiceCount();
        runtime.activePadMask = engine.activePadMask();
        runtime.selectedPlayhead = engine.padPlayheadPosition(model.selectedPad());
        runtime.recordedFrames = backend.capturedFrames();
        runtime.inputPeakPermille = backend.inputPeakPermille();
        runtime.xruns = backend.xrunCount() - startupXruns;
        runtime.selectedSample = &samples[model.selectedPad()];
        interface.render(model, runtime);
        ++renderedFrames;

        const auto action = interface.waitAction(samples.size(), 33);
        using groovebox::ui::ActionType;
        if (action.type == ActionType::Quit) {
            break;
        }
        if ((action.type == ActionType::PadKey
             || action.type == ActionType::TriggerAndSelectPad) && recordMode) {
            if (recordingPad < samples.size()) {
                if (action.index == recordingPad) backend.stopCapture();
                else std::cout << "Termina la grabación actual pulsando el mismo pad.\n";
            } else if (pendingLoad.valid()) {
                std::cout << "Espera a que termine la operación de audio.\n";
            } else if (samples[action.index].isLoaded()) {
                std::cout << "Pad ocupado; usa un pad vacío para grabar.\n";
            } else {
                const auto rate = backend.sampleRate();
                const auto capacity = static_cast<std::uint64_t>(rate)
                    * kMaximumRecordingSeconds;
                const auto bytes = capacity * 2U * sizeof(float);
                if (capacity > std::numeric_limits<std::uint32_t>::max()
                    || bytes > kMaximumPadBytes - totalDecodedBytes) {
                    std::cerr << "ERROR REC: límite de memoria de 1 GiB.\n";
                } else {
                    try {
                        recordingBuffer.assign(
                            static_cast<std::size_t>(capacity) * 2U, 0.0F);
                    } catch (const std::bad_alloc&) {
                        std::cerr << "ERROR REC: sin memoria para el buffer.\n";
                        continue;
                    }
                    if (backend.startCapture(recordingBuffer.data(),
                            static_cast<std::uint32_t>(capacity))) {
                        recordingPad = action.index;
                        pendingPad = action.index;
                        recordedSourceName = selectedCaptureName;
                        runtime.captureSampleRate = rate;
                        runtime.recording = true;
                        static_cast<void>(model.selectPad(action.index));
                        std::cout << "Grabando pad " << (action.index + 1U)
                                  << " desde " << recordedSourceName
                                  << "; pulsa el pad de nuevo para terminar.\n";
                    } else {
                        std::cerr << "ERROR REC: no se pudo iniciar la captura.\n";
                        recordingBuffer.clear();
                    }
                }
            }
        } else if ((action.type == ActionType::PadKey
             || action.type == ActionType::TriggerAndSelectPad) && model.stepEditMode()) {
            if (action.type == ActionType::PadKey && action.value != 0U) {
                if (engine.toggleSequencerStep(model.selectedPad(), action.index)) {
                    static_cast<void>(model.toggleStep(action.index));
                    static_cast<void>(model.selectStep(action.index));
                }
            } else if (engine.toggleSequencerStep(action.index, model.selectedStep())) {
                static_cast<void>(model.togglePadAtSelectedStep(action.index));
            }
        } else if (action.type == ActionType::TriggerAndSelectPad
                   || action.type == ActionType::PadKey) {
            static_cast<void>(model.selectPad(action.index));
            static_cast<void>(engine.triggerPad(action.index, 127U));
            runtime.flashPad = static_cast<std::uint8_t>(action.index);
            flashUntil = std::chrono::steady_clock::now() + std::chrono::milliseconds(150);
        } else if (action.type == ActionType::ToggleStepEditMode) {
            model.toggleStepEditMode();
        } else if (action.type == ActionType::ToggleRecordMode) {
            if (recordMode) {
                recordMode = false;
                runtime.recordMode = false;
                monitoring = false;
                runtime.monitoring = false;
                static_cast<void>(backend.setInputMonitoring(false));
                if (recordingPad < samples.size()) backend.stopCapture();
                std::cout << "Modo grabación desactivado.\n";
            } else if (pendingLoad.valid()) {
                std::cout << "Espera a que termine la operación de audio.\n";
            } else {
                refreshCaptureSources();
                if (captureSources.empty()) {
                    std::cerr << "ERROR REC: no hay fuentes JACK de audio.\n";
                } else if (backend.connectCaptureSource(
                        captureSources[captureSourceIndex], errorMessage)) {
                    recordMode = true;
                    runtime.recordMode = true;
                    monitoring = false;
                    runtime.monitoring = false;
                    backend.setCaptureGainPermille(captureGainPermille);
                    if (model.stepEditMode()) model.toggleStepEditMode();
                    std::cout << "Modo grabación listo: " << selectedCaptureName
                              << ". Pulsa un pad vacío para iniciar.\n";
                } else {
                    std::cerr << "ERROR REC: " << errorMessage << '\n';
                }
            }
        } else if (action.type == ActionType::NextCaptureSource) {
            if (recordingPad < samples.size()) {
                std::cout << "Termina la grabación antes de cambiar la fuente.\n";
                continue;
            }
            refreshCaptureSources();
            if (captureSources.empty()) continue;
            captureSourceIndex = (captureSourceIndex + 1U) % captureSources.size();
            selectedCaptureName = captureSources[captureSourceIndex].name;
            runtime.captureIsSystemMonitor =
                selectedCaptureName.find("monitor") != std::string::npos;
            captureGainPermille = runtime.captureIsSystemMonitor ? 1000U : 0U;
            runtime.captureGainPermille = captureGainPermille;
            backend.setCaptureGainPermille(captureGainPermille);
            monitoring = false;
            runtime.monitoring = false;
            static_cast<void>(backend.setInputMonitoring(false));
            runtime.captureSourceLabel = shortCaptureSourceName(
                captureSources[captureSourceIndex]);
            if (recordMode && !backend.connectCaptureSource(
                    captureSources[captureSourceIndex], errorMessage)) {
                std::cerr << "ERROR REC: " << errorMessage << '\n';
                recordMode = false;
                runtime.recordMode = false;
            }
            std::cout << "Fuente seleccionada: " << selectedCaptureName << '\n';
        } else if (action.type == ActionType::ToggleInputMonitoring) {
            if (!recordMode || runtime.captureIsSystemMonitor) {
                std::cout << "Monitoreo disponible solo con modo REC y entrada externa/MIC.\n";
            } else if (backend.setInputMonitoring(!monitoring)) {
                monitoring = !monitoring;
                runtime.monitoring = monitoring;
                std::cout << "Monitoreo de entrada "
                          << (monitoring ? "activado" : "desactivado") << ".\n";
            }
        } else if (action.type == ActionType::CaptureGainDown
                   || action.type == ActionType::CaptureGainUp) {
            const int step = action.value != 0U ? 100 : 25;
            const int direction = action.type == ActionType::CaptureGainUp ? 1 : -1;
            captureGainPermille = static_cast<std::uint16_t>(std::clamp<int>(
                static_cast<int>(captureGainPermille) + direction * step, 0, 1000));
            runtime.captureGainPermille = captureGainPermille;
            backend.setCaptureGainPermille(captureGainPermille);
        } else if (action.type == ActionType::ToggleMixerPage) {
            model.toggleMixerPage();
        } else if (action.type == ActionType::CycleEnvelopeParameter) {
            if (model.showMixerPage()) model.cycleMixerParameter();
            else model.cycleEnvelopeParameter();
        } else if (action.type == ActionType::EnvelopeDown
                   || action.type == ActionType::EnvelopeUp) {
            const auto pad = model.selectedPad();
            const auto parameter = action.index == 3U
                ? (model.showMixerPage() ? model.selectedMixerParameter()
                    : model.selectedEnvelopeParameter()) : action.index;
            const int direction = action.type == ActionType::EnvelopeUp ? 1 : -1;
            if (model.showMixerPage()) {
                const auto oldVolume = model.volumePermille(pad);
                const auto oldPan = model.panPercent(pad);
                const auto oldPitch = model.pitchSemitones(pad);
                if (model.adjustMixer(parameter, direction, action.value != 0U)
                    && !engine.setPadMixer(pad, model.volumePermille(pad),
                        model.panPercent(pad), model.pitchSemitones(pad))) {
                    static_cast<void>(model.setMixer(pad, oldVolume, oldPan, oldPitch));
                }
            } else {
                const auto oldAttack = model.attackMs(pad);
                const auto oldSustain = model.sustainPermille(pad);
                const auto oldRelease = model.releaseMs(pad);
                if (model.adjustEnvelope(parameter, direction, action.value != 0U)
                    && !engine.setPadEnvelope(pad, model.attackMs(pad),
                        model.sustainPermille(pad), model.releaseMs(pad))) {
                    static_cast<void>(model.setEnvelope(pad, oldAttack,
                        oldSustain, oldRelease));
                }
            }
        } else if (action.type == ActionType::ReleasePad) {
            static_cast<void>(engine.releasePad(action.index));
        } else if (action.type == ActionType::ReleaseHeldPads) {
            for (std::size_t index = 0U; index < samples.size(); ++index) {
                if ((action.value & static_cast<std::uint16_t>(1U << index)) != 0U) {
                    static_cast<void>(engine.releasePad(index));
                }
            }
        } else if (action.type == ActionType::SelectPreviousPad) {
            model.selectPreviousPad();
        } else if (action.type == ActionType::SelectNextPad) {
            model.selectNextPad();
        } else if (action.type == ActionType::SelectStep) {
            static_cast<void>(model.selectStep(action.index));
        } else if (action.type == ActionType::ToggleStep) {
            if (engine.toggleSequencerStep(model.selectedPad(), action.index)) {
                static_cast<void>(model.toggleStep(action.index));
            }
        } else if (action.type == ActionType::TogglePlayback) {
            const bool requested = !model.isRunning();
            if (engine.setSequencerRunning(requested)) {
                model.setRunning(requested);
            }
        } else if (action.type == ActionType::StopTransport) {
            if (engine.stopSequencer()) {
                model.setRunning(false);
            }
        } else if (action.type == ActionType::Panic) {
            if (engine.panic()) {
                model.setRunning(false);
            }
            monitoring = false;
            runtime.monitoring = false;
            static_cast<void>(backend.setInputMonitoring(false));
            if (recordingPad < samples.size()) backend.stopCapture();
        } else if (action.type == ActionType::TempoDown) {
            const auto requested = static_cast<std::uint16_t>(
                model.tempo() > groovebox::ui::UiModel::kMinimumTempo + 5U
                    ? model.tempo() - 5U
                    : groovebox::ui::UiModel::kMinimumTempo);
            if (engine.setSequencerTempo(requested)) {
                static_cast<void>(model.setTempo(requested));
            }
        } else if (action.type == ActionType::TempoUp) {
            const auto requested = static_cast<std::uint16_t>(
                std::min<unsigned int>(model.tempo() + 5U,
                    groovebox::ui::UiModel::kMaximumTempo));
            if (engine.setSequencerTempo(requested)) {
                static_cast<void>(model.setTempo(requested));
            }
        } else if (action.type == ActionType::Rewind) {
            static_cast<void>(engine.rewindSequencer());
        } else if (action.type == ActionType::ToggleStartEdit) {
            model.toggleMarkerEditMode(groovebox::ui::MarkerEditMode::Start);
        } else if (action.type == ActionType::ToggleEndEdit) {
            model.toggleMarkerEditMode(groovebox::ui::MarkerEditMode::End);
        } else if (action.type == ActionType::ZoomIn) {
            model.zoomIn();
        } else if (action.type == ActionType::ZoomOut) {
            model.zoomOut();
        } else if (action.type == ActionType::ZoomReset) {
            model.zoomReset();
        } else if (action.type == ActionType::MoveMarkerLeft
                   || action.type == ActionType::MoveMarkerRight) {
            if (model.stepEditMode()) {
                if (action.type == ActionType::MoveMarkerLeft) model.selectPreviousStep();
                else model.selectNextStep();
            } else if (model.markerEditMode() == groovebox::ui::MarkerEditMode::None) {
                if (action.type == ActionType::MoveMarkerLeft) model.selectPreviousPad();
                else model.selectNextPad();
            } else {
                const auto pad = model.selectedPad();
                const auto oldStart = model.startPermille(pad);
                const auto oldEnd = model.endPermille(pad);
                const int direction = action.type == ActionType::MoveMarkerLeft ? -1 : 1;
                if (model.moveActiveMarker(direction, action.value != 0U)
                    && !engine.setPadRegion(pad, model.startPermille(pad),
                        model.endPermille(pad))) {
                    static_cast<void>(model.setRegion(pad, oldStart, oldEnd));
                }
            }
        } else if (action.type == ActionType::ClearPattern) {
            if (model.stepEditMode()) {
                const auto mask = model.stepPadMask(model.selectedStep());
                for (std::size_t pad = 0U; pad < samples.size(); ++pad) {
                    if ((mask & static_cast<std::uint16_t>(1U << pad)) != 0U
                        && engine.toggleSequencerStep(pad, model.selectedStep())) {
                        static_cast<void>(model.togglePadAtSelectedStep(pad));
                    }
                }
            } else if (engine.clearSequencerPad(model.selectedPad())) {
                model.clearSelectedPattern();
            }
        } else if (action.type == ActionType::CyclePlaybackMode) {
            const auto mode = model.cycleSelectedPlaybackMode();
            static_cast<void>(engine.setPadPlaybackMode(model.selectedPad(), mode));
        } else if (action.type == ActionType::PlaceMarker) {
            const auto pad = model.selectedPad();
            const auto oldStart = model.startPermille(pad);
            const auto oldEnd = model.endPermille(pad);
            if (model.placeActiveMarker(action.value)
                && !engine.setPadRegion(pad, model.startPermille(pad),
                    model.endPermille(pad))) {
                static_cast<void>(model.setRegion(pad, oldStart, oldEnd));
            }
        } else if (action.type == ActionType::LoadSample) {
            if (recordingPad < samples.size()) {
                std::cout << "Termina la grabación antes de cargar un WAV.\n";
                continue;
            }
            if (pendingLoad.valid()) {
                std::cout << "Una carga WAV sigue en curso.\n";
                continue;
            }
            const auto path = chooseWavFile();
            if (path.empty()) {
                continue;
            }
            pendingPad = model.selectedPad();
            pendingOperation = PendingSampleOperation::Load;
            runtime.loadFailed = false;
            pendingLoad = std::async(std::launch::async, [path]() {
                LoadedWav result;
                try {
                    result.ok = groovebox::sampler::SampleLoader::loadWav(
                        path, result.sample, result.error);
                } catch (const std::bad_alloc&) {
                    result.error = "No hay memoria suficiente para cargar el WAV.";
                } catch (const std::exception& exception) {
                    result.error = exception.what();
                }
                return result;
            });
            runtime.loadingSample = true;
        } else if (action.type == ActionType::CopyPad) {
            if (!samples[model.selectedPad()].isLoaded()) {
                std::cout << "Pad vacío: no hay sample para copiar.\n";
            } else {
                copiedPad = model.selectedPad();
                runtime.copiedPad = static_cast<std::uint8_t>(copiedPad);
                std::cout << "Pad " << (copiedPad + 1U)
                          << " copiado; selecciona destino y pulsa F3.\n";
            }
        } else if (action.type == ActionType::PastePad) {
            if (recordingPad < samples.size()) {
                std::cout << "Termina la grabación antes de pegar.\n";
                continue;
            }
            if (pendingLoad.valid()) {
                std::cout << "Espera a que termine la operación actual.\n";
                continue;
            }
            if (copiedPad >= samples.size() || !samples[copiedPad].isLoaded()) {
                std::cout << "Primero copia un pad cargado con F2.\n";
                continue;
            }
            pendingPad = model.selectedPad();
            if (pendingPad == copiedPad) continue;
            const auto copyBytes = static_cast<std::uint64_t>(
                samples[copiedPad].interleaved.size()) * sizeof(float);
            const auto replacedBytes = static_cast<std::uint64_t>(
                samples[pendingPad].interleaved.size()) * sizeof(float);
            if (copyBytes > kMaximumPadBytes - (totalDecodedBytes - replacedBytes)) {
                runtime.loadFailed = true;
                std::cout << "Copiar excedería el límite de 1 GiB decodificado.\n";
                continue;
            }
            pendingStart = model.startPermille(copiedPad);
            pendingEnd = model.endPermille(copiedPad);
            pendingMode = model.playbackMode(copiedPad);
            pendingAttack = model.attackMs(copiedPad);
            pendingSustain = model.sustainPermille(copiedPad);
            pendingRelease = model.releaseMs(copiedPad);
            pendingVolume = model.volumePermille(copiedPad);
            pendingPan = model.panPercent(copiedPad);
            pendingPitch = model.pitchSemitones(copiedPad);
            pendingOperation = PendingSampleOperation::Copy;
            runtime.loadFailed = false;
            const auto source = copiedPad;
            pendingLoad = std::async(std::launch::async, [&samples, source]() {
                LoadedWav result;
                try {
                    result.sample = samples[source];
                    result.ok = true;
                } catch (const std::bad_alloc&) {
                    result.error = "No hay memoria suficiente para copiar el pad.";
                } catch (const std::exception& exception) {
                    result.error = exception.what();
                }
                return result;
            });
            runtime.loadingSample = true;
        } else if (action.type == ActionType::CropPad) {
            if (recordingPad < samples.size()) {
                std::cout << "Termina la grabación antes de recortar.\n";
                continue;
            }
            if (pendingLoad.valid()) {
                std::cout << "Espera a que termine la operación actual.\n";
                continue;
            }
            pendingPad = model.selectedPad();
            if (!samples[pendingPad].isLoaded()) continue;
            pendingStart = model.startPermille(pendingPad);
            pendingEnd = model.endPermille(pendingPad);
            if (pendingStart == 0U
                && pendingEnd == groovebox::audio::AudioEngine::kRegionResolution) {
                std::cout << "Define START y END antes de recortar.\n";
                continue;
            }
            pendingMode = model.playbackMode(pendingPad);
            pendingAttack = model.attackMs(pendingPad);
            pendingSustain = model.sustainPermille(pendingPad);
            pendingRelease = model.releaseMs(pendingPad);
            pendingVolume = model.volumePermille(pendingPad);
            pendingPan = model.panPercent(pendingPad);
            pendingPitch = model.pitchSemitones(pendingPad);
            pendingOperation = PendingSampleOperation::Crop;
            runtime.loadFailed = false;
            const auto source = pendingPad;
            const auto start = pendingStart;
            const auto end = pendingEnd;
            pendingLoad = std::async(std::launch::async, [&samples, source, start, end]() {
                LoadedWav result;
                try {
                    result.ok = groovebox::sampler::SampleLoader::crop(
                        samples[source], start, end, result.sample, result.error);
                } catch (const std::bad_alloc&) {
                    result.error = "No hay memoria suficiente para recortar el pad.";
                } catch (const std::exception& exception) {
                    result.error = exception.what();
                }
                return result;
            });
            runtime.loadingSample = true;
        } else if (action.type == ActionType::ClearSample) {
            if (recordingPad < samples.size()) {
                std::cout << "Termina la grabación antes de vaciar el pad.\n";
                continue;
            }
            if (pendingLoad.valid()) {
                std::cout << "Espera a que termine la carga WAV antes de vaciar un pad.\n";
                continue;
            }
            const auto padIndex = model.selectedPad();
            if (!samples[padIndex].isLoaded()) continue;
            midiController.setEnabled(false);
            backend.close();
            totalDecodedBytes -= static_cast<std::uint64_t>(
                samples[padIndex].interleaved.size()) * sizeof(float);
            samples[padIndex] = {};
            if (copiedPad == padIndex) {
                copiedPad = samples.size();
                runtime.copiedPad = 255U;
            }
            engine.resetAfterSampleReload(padIndex);
            static_cast<void>(engine.clearSequencerPad(padIndex));
            model.clearSelectedPattern();
            model.setRunning(false);
            model.resetPadSettings(padIndex);
            runtime.loadedPadMask &= static_cast<std::uint16_t>(~(1U << padIndex));
            if (!startBackend()) return EXIT_FAILURE;
            refreshCaptureSources();
            midiConnected = backend.connectMidiInput(std::cout);
            runtime.midiConnected = midiConnected;
            midiController.setEnabled(true);
            std::cout << "Pad " << (padIndex + 1U) << " vaciado.\n";
        }
    }

    midiController.setEnabled(false);
    const bool serverShutdown = backend.serverWasShutdown();
    const auto callbacks = backend.callbackCount() - baselineCallbacks;
    const auto sessionXruns = backend.xrunCount() - startupXruns;
    backend.close();

    std::cout << "\nResumen M6 alpha\n"
              << "Pads cargados: " << loadedPadCount(samples) << '\n'
              << "Tempo final: " << model.tempo() << " BPM\n"
              << "Frames visuales: " << renderedFrames << '\n'
              << "Pasos avanzados: " << engine.sequencerStepCount() << '\n'
              << "Disparos del secuenciador: " << engine.sequencerTriggerCount() << '\n'
              << "Note On MIDI aceptados: " << midiController.acceptedNoteOnCount() << '\n'
              << "Disparos manuales aceptados: " << engine.acceptedTriggerCount() << '\n'
              << "Comandos descartados: " << engine.droppedCommandCount() << '\n'
              << "Robos de voz: " << engine.voiceStealCount() << '\n'
              << "Pico de voces simultáneas: " << engine.peakActiveVoiceCount() << '\n'
              << "Callbacks durante sesión: " << callbacks << '\n'
              << "Xruns durante calentamiento: " << startupXruns << '\n'
              << "Xruns durante sesión: " << sessionXruns << '\n'
              << "Servidor desconectado inesperadamente: "
              << (serverShutdown ? "sí" : "no") << '\n';
    return serverShutdown ? EXIT_FAILURE : EXIT_SUCCESS;
}

} // namespace

int main(const int argc, char* argv[])
{
    if (argc < 2) {
        printUsage(argv[0]);
        return EXIT_SUCCESS;
    }

    const std::string command{argv[1]};
    if (command == "--hello") {
        std::cout << "OGRO — GrooveBox M6 sampler funciona.\n";
        return EXIT_SUCCESS;
    }
    if (command == "--version") {
        std::cout << "ogro " << kVersion << '\n';
        return EXIT_SUCCESS;
    }
    if (command == "--self-test") {
        return runSelfTest();
    }
    if (command == "--ui-self-test") {
        return runUiSelfTest();
    }
    if (command == "--probe") {
        unsigned int durationSeconds = 60U;
        if (argc >= 3 && !parseDuration(argv[2], durationSeconds)) {
            std::cerr << "Duración inválida. Usa un entero entre 1 y 86400 segundos.\n";
            return EXIT_FAILURE;
        }
        return runProbe(durationSeconds);
    }
    if (command == "--pads") {
        if (argc < 3 || argc > 18) {
            std::cerr << "--pads necesita entre 1 y 16 rutas WAV.\n\n";
            printUsage(argv[0]);
            return EXIT_FAILURE;
        }
        std::vector<std::string> paths;
        paths.reserve(static_cast<std::size_t>(argc - 2));
        for (int index = 2; index < argc; ++index) {
            paths.emplace_back(argv[index]);
        }
        return runPads(paths);
    }
    if (command == "--gui") {
        if (argc > 18) {
            std::cerr << "--gui admite entre 0 y 16 rutas WAV.\n\n";
            printUsage(argv[0]);
            return EXIT_FAILURE;
        }
        std::vector<std::string> paths;
        paths.reserve(static_cast<std::size_t>(argc - 2));
        for (int index = 2; index < argc; ++index) {
            paths.emplace_back(argv[index]);
        }
        return runGuiSampler(paths);
    }
    if (command == "--sequence") {
        if (argc < 3 || argc > 18) {
            std::cerr << "--sequence necesita entre 1 y 16 rutas WAV.\n\n";
            printUsage(argv[0]);
            return EXIT_FAILURE;
        }
        std::vector<std::string> paths;
        paths.reserve(static_cast<std::size_t>(argc - 2));
        for (int index = 2; index < argc; ++index) {
            paths.emplace_back(argv[index]);
        }
        return runSequence(paths);
    }
    if (command == "--play") {
        if (argc != 3) {
            std::cerr << "--play necesita exactamente una ruta WAV.\n\n";
            printUsage(argv[0]);
            return EXIT_FAILURE;
        }
        return runPlayer(argv[2]);
    }
    if (command == "--help" || command == "-h") {
        printUsage(argv[0]);
        return EXIT_SUCCESS;
    }
    if (!command.empty() && command.front() == '-') {
        std::cerr << "Opción desconocida: " << command << "\n\n";
        printUsage(argv[0]);
        return EXIT_FAILURE;
    }
    if (argc != 2) {
        std::cerr << "Indica un único archivo WAV.\n";
        return EXIT_FAILURE;
    }
    return runPlayer(command);
}
