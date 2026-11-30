#include "groovebox/ui/UiModel.hpp"

#include <algorithm>

namespace groovebox::ui {

UiModel::UiModel(const std::size_t padCount) noexcept
    : padCount_(std::max<std::size_t>(1U, std::min(padCount, kMaximumPads)))
{
    endPermille_.fill(audio::AudioEngine::kRegionResolution);
    playbackModes_.fill(audio::AudioEngine::PlaybackMode::Toggle);
    sustainPermille_.fill(1000U);
    volumePermille_.fill(1000U);
}

std::size_t UiModel::padCount() const noexcept
{
    return padCount_;
}

std::size_t UiModel::selectedPad() const noexcept
{
    return selectedPad_;
}

std::uint16_t UiModel::selectedPattern() const noexcept
{
    return patterns_[selectedPad_];
}

std::uint16_t UiModel::pattern(const std::size_t padIndex) const noexcept
{
    return padIndex < padCount_ ? patterns_[padIndex] : 0U;
}

std::size_t UiModel::selectedStep() const noexcept { return selectedStep_; }

std::uint16_t UiModel::stepPadMask(const std::size_t stepIndex) const noexcept
{
    if (stepIndex >= kStepCount) return 0U;
    std::uint16_t mask = 0U;
    for (std::size_t pad = 0U; pad < padCount_; ++pad) {
        if ((patterns_[pad] & static_cast<std::uint16_t>(1U << stepIndex)) != 0U)
            mask |= static_cast<std::uint16_t>(1U << pad);
    }
    return mask;
}

std::uint16_t UiModel::tempo() const noexcept
{
    return tempo_;
}

bool UiModel::isRunning() const noexcept
{
    return running_;
}

bool UiModel::stepEditMode() const noexcept { return stepEditMode_; }
void UiModel::toggleStepEditMode() noexcept
{
    stepEditMode_ = !stepEditMode_;
    if (stepEditMode_) markerEditMode_ = MarkerEditMode::None;
}

std::uint16_t UiModel::startPermille(const std::size_t padIndex) const noexcept
{
    return padIndex < padCount_ ? startPermille_[padIndex] : 0U;
}

std::uint16_t UiModel::endPermille(const std::size_t padIndex) const noexcept
{
    return padIndex < padCount_ ? endPermille_[padIndex]
        : audio::AudioEngine::kRegionResolution;
}

std::uint16_t UiModel::viewStart() const noexcept { return viewStart_; }
std::uint16_t UiModel::viewEnd() const noexcept { return viewEnd_; }
MarkerEditMode UiModel::markerEditMode() const noexcept { return markerEditMode_; }

void UiModel::toggleMarkerEditMode(const MarkerEditMode mode) noexcept
{
    markerEditMode_ = markerEditMode_ == mode ? MarkerEditMode::None : mode;
    if (markerEditMode_ != MarkerEditMode::None) stepEditMode_ = false;
    if (markerEditMode_ != MarkerEditMode::None) {
        const auto marker = markerEditMode_ == MarkerEditMode::Start
            ? startPermille_[selectedPad_] : endPermille_[selectedPad_];
        const auto span = static_cast<std::uint32_t>(viewEnd_) - viewStart_;
        if (marker < viewStart_ || marker > viewEnd_) {
            const auto maximumStart = audio::AudioEngine::kRegionResolution - span;
            viewStart_ = static_cast<std::uint16_t>(std::min<std::uint32_t>(
                maximumStart, marker > span / 2U ? marker - span / 2U : 0U));
            viewEnd_ = static_cast<std::uint16_t>(viewStart_ + span);
        }
    }
}

void UiModel::zoomReset() noexcept
{
    viewStart_ = 0U;
    viewEnd_ = audio::AudioEngine::kRegionResolution;
}

void UiModel::zoomIn() noexcept
{
    const auto span = static_cast<std::uint32_t>(viewEnd_) - viewStart_;
    if (span <= 1024U) return;
    const auto nextSpan = span / 2U;
    const auto focus = markerEditMode_ == MarkerEditMode::End
        ? static_cast<std::uint32_t>(endPermille_[selectedPad_])
        : markerEditMode_ == MarkerEditMode::Start
            ? static_cast<std::uint32_t>(startPermille_[selectedPad_])
            : (static_cast<std::uint32_t>(viewStart_) + viewEnd_) / 2U;
    const auto maximumStart = audio::AudioEngine::kRegionResolution - nextSpan;
    viewStart_ = static_cast<std::uint16_t>(std::min<std::uint32_t>(maximumStart,
        focus > nextSpan / 2U ? focus - nextSpan / 2U : 0U));
    viewEnd_ = static_cast<std::uint16_t>(viewStart_ + nextSpan);
}

void UiModel::zoomOut() noexcept
{
    const auto span = static_cast<std::uint32_t>(viewEnd_) - viewStart_;
    const auto nextSpan = std::min<std::uint32_t>(
        audio::AudioEngine::kRegionResolution, span * 2U);
    const auto center = (static_cast<std::uint32_t>(viewStart_) + viewEnd_) / 2U;
    const auto maximumStart = audio::AudioEngine::kRegionResolution - nextSpan;
    viewStart_ = static_cast<std::uint16_t>(std::min<std::uint32_t>(maximumStart,
        center > nextSpan / 2U ? center - nextSpan / 2U : 0U));
    viewEnd_ = static_cast<std::uint16_t>(viewStart_ + nextSpan);
}

std::uint16_t UiModel::positionAt(const std::uint16_t viewFraction) const noexcept
{
    return static_cast<std::uint16_t>(viewStart_ +
        (static_cast<std::uint32_t>(viewEnd_ - viewStart_) * viewFraction)
            / audio::AudioEngine::kRegionResolution);
}

bool UiModel::moveActiveMarker(const int direction, const bool fine) noexcept
{
    if (markerEditMode_ == MarkerEditMode::None) return false;
    const auto span = static_cast<std::uint32_t>(viewEnd_) - viewStart_;
    const auto step = fine ? 1U : std::max<std::uint32_t>(1U, span / 666U);
    const auto pad = selectedPad_;
    auto start = static_cast<int>(startPermille_[pad]);
    auto end = static_cast<int>(endPermille_[pad]);
    if (markerEditMode_ == MarkerEditMode::Start) {
        start = std::clamp(start + direction * static_cast<int>(step), 0, end - 1);
    } else {
        end = std::clamp(end + direction * static_cast<int>(step), start + 1,
            static_cast<int>(audio::AudioEngine::kRegionResolution));
    }
    if (start == startPermille_[pad] && end == endPermille_[pad]) return false;
    static_cast<void>(setRegion(pad, static_cast<std::uint16_t>(start),
        static_cast<std::uint16_t>(end)));
    const auto marker = markerEditMode_ == MarkerEditMode::Start ? start : end;
    if (marker < viewStart_ || marker > viewEnd_) {
        const auto maximumStart = audio::AudioEngine::kRegionResolution - span;
        viewStart_ = static_cast<std::uint16_t>(std::min<std::uint32_t>(maximumStart,
            marker > static_cast<int>(span / 2U) ? marker - span / 2U : 0U));
        viewEnd_ = static_cast<std::uint16_t>(viewStart_ + span);
    }
    return true;
}

bool UiModel::placeActiveMarker(const std::uint16_t viewFraction) noexcept
{
    if (markerEditMode_ == MarkerEditMode::None) return false;
    const auto pad = selectedPad_;
    const auto position = positionAt(viewFraction);
    const auto start = markerEditMode_ == MarkerEditMode::Start
        ? static_cast<std::uint16_t>(std::min<unsigned int>(position, endPermille_[pad] - 1U))
        : startPermille_[pad];
    const auto end = markerEditMode_ == MarkerEditMode::End
        ? static_cast<std::uint16_t>(std::max<unsigned int>(position, startPermille_[pad] + 1U))
        : endPermille_[pad];
    return setRegion(pad, start, end);
}

audio::AudioEngine::PlaybackMode UiModel::playbackMode(
    const std::size_t padIndex) const noexcept
{
    return padIndex < padCount_
        ? playbackModes_[padIndex]
        : audio::AudioEngine::PlaybackMode::Toggle;
}

std::uint16_t UiModel::attackMs(const std::size_t pad) const noexcept
{
    return pad < padCount_ ? attackMs_[pad] : 0U;
}

std::uint16_t UiModel::sustainPermille(const std::size_t pad) const noexcept
{
    return pad < padCount_ ? sustainPermille_[pad] : 1000U;
}

std::uint16_t UiModel::releaseMs(const std::size_t pad) const noexcept
{
    return pad < padCount_ ? releaseMs_[pad] : 0U;
}

std::uint16_t UiModel::volumePermille(const std::size_t pad) const noexcept
{
    return pad < padCount_ ? volumePermille_[pad] : 1000U;
}

std::int16_t UiModel::panPercent(const std::size_t pad) const noexcept
{
    return pad < padCount_ ? panPercent_[pad] : 0;
}

std::int16_t UiModel::pitchSemitones(const std::size_t pad) const noexcept
{
    return pad < padCount_ ? pitchSemitones_[pad] : 0;
}

bool UiModel::showMixerPage() const noexcept { return showMixerPage_; }
void UiModel::toggleMixerPage() noexcept { showMixerPage_ = !showMixerPage_; }

std::size_t UiModel::selectedEnvelopeParameter() const noexcept
{
    return selectedEnvelopeParameter_;
}

std::size_t UiModel::selectedMixerParameter() const noexcept
{
    return selectedMixerParameter_;
}

void UiModel::cycleEnvelopeParameter() noexcept
{
    selectedEnvelopeParameter_ = (selectedEnvelopeParameter_ + 1U) % 3U;
}

void UiModel::cycleMixerParameter() noexcept
{
    selectedMixerParameter_ = (selectedMixerParameter_ + 1U) % 3U;
}

bool UiModel::setEnvelope(const std::size_t pad,
                          const std::uint16_t attack,
                          const std::uint16_t sustain,
                          const std::uint16_t release) noexcept
{
    if (pad >= padCount_ || attack > 2000U || sustain > 1000U || release > 4000U)
        return false;
    attackMs_[pad] = attack;
    sustainPermille_[pad] = sustain;
    releaseMs_[pad] = release;
    return true;
}

bool UiModel::adjustEnvelope(const std::size_t parameter,
                             const int direction,
                             const bool coarse) noexcept
{
    if (parameter >= 3U) return false;
    selectedEnvelopeParameter_ = parameter;
    auto attack = attackMs_[selectedPad_];
    auto sustain = sustainPermille_[selectedPad_];
    auto release = releaseMs_[selectedPad_];
    if (parameter == 0U) {
        attack = static_cast<std::uint16_t>(std::clamp<int>(
            static_cast<int>(attack) + direction * (coarse ? 100 : 10), 0, 2000));
    } else if (parameter == 1U) {
        sustain = static_cast<std::uint16_t>(std::clamp<int>(
            static_cast<int>(sustain) + direction * (coarse ? 100 : 25), 0, 1000));
    } else {
        release = static_cast<std::uint16_t>(std::clamp<int>(
            static_cast<int>(release) + direction * (coarse ? 250 : 25), 0, 4000));
    }
    return setEnvelope(selectedPad_, attack, sustain, release);
}

bool UiModel::setMixer(const std::size_t pad, const std::uint16_t volume,
                       const std::int16_t pan, const std::int16_t pitch) noexcept
{
    if (pad >= padCount_ || volume > 1000U || pan < -100 || pan > 100
        || pitch < -24 || pitch > 24) return false;
    volumePermille_[pad] = volume;
    panPercent_[pad] = pan;
    pitchSemitones_[pad] = pitch;
    return true;
}

bool UiModel::adjustMixer(const std::size_t parameter,
                          const int direction, const bool coarse) noexcept
{
    if (parameter >= 3U) return false;
    selectedMixerParameter_ = parameter;
    auto volume = volumePermille_[selectedPad_];
    auto pan = panPercent_[selectedPad_];
    auto pitch = pitchSemitones_[selectedPad_];
    if (parameter == 0U) {
        volume = static_cast<std::uint16_t>(std::clamp<int>(
            static_cast<int>(volume) + direction * (coarse ? 100 : 25), 0, 1000));
    } else if (parameter == 1U) {
        pan = static_cast<std::int16_t>(std::clamp<int>(
            static_cast<int>(pan) + direction * (coarse ? 20 : 5), -100, 100));
    } else {
        pitch = static_cast<std::int16_t>(std::clamp<int>(
            static_cast<int>(pitch) + direction * (coarse ? 12 : 1), -24, 24));
    }
    return setMixer(selectedPad_, volume, pan, pitch);
}

bool UiModel::selectPad(const std::size_t padIndex) noexcept
{
    if (padIndex >= padCount_) {
        return false;
    }
    if (padIndex == selectedPad_) return true;
    selectedPad_ = padIndex;
    markerEditMode_ = MarkerEditMode::None;
    zoomReset();
    return true;
}

void UiModel::selectPreviousPad() noexcept
{
    selectedPad_ = (selectedPad_ + padCount_ - 1U) % padCount_;
    markerEditMode_ = MarkerEditMode::None;
    zoomReset();
}

void UiModel::selectNextPad() noexcept
{
    selectedPad_ = (selectedPad_ + 1U) % padCount_;
    markerEditMode_ = MarkerEditMode::None;
    zoomReset();
}

bool UiModel::toggleStep(const std::size_t stepIndex) noexcept
{
    if (stepIndex >= kStepCount) {
        return false;
    }
    patterns_[selectedPad_] ^= static_cast<std::uint16_t>(1U << stepIndex);
    return true;
}

bool UiModel::togglePadAtSelectedStep(const std::size_t padIndex) noexcept
{
    if (padIndex >= padCount_) return false;
    patterns_[padIndex] ^= static_cast<std::uint16_t>(1U << selectedStep_);
    return true;
}

bool UiModel::selectStep(const std::size_t stepIndex) noexcept
{
    if (stepIndex >= kStepCount) return false;
    selectedStep_ = stepIndex;
    return true;
}

void UiModel::selectPreviousStep() noexcept
{
    selectedStep_ = (selectedStep_ + kStepCount - 1U) % kStepCount;
}

void UiModel::selectNextStep() noexcept
{
    selectedStep_ = (selectedStep_ + 1U) % kStepCount;
}

void UiModel::clearSelectedPattern() noexcept
{
    patterns_[selectedPad_] = 0U;
}

void UiModel::setRunning(const bool running) noexcept
{
    running_ = running;
}

bool UiModel::setTempo(const std::uint16_t beatsPerMinute) noexcept
{
    if (beatsPerMinute < kMinimumTempo || beatsPerMinute > kMaximumTempo) {
        return false;
    }
    tempo_ = beatsPerMinute;
    return true;
}

bool UiModel::setRegion(
    const std::size_t padIndex,
    const std::uint16_t startPermille,
    const std::uint16_t endPermille) noexcept
{
    if (padIndex >= padCount_ || startPermille >= endPermille) {
        return false;
    }
    startPermille_[padIndex] = startPermille;
    endPermille_[padIndex] = endPermille;
    return true;
}

void UiModel::resetPadSettings(const std::size_t padIndex) noexcept
{
    if (padIndex >= padCount_) {
        return;
    }
    startPermille_[padIndex] = 0U;
    endPermille_[padIndex] = audio::AudioEngine::kRegionResolution;
    zoomReset();
    playbackModes_[padIndex] = audio::AudioEngine::PlaybackMode::Toggle;
    attackMs_[padIndex] = 0U;
    sustainPermille_[padIndex] = 1000U;
    releaseMs_[padIndex] = 0U;
    volumePermille_[padIndex] = 1000U;
    panPercent_[padIndex] = 0;
    pitchSemitones_[padIndex] = 0;
}

void UiModel::copyPadSettings(const std::size_t source,
                              const std::size_t destination) noexcept
{
    if (source >= padCount_ || destination >= padCount_) return;
    startPermille_[destination] = startPermille_[source];
    endPermille_[destination] = endPermille_[source];
    playbackModes_[destination] = playbackModes_[source];
    attackMs_[destination] = attackMs_[source];
    sustainPermille_[destination] = sustainPermille_[source];
    releaseMs_[destination] = releaseMs_[source];
    volumePermille_[destination] = volumePermille_[source];
    panPercent_[destination] = panPercent_[source];
    pitchSemitones_[destination] = pitchSemitones_[source];
    zoomReset();
}

void UiModel::setPlaybackMode(const std::size_t padIndex,
                              const audio::AudioEngine::PlaybackMode mode) noexcept
{
    if (padIndex < padCount_) playbackModes_[padIndex] = mode;
}

audio::AudioEngine::PlaybackMode UiModel::cycleSelectedPlaybackMode() noexcept
{
    auto& mode = playbackModes_[selectedPad_];
    switch (mode) {
    case audio::AudioEngine::PlaybackMode::OneShot:
        mode = audio::AudioEngine::PlaybackMode::Toggle;
        break;
    case audio::AudioEngine::PlaybackMode::Toggle:
        mode = audio::AudioEngine::PlaybackMode::Gate;
        break;
    case audio::AudioEngine::PlaybackMode::Gate:
        mode = audio::AudioEngine::PlaybackMode::Loop;
        break;
    case audio::AudioEngine::PlaybackMode::Loop:
        mode = audio::AudioEngine::PlaybackMode::OneShot;
        break;
    }
    return mode;
}

} // namespace groovebox::ui
