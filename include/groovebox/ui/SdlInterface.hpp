#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include <SDL.h>

#include "groovebox/ui/UiModel.hpp"
#include "groovebox/sampler/SampleData.hpp"

namespace groovebox::ui {

struct RuntimeSnapshot final {
    std::uint8_t currentStep{0U};
    std::uint32_t activeVoices{0U};
    std::uint64_t xruns{0U};
    std::uint16_t activePadMask{0U};
    std::uint16_t loadedPadMask{0U};
    std::uint16_t selectedPlayhead{0U};
    const sampler::SampleData* selectedSample{nullptr};
    std::uint8_t flashPad{255U};
    std::uint8_t copiedPad{255U};
    std::uint8_t lastMidiVelocity{0U};
    bool midiConnected{false};
    bool loadingSample{false};
    bool loadFailed{false};
    bool recordMode{false};
    bool recording{false};
    bool monitoring{false};
    bool captureIsSystemMonitor{false};
    std::uint16_t captureGainPermille{0U};
    std::uint16_t inputPeakPermille{0U};
    std::uint32_t recordedFrames{0U};
    std::uint32_t captureSampleRate{0U};
    std::string captureSourceLabel;
};

class SdlInterface final {
public:
    SdlInterface() = default;
    ~SdlInterface();

    SdlInterface(const SdlInterface&) = delete;
    SdlInterface& operator=(const SdlInterface&) = delete;

    bool open(std::string& errorMessage);
    void close() noexcept;
    [[nodiscard]] Action waitAction(std::size_t padCount, int timeoutMilliseconds);
    void render(const UiModel& model, const RuntimeSnapshot& runtime) noexcept;

    [[nodiscard]] static Action actionAt(
        int logicalX,
        int logicalY,
        std::size_t padCount,
        bool secondary = false) noexcept;

private:
    [[nodiscard]] Action actionFromEvent(
        const SDL_Event& event,
        std::size_t padCount) noexcept;
    void setColor(std::uint8_t red, std::uint8_t green, std::uint8_t blue) noexcept;
    void fillRect(int x, int y, int width, int height) noexcept;
    void outlineRect(int x, int y, int width, int height) noexcept;
    void drawText(const std::string& text, int x, int y, int scale,
                  int horizontalScale = 0, int characterAdvance = 0) noexcept;

    SDL_Window* window_{nullptr};
    SDL_Renderer* renderer_{nullptr};
    bool initialized_{false};
    int mouseHeldPad_{-1};
    std::uint16_t keyboardHeldMask_{0U};
    bool showHelp_{false};
};

} // namespace groovebox::ui
