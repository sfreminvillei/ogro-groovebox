#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "groovebox/audio/AudioEngine.hpp"

namespace groovebox::ui {

enum class ActionType : std::uint8_t {
    None,
    Quit,
    TriggerAndSelectPad,
    PadKey,
    ReleasePad,
    ReleaseHeldPads,
    SelectPreviousPad,
    SelectNextPad,
    ToggleStep,
    SelectStep,
    TogglePlayback,
    StopTransport,
    Panic,
    TempoDown,
    TempoUp,
    Rewind,
    ClearPattern,
    LoadSample,
    CyclePlaybackMode,
    SetStartMarker,
    SetEndMarker,
    PlaceMarker,
    ToggleStartEdit,
    ToggleEndEdit,
    MoveMarkerLeft,
    MoveMarkerRight,
    ZoomIn,
    ZoomOut,
    ZoomReset,
    ClearSample,
    ToggleStepEditMode,
    CopyPad,
    PastePad,
    CropPad,
    ToggleRecordMode,
    NextCaptureSource,
    ToggleInputMonitoring,
    CaptureGainDown,
    CaptureGainUp,
    ToggleMixerPage,
    CycleEnvelopeParameter,
    EnvelopeDown,
    EnvelopeUp
};

enum class MarkerEditMode : std::uint8_t { None, Start, End };

struct Action final {
    ActionType type{ActionType::None};
    std::size_t index{0U};
    std::uint16_t value{0U};
};

class UiModel final {
public:
    static constexpr std::size_t kMaximumPads = 16U;
    static constexpr std::size_t kStepCount = 16U;
    static constexpr std::uint16_t kMinimumTempo = 40U;
    static constexpr std::uint16_t kMaximumTempo = 240U;

    explicit UiModel(std::size_t padCount) noexcept;

    [[nodiscard]] std::size_t padCount() const noexcept;
    [[nodiscard]] std::size_t selectedPad() const noexcept;
    [[nodiscard]] std::uint16_t selectedPattern() const noexcept;
    [[nodiscard]] std::uint16_t pattern(std::size_t padIndex) const noexcept;
    [[nodiscard]] std::size_t selectedStep() const noexcept;
    [[nodiscard]] std::uint16_t stepPadMask(std::size_t stepIndex) const noexcept;
    [[nodiscard]] std::uint16_t tempo() const noexcept;
    [[nodiscard]] bool isRunning() const noexcept;
    [[nodiscard]] bool stepEditMode() const noexcept;
    void toggleStepEditMode() noexcept;
    [[nodiscard]] std::uint16_t startPermille(std::size_t padIndex) const noexcept;
    [[nodiscard]] std::uint16_t endPermille(std::size_t padIndex) const noexcept;
    [[nodiscard]] std::uint16_t viewStart() const noexcept;
    [[nodiscard]] std::uint16_t viewEnd() const noexcept;
    [[nodiscard]] MarkerEditMode markerEditMode() const noexcept;
    void toggleMarkerEditMode(MarkerEditMode mode) noexcept;
    void zoomIn() noexcept;
    void zoomOut() noexcept;
    void zoomReset() noexcept;
    [[nodiscard]] bool moveActiveMarker(int direction, bool fine) noexcept;
    [[nodiscard]] bool placeActiveMarker(std::uint16_t viewFraction) noexcept;
    [[nodiscard]] std::uint16_t positionAt(std::uint16_t viewFraction) const noexcept;
    [[nodiscard]] audio::AudioEngine::PlaybackMode playbackMode(
        std::size_t padIndex) const noexcept;
    [[nodiscard]] std::uint16_t attackMs(std::size_t padIndex) const noexcept;
    [[nodiscard]] std::uint16_t sustainPermille(std::size_t padIndex) const noexcept;
    [[nodiscard]] std::uint16_t releaseMs(std::size_t padIndex) const noexcept;
    [[nodiscard]] std::uint16_t volumePermille(std::size_t padIndex) const noexcept;
    [[nodiscard]] std::int16_t panPercent(std::size_t padIndex) const noexcept;
    [[nodiscard]] std::int16_t pitchSemitones(std::size_t padIndex) const noexcept;
    [[nodiscard]] bool showMixerPage() const noexcept;
    void toggleMixerPage() noexcept;
    [[nodiscard]] std::size_t selectedEnvelopeParameter() const noexcept;
    [[nodiscard]] std::size_t selectedMixerParameter() const noexcept;
    void cycleEnvelopeParameter() noexcept;
    void cycleMixerParameter() noexcept;
    bool adjustEnvelope(std::size_t parameter, int direction, bool coarse) noexcept;
    bool adjustMixer(std::size_t parameter, int direction, bool coarse) noexcept;
    bool setEnvelope(std::size_t padIndex, std::uint16_t attackMs,
                     std::uint16_t sustainPermille, std::uint16_t releaseMs) noexcept;
    bool setMixer(std::size_t padIndex, std::uint16_t volumePermille,
                  std::int16_t panPercent, std::int16_t pitchSemitones) noexcept;

    bool selectPad(std::size_t padIndex) noexcept;
    void selectPreviousPad() noexcept;
    void selectNextPad() noexcept;
    bool toggleStep(std::size_t stepIndex) noexcept;
    bool togglePadAtSelectedStep(std::size_t padIndex) noexcept;
    bool selectStep(std::size_t stepIndex) noexcept;
    void selectPreviousStep() noexcept;
    void selectNextStep() noexcept;
    void clearSelectedPattern() noexcept;
    void setRunning(bool running) noexcept;
    bool setTempo(std::uint16_t beatsPerMinute) noexcept;
    bool setRegion(
        std::size_t padIndex,
        std::uint16_t startPermille,
        std::uint16_t endPermille) noexcept;
    void resetPadSettings(std::size_t padIndex) noexcept;
    void copyPadSettings(std::size_t source, std::size_t destination) noexcept;
    void setPlaybackMode(std::size_t padIndex,
                         audio::AudioEngine::PlaybackMode mode) noexcept;
    audio::AudioEngine::PlaybackMode cycleSelectedPlaybackMode() noexcept;

private:
    std::array<std::uint16_t, kMaximumPads> patterns_{};
    std::array<std::uint16_t, kMaximumPads> startPermille_{};
    std::array<std::uint16_t, kMaximumPads> endPermille_{};
    std::array<audio::AudioEngine::PlaybackMode, kMaximumPads> playbackModes_{};
    std::array<std::uint16_t, kMaximumPads> attackMs_{};
    std::array<std::uint16_t, kMaximumPads> sustainPermille_{};
    std::array<std::uint16_t, kMaximumPads> releaseMs_{};
    std::array<std::uint16_t, kMaximumPads> volumePermille_{};
    std::array<std::int16_t, kMaximumPads> panPercent_{};
    std::array<std::int16_t, kMaximumPads> pitchSemitones_{};
    std::size_t padCount_{1U};
    std::size_t selectedPad_{0U};
    std::size_t selectedStep_{0U};
    std::size_t selectedEnvelopeParameter_{0U};
    std::size_t selectedMixerParameter_{0U};
    bool showMixerPage_{false};
    std::uint16_t viewStart_{0U};
    std::uint16_t viewEnd_{audio::AudioEngine::kRegionResolution};
    MarkerEditMode markerEditMode_{MarkerEditMode::None};
    std::uint16_t tempo_{120U};
    bool running_{false};
    bool stepEditMode_{false};
};

} // namespace groovebox::ui
