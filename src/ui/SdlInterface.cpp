#include "groovebox/ui/SdlInterface.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>

namespace groovebox::ui {

namespace {

constexpr int kLogicalWidth = 960;
constexpr int kLogicalHeight = 768;
constexpr int kGrid = 8;
constexpr int cell(const int count) noexcept { return count * kGrid; }

struct Rect final {
    int x;
    int y;
    int width;
    int height;
};

constexpr Rect kPlayRect{cell(40), cell(3), cell(17), cell(7)};
constexpr Rect kStopRect{cell(58), cell(3), cell(17), cell(7)};
constexpr Rect kPanicRect{cell(76), cell(3), cell(12), cell(7)};
constexpr Rect kTempoDownRect{cell(101), cell(3), cell(5), cell(7)};
constexpr Rect kTempoUpRect{cell(107), cell(3), cell(5), cell(7)};
constexpr Rect kLoadRect{cell(6), cell(63), cell(14), cell(5)};
constexpr Rect kClearSampleRect{cell(21), cell(63), cell(8), cell(5)};
constexpr Rect kModeRect{cell(6), cell(69), cell(23), cell(5)};
constexpr Rect kCopyRect{cell(48), cell(58), cell(12), cell(4)};
constexpr Rect kPasteRect{cell(61), cell(58), cell(12), cell(4)};
constexpr Rect kCropRect{cell(74), cell(58), cell(16), cell(4)};
constexpr Rect kWaveformRect{cell(32), cell(63), cell(80), cell(11)};
constexpr Rect kRecordRect{cell(6), cell(75), cell(14), cell(4)};
constexpr Rect kCaptureSourceRect{cell(21), cell(75), cell(22), cell(4)};
constexpr Rect kMonitorRect{cell(44), cell(75), cell(14), cell(4)};
constexpr Rect kInputGainDownRect{cell(59), cell(75), cell(5), cell(4)};
constexpr Rect kInputGainUpRect{cell(81), cell(75), cell(5), cell(4)};
constexpr Rect kPanelTabRect{cell(6), cell(79), cell(48), cell(3)};
constexpr Rect kZoomOutRect{cell(96), cell(75), cell(7), cell(4)};
constexpr Rect kZoomInRect{cell(105), cell(75), cell(7), cell(4)};
constexpr std::array<Rect, 3U> kEnvelopeDownRects{{
    {cell(6), cell(83), cell(5), cell(4)},
    {cell(41), cell(83), cell(5), cell(4)},
    {cell(76), cell(83), cell(5), cell(4)}}};
constexpr std::array<Rect, 3U> kEnvelopeUpRects{{
    {cell(34), cell(83), cell(5), cell(4)},
    {cell(69), cell(83), cell(5), cell(4)},
    {cell(104), cell(83), cell(5), cell(4)}}};

constexpr std::array<SDL_Keycode, 16U> kPadKeys{
    SDLK_1, SDLK_2, SDLK_3, SDLK_4,
    SDLK_q, SDLK_w, SDLK_e, SDLK_r,
    SDLK_a, SDLK_s, SDLK_d, SDLK_f,
    SDLK_z, SDLK_x, SDLK_c, SDLK_v};

std::size_t padIndexForKey(const SDL_Keycode key, const std::size_t padCount) noexcept
{
    for (std::size_t index = 0U; index < padCount && index < kPadKeys.size(); ++index) {
        if (key == kPadKeys[index]) return index;
    }
    return kPadKeys.size();
}

bool contains(const Rect& rectangle, const int x, const int y) noexcept
{
    return x >= rectangle.x && y >= rectangle.y
        && x < rectangle.x + rectangle.width
        && y < rectangle.y + rectangle.height;
}

Rect padRect(const std::size_t index) noexcept
{
    const auto column = static_cast<int>(index % 4U);
    const auto row = static_cast<int>(index / 4U);
    return Rect{cell(6 + column * 11), cell(18 + row * 10), cell(10), cell(9)};
}

Rect stepRect(const std::size_t index) noexcept
{
    const auto column = static_cast<int>(index % 4U);
    const auto row = static_cast<int>(index / 4U);
    return Rect{cell(64 + column * 11), cell(18 + row * 10), cell(10), cell(9)};
}

const char* playbackModeName(const audio::AudioEngine::PlaybackMode mode) noexcept
{
    switch (mode) {
    case audio::AudioEngine::PlaybackMode::OneShot: return "ONE SHOT";
    case audio::AudioEngine::PlaybackMode::Toggle: return "TOGGLE";
    case audio::AudioEngine::PlaybackMode::Gate: return "GATE";
    case audio::AudioEngine::PlaybackMode::Loop: return "LOOP";
    }
    return "TOGGLE";
}

std::array<std::uint8_t, 7U> glyphRows(const char character) noexcept
{
    switch (character) {
    case 'A': return {14, 17, 17, 31, 17, 17, 17};
    case 'B': return {30, 17, 17, 30, 17, 17, 30};
    case 'C': return {14, 17, 16, 16, 16, 17, 14};
    case 'D': return {30, 17, 17, 17, 17, 17, 30};
    case 'E': return {31, 16, 16, 30, 16, 16, 31};
    case 'F': return {31, 16, 16, 30, 16, 16, 16};
    case 'G': return {14, 17, 16, 23, 17, 17, 15};
    case 'H': return {17, 17, 17, 31, 17, 17, 17};
    case 'I': return {14, 4, 4, 4, 4, 4, 14};
    case 'J': return {7, 2, 2, 2, 18, 18, 12};
    case 'K': return {17, 18, 20, 24, 20, 18, 17};
    case 'L': return {16, 16, 16, 16, 16, 16, 31};
    case 'M': return {17, 27, 21, 21, 17, 17, 17};
    case 'N': return {17, 25, 21, 19, 17, 17, 17};
    case 'O': return {14, 17, 17, 17, 17, 17, 14};
    case 'P': return {30, 17, 17, 30, 16, 16, 16};
    case 'Q': return {14, 17, 17, 17, 21, 18, 13};
    case 'R': return {30, 17, 17, 30, 20, 18, 17};
    case 'S': return {15, 16, 16, 14, 1, 1, 30};
    case 'T': return {31, 4, 4, 4, 4, 4, 4};
    case 'U': return {17, 17, 17, 17, 17, 17, 14};
    case 'V': return {17, 17, 17, 17, 17, 10, 4};
    case 'W': return {17, 17, 17, 21, 21, 21, 10};
    case 'X': return {17, 17, 10, 4, 10, 17, 17};
    case 'Y': return {17, 17, 10, 4, 4, 4, 4};
    case 'Z': return {31, 1, 2, 4, 8, 16, 31};
    case '0': return {14, 17, 19, 21, 25, 17, 14};
    case '1': return {4, 12, 4, 4, 4, 4, 14};
    case '2': return {14, 17, 1, 2, 4, 8, 31};
    case '3': return {30, 1, 1, 14, 1, 1, 30};
    case '4': return {2, 6, 10, 18, 31, 2, 2};
    case '5': return {31, 16, 16, 30, 1, 1, 30};
    case '6': return {14, 16, 16, 30, 17, 17, 14};
    case '7': return {31, 1, 2, 4, 8, 8, 8};
    case '8': return {14, 17, 17, 14, 17, 17, 14};
    case '9': return {14, 17, 17, 15, 1, 1, 14};
    case '-': return {0, 0, 0, 31, 0, 0, 0};
    case '+': return {0, 4, 4, 31, 4, 4, 0};
    case ':': return {0, 4, 4, 0, 4, 4, 0};
    case '/': return {1, 1, 2, 4, 8, 16, 16};
    case '.': return {0, 0, 0, 0, 0, 12, 12};
    case '%': return {17, 1, 2, 4, 8, 16, 17};
    default: return {0, 0, 0, 0, 0, 0, 0};
    }
}

} // namespace

SdlInterface::~SdlInterface()
{
    close();
}

bool SdlInterface::open(std::string& errorMessage)
{
    if (initialized_) {
        errorMessage = "La interfaz SDL2 ya estaba abierta.";
        return false;
    }
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        errorMessage = std::string{"SDL2 no pudo iniciar video: "} + SDL_GetError();
        return false;
    }
    initialized_ = true;
    static_cast<void>(SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0"));

    window_ = SDL_CreateWindow(
        "OGRO Groovebox",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        kLogicalWidth,
        kLogicalHeight,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (window_ == nullptr) {
        errorMessage = std::string{"SDL2 no pudo crear la ventana: "} + SDL_GetError();
        close();
        return false;
    }
    SDL_SetWindowMinimumSize(window_, 800, 540);

    renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_ACCELERATED);
    if (renderer_ == nullptr) {
        renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
    }
    if (renderer_ == nullptr) {
        errorMessage = std::string{"SDL2 no pudo crear el renderer: "} + SDL_GetError();
        close();
        return false;
    }
    if (SDL_RenderSetLogicalSize(renderer_, kLogicalWidth, kLogicalHeight) != 0) {
        errorMessage = std::string{"SDL2 no pudo fijar la resolución lógica: "}
            + SDL_GetError();
        close();
        return false;
    }
    static_cast<void>(SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND));
    return true;
}

void SdlInterface::close() noexcept
{
    if (renderer_ != nullptr) {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    if (window_ != nullptr) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    if (initialized_) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        initialized_ = false;
    }
}

Action SdlInterface::waitAction(
    const std::size_t padCount,
    const int timeoutMilliseconds)
{
    SDL_Event event{};
    if (SDL_WaitEventTimeout(&event, timeoutMilliseconds) == 0) {
        return {};
    }

    do {
        const auto action = actionFromEvent(event, padCount);
        if (action.type != ActionType::None) {
            return action;
        }
    } while (SDL_PollEvent(&event) != 0);

    return {};
}

Action SdlInterface::actionFromEvent(
    const SDL_Event& event,
    const std::size_t padCount) noexcept
{
    if (event.type == SDL_QUIT) {
        return {ActionType::Quit, 0U};
    }
    if (event.type == SDL_WINDOWEVENT
        && event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
        auto held = keyboardHeldMask_;
        if (mouseHeldPad_ >= 0) {
            held |= static_cast<std::uint16_t>(1U << mouseHeldPad_);
        }
        keyboardHeldMask_ = 0U;
        mouseHeldPad_ = -1;
        return held == 0U ? Action{} : Action{ActionType::ReleaseHeldPads, 0U, held};
    }
    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT
        && mouseHeldPad_ >= 0) {
        const auto pad = static_cast<std::size_t>(mouseHeldPad_);
        mouseHeldPad_ = -1;
        return {ActionType::ReleasePad, pad};
    }
    if (event.type == SDL_MOUSEBUTTONDOWN
        && (event.button.button == SDL_BUTTON_LEFT
            || event.button.button == SDL_BUTTON_RIGHT)) {
        float logicalX = 0.0F;
        float logicalY = 0.0F;
        SDL_RenderWindowToLogical(
            renderer_, event.button.x, event.button.y, &logicalX, &logicalY);
        const auto action = actionAt(
            static_cast<int>(logicalX), static_cast<int>(logicalY), padCount,
            event.button.button == SDL_BUTTON_RIGHT);
        if (event.button.button == SDL_BUTTON_LEFT
            && action.type == ActionType::TriggerAndSelectPad) {
            mouseHeldPad_ = static_cast<int>(action.index);
        }
        return action;
    }
    if (event.type == SDL_KEYUP) {
        const auto index = padIndexForKey(event.key.keysym.sym, padCount);
        if (index >= padCount) return {};
        const auto bit = static_cast<std::uint16_t>(1U << index);
        if ((keyboardHeldMask_ & bit) == 0U) return {};
        keyboardHeldMask_ &= static_cast<std::uint16_t>(~bit);
        return {ActionType::ReleasePad, index};
    }
    if (event.type != SDL_KEYDOWN
        || (event.key.repeat != 0 && event.key.keysym.sym != SDLK_LEFT
            && event.key.keysym.sym != SDLK_RIGHT)) {
        return {};
    }

    const auto key = event.key.keysym.sym;
    if (key == SDLK_F1) { showHelp_ = !showHelp_; return {}; }
    if (key == SDLK_ESCAPE) return {ActionType::Quit, 0U};
    if (key == SDLK_TAB) return {ActionType::ToggleStepEditMode, 0U};
    if (key == SDLK_SPACE) return {ActionType::TogglePlayback, 0U};
    if (key == SDLK_t) return {ActionType::StopTransport, 0U};
    if (key == SDLK_p) return {ActionType::Panic, 0U};
    if (key == SDLK_o) return {ActionType::LoadSample, 0U};
    if (key == SDLK_m) return {ActionType::CyclePlaybackMode, 0U};
    if (key == SDLK_r && (event.key.keysym.mod & KMOD_SHIFT) != 0) {
        return {ActionType::Rewind, 0U};
    }
    if (key == SDLK_BACKSPACE || key == SDLK_DELETE) {
        return {(event.key.keysym.mod & KMOD_SHIFT) != 0
            ? ActionType::ClearSample : ActionType::ClearPattern, 0U};
    }
    if (key == SDLK_i) return {ActionType::ToggleStartEdit, 0U};
    if (key == SDLK_k) return {ActionType::ToggleEndEdit, 0U};
    if (key == SDLK_F2) return {ActionType::CopyPad, 0U};
    if (key == SDLK_F3) return {ActionType::PastePad, 0U};
    if (key == SDLK_F4) return {ActionType::CropPad, 0U};
    if (key == SDLK_F5) return {ActionType::ToggleRecordMode, 0U};
    if (key == SDLK_F6) return {ActionType::NextCaptureSource, 0U};
    if (key == SDLK_F7) return {ActionType::ToggleMixerPage, 0U};
    if (key == SDLK_F12) return {ActionType::ToggleInputMonitoring, 0U};
    if (key == SDLK_COMMA) return {ActionType::CaptureGainDown, 0U};
    if (key == SDLK_PERIOD) return {ActionType::CaptureGainUp, 0U};
    if (key == SDLK_F11) return {ActionType::CycleEnvelopeParameter, 0U};
    if (key == SDLK_PAGEUP) return {ActionType::EnvelopeUp, 3U,
        static_cast<std::uint16_t>((event.key.keysym.mod & KMOD_SHIFT) != 0 ? 1U : 0U)};
    if (key == SDLK_PAGEDOWN) return {ActionType::EnvelopeDown, 3U,
        static_cast<std::uint16_t>((event.key.keysym.mod & KMOD_SHIFT) != 0 ? 1U : 0U)};
    if (key == SDLK_LEFT) return {ActionType::MoveMarkerLeft, 0U,
        static_cast<std::uint16_t>((event.key.keysym.mod & KMOD_SHIFT) != 0 ? 1U : 0U)};
    if (key == SDLK_RIGHT) return {ActionType::MoveMarkerRight, 0U,
        static_cast<std::uint16_t>((event.key.keysym.mod & KMOD_SHIFT) != 0 ? 1U : 0U)};
    if (key == SDLK_UP) return {ActionType::SelectPreviousPad, 0U};
    if (key == SDLK_DOWN) return {ActionType::SelectNextPad, 0U};
    if (key == SDLK_LEFTBRACKET) return {ActionType::ZoomOut, 0U};
    if (key == SDLK_RIGHTBRACKET) return {ActionType::ZoomIn, 0U};
    if (key == SDLK_0 || key == SDLK_F8) return {ActionType::ZoomReset, 0U};
    if (key == SDLK_F9) return {ActionType::ZoomOut, 0U};
    if (key == SDLK_F10) return {ActionType::ZoomIn, 0U};
    if (key == SDLK_MINUS || key == SDLK_KP_MINUS) {
        return {ActionType::TempoDown, 0U};
    }
    if (key == SDLK_PLUS || key == SDLK_EQUALS || key == SDLK_KP_PLUS) {
        return {ActionType::TempoUp, 0U};
    }

    const auto index = padIndexForKey(key, padCount);
    if (index < padCount) {
        keyboardHeldMask_ |= static_cast<std::uint16_t>(1U << index);
        return {ActionType::PadKey, index,
            static_cast<std::uint16_t>((event.key.keysym.mod & KMOD_SHIFT) != 0 ? 1U : 0U)};
    }
    return {};
}

Action SdlInterface::actionAt(
    const int logicalX,
    const int logicalY,
    const std::size_t padCount,
    const bool secondary) noexcept
{
    static_cast<void>(secondary);
    const auto availablePads = std::min(padCount, UiModel::kMaximumPads);
    for (std::size_t index = 0U; index < availablePads; ++index) {
        if (contains(padRect(index), logicalX, logicalY)) {
            return {ActionType::TriggerAndSelectPad, index};
        }
    }
    for (std::size_t index = 0U; index < UiModel::kStepCount; ++index) {
        if (contains(stepRect(index), logicalX, logicalY)) {
            return {ActionType::SelectStep, index};
        }
    }
    if (contains(kPlayRect, logicalX, logicalY)) {
        return {ActionType::TogglePlayback, 0U};
    }
    if (contains(kStopRect, logicalX, logicalY)) {
        return {ActionType::StopTransport, 0U};
    }
    if (contains(kPanicRect, logicalX, logicalY)) {
        return {ActionType::Panic, 0U};
    }
    if (contains(kTempoDownRect, logicalX, logicalY)) {
        return {ActionType::TempoDown, 0U};
    }
    if (contains(kTempoUpRect, logicalX, logicalY)) {
        return {ActionType::TempoUp, 0U};
    }
    if (contains(kLoadRect, logicalX, logicalY)) {
        return {ActionType::LoadSample, 0U};
    }
    if (contains(kClearSampleRect, logicalX, logicalY)) {
        return {ActionType::ClearSample, 0U};
    }
    if (contains(kModeRect, logicalX, logicalY)) {
        return {ActionType::CyclePlaybackMode, 0U};
    }
    if (contains(kCopyRect, logicalX, logicalY)) return {ActionType::CopyPad, 0U};
    if (contains(kPasteRect, logicalX, logicalY)) return {ActionType::PastePad, 0U};
    if (contains(kCropRect, logicalX, logicalY)) return {ActionType::CropPad, 0U};
    if (contains(kRecordRect, logicalX, logicalY)) return {ActionType::ToggleRecordMode, 0U};
    if (contains(kCaptureSourceRect, logicalX, logicalY))
        return {ActionType::NextCaptureSource, 0U};
    if (contains(kMonitorRect, logicalX, logicalY))
        return {ActionType::ToggleInputMonitoring, 0U};
    if (contains(kInputGainDownRect, logicalX, logicalY))
        return {ActionType::CaptureGainDown, 0U};
    if (contains(kInputGainUpRect, logicalX, logicalY))
        return {ActionType::CaptureGainUp, 0U};
    if (contains(kPanelTabRect, logicalX, logicalY))
        return {ActionType::ToggleMixerPage, 0U};
    if (contains(kWaveformRect, logicalX, logicalY)) {
        const auto relative = std::clamp(logicalX - kWaveformRect.x, 0, kWaveformRect.width);
        const auto fraction = static_cast<std::uint16_t>(
            static_cast<std::uint32_t>(relative) * audio::AudioEngine::kRegionResolution
                / static_cast<std::uint32_t>(kWaveformRect.width));
        return {ActionType::PlaceMarker, 0U, fraction};
    }
    if (contains(kZoomOutRect, logicalX, logicalY)) return {ActionType::ZoomOut, 0U};
    if (contains(kZoomInRect, logicalX, logicalY)) return {ActionType::ZoomIn, 0U};
    for (std::size_t index = 0U; index < 3U; ++index) {
        if (contains(kEnvelopeDownRects[index], logicalX, logicalY))
            return {ActionType::EnvelopeDown, index};
        if (contains(kEnvelopeUpRects[index], logicalX, logicalY))
            return {ActionType::EnvelopeUp, index};
    }
    return {};
}

void SdlInterface::setColor(
    const std::uint8_t red,
    const std::uint8_t green,
    const std::uint8_t blue) noexcept
{
    static_cast<void>(SDL_SetRenderDrawColor(renderer_, red, green, blue, 255U));
}

void SdlInterface::fillRect(
    const int x,
    const int y,
    const int width,
    const int height) noexcept
{
    const SDL_Rect rectangle{x, y, width, height};
    static_cast<void>(SDL_RenderFillRect(renderer_, &rectangle));
}

void SdlInterface::outlineRect(
    const int x,
    const int y,
    const int width,
    const int height) noexcept
{
    const SDL_Rect rectangle{x, y, width, height};
    static_cast<void>(SDL_RenderDrawRect(renderer_, &rectangle));
}

void SdlInterface::drawText(
    const std::string& text,
    const int x,
    const int y,
    const int scale,
    const int horizontalScale,
    const int characterAdvance) noexcept
{
    const int xScale = horizontalScale == 0 ? scale : horizontalScale;
    int cursor = x;
    for (const char character : text) {
        const auto rows = glyphRows(character >= 'a' && character <= 'z'
                ? static_cast<char>(character - 'a' + 'A')
                : character);
        for (std::size_t row = 0U; row < rows.size(); ++row) {
            for (int column = 0; column < 5; ++column) {
                const auto bit = static_cast<std::uint8_t>(1U << (4 - column));
                if ((rows[row] & bit) != 0U) {
                    fillRect(
                        cursor + column * xScale,
                        y + static_cast<int>(row) * scale,
                        xScale,
                        scale);
                }
            }
        }
        // Cada glifo ocupa un número entero de celdas, incluso los espacios.
        cursor += characterAdvance == 0 ? kGrid * xScale : characterAdvance;
    }
}

void SdlInterface::render(
    const UiModel& model,
    const RuntimeSnapshot& runtime) noexcept
{
    if (renderer_ == nullptr) {
        return;
    }

    setColor(17U, 19U, 22U);
    static_cast<void>(SDL_RenderClear(renderer_));
    setColor(236U, 103U, 43U);
    drawText("OGRO", cell(6), cell(2), 8, 9, cell(7));
    setColor(172U, 178U, 184U);
    drawText("GROOVEBOX", cell(6), cell(10), 3);

    setColor(model.isRunning() ? 37U : 48U, model.isRunning() ? 156U : 52U, 72U);
    fillRect(kPlayRect.x, kPlayRect.y, kPlayRect.width, kPlayRect.height);
    setColor(245U, 245U, 240U);
    drawText(model.isRunning() ? "PAUSA" : "PLAY", cell(42), cell(5), 3);

    setColor(48U, 52U, 58U);
    fillRect(kStopRect.x, kStopRect.y, kStopRect.width, kStopRect.height);
    setColor(132U, 43U, 43U);
    fillRect(kPanicRect.x, kPanicRect.y, kPanicRect.width, kPanicRect.height);
    setColor(220U, 222U, 224U);
    drawText("STOP", cell(60), cell(5), 3);
    drawText("PANIC", cell(77), cell(5), 2);

    setColor(176U, 181U, 186U);
    drawText("BPM", cell(90), cell(3), 2);
    setColor(245U, 245U, 240U);
    drawText(std::to_string(model.tempo()), cell(90), cell(6), 2);

    setColor(48U, 52U, 58U);
    fillRect(kTempoDownRect.x, kTempoDownRect.y, kTempoDownRect.width, kTempoDownRect.height);
    fillRect(kTempoUpRect.x, kTempoUpRect.y, kTempoUpRect.width, kTempoUpRect.height);
    setColor(236U, 103U, 43U);
    drawText("-", cell(102), cell(5), 3);
    drawText("+", cell(108), cell(5), 3);

    setColor(135U, 141U, 148U);
    drawText("PADS", cell(6), cell(14), 2);
    drawText(model.stepEditMode() ? "PASOS / EDIT TAB" : "PASOS / TAB", cell(64), cell(14), 2);

    for (std::size_t index = 0U; index < UiModel::kMaximumPads; ++index) {
        const auto rectangle = padRect(index);
        const bool available = index < model.padCount()
            && (runtime.loadedPadMask & static_cast<std::uint16_t>(1U << index)) != 0U;
        const bool selected = index == model.selectedPad();
        const bool active = (runtime.activePadMask
            & static_cast<std::uint16_t>(1U << index)) != 0U;
        const bool flashed = runtime.flashPad == static_cast<std::uint8_t>(index);
        const bool onStep = (model.stepPadMask(model.selectedStep())
            & static_cast<std::uint16_t>(1U << index)) != 0U;
        setColor(
            flashed ? 239U : (active ? 38U : (onStep ? 219U : (selected ? 181U : (available ? 63U : 30U)))),
            flashed ? 151U : (active ? 151U : (onStep ? 86U : (selected ? 72U : (available ? 67U : 32U)))),
            flashed ? 62U : (active ? 78U : (onStep ? 37U : (selected ? 34U : (available ? 73U : 35U)))));
        fillRect(rectangle.x, rectangle.y, rectangle.width, rectangle.height);
        if (selected) {
            setColor(244U, 130U, 64U);
            outlineRect(rectangle.x - 2, rectangle.y - 2,
                        rectangle.width + 4, rectangle.height + 4);
        }
        setColor(available || selected ? 242U : 88U,
                 available || selected ? 242U : 91U,
                 available || selected ? 238U : 96U);
        drawText(std::to_string(index + 1U),
                 rectangle.x + cell(index + 1U < 10U ? 4 : 2),
                 rectangle.y + cell(3), 3);
    }

    for (std::size_t index = 0U; index < UiModel::kStepCount; ++index) {
        const auto rectangle = stepRect(index);
        const bool enabled = model.stepPadMask(index) != 0U;
        const bool playhead = model.isRunning()
            && runtime.currentStep == static_cast<std::uint8_t>(index);
        setColor(enabled ? 219U : 46U, enabled ? 86U : 50U, enabled ? 37U : 56U);
        fillRect(rectangle.x, rectangle.y, rectangle.width, rectangle.height);
        if (playhead) {
            setColor(93U, 220U, 142U);
            outlineRect(rectangle.x - 3, rectangle.y - 3,
                        rectangle.width + 6, rectangle.height + 6);
        }
        if (index == model.selectedStep()) {
            setColor(244U, 130U, 64U);
            outlineRect(rectangle.x - 2, rectangle.y - 2,
                        rectangle.width + 4, rectangle.height + 4);
        }
        setColor(enabled ? 250U : 150U, enabled ? 245U : 155U,
                 enabled ? 238U : 160U);
        drawText(std::to_string(index + 1U),
                 rectangle.x + cell(index + 1U < 10U ? 4 : 2),
                 rectangle.y + cell(3), 3);
    }

    setColor(135U, 141U, 148U);
    drawText("PAD " + std::to_string(model.selectedPad() + 1U)
        + " / SAMPLE", cell(6), cell(59), 2);
    setColor(48U, 52U, 58U);
    fillRect(kCopyRect.x, kCopyRect.y, kCopyRect.width, kCopyRect.height);
    fillRect(kPasteRect.x, kPasteRect.y, kPasteRect.width, kPasteRect.height);
    fillRect(kCropRect.x, kCropRect.y, kCropRect.width, kCropRect.height);
    setColor(235U, 236U, 232U);
    drawText("F2 COP", cell(48), cell(59), 2);
    drawText("F3 PEG", cell(61), cell(59), 2);
    drawText("F4 CROP", cell(74), cell(59), 2);
    if (runtime.copiedPad != 255U) {
        drawText("COP " + std::to_string(runtime.copiedPad + 1U), cell(96), cell(59), 2);
    }
    setColor(48U, 52U, 58U);
    fillRect(kLoadRect.x, kLoadRect.y, kLoadRect.width, kLoadRect.height);
    fillRect(kClearSampleRect.x, kClearSampleRect.y,
             kClearSampleRect.width, kClearSampleRect.height);
    fillRect(kModeRect.x, kModeRect.y, kModeRect.width, kModeRect.height);
    setColor(235U, 236U, 232U);
    drawText("CARGAR", cell(7), cell(65), 2);
    drawText("VAC", cell(22), cell(65), 2);
    drawText(playbackModeName(model.playbackMode(model.selectedPad())), cell(8), cell(71), 2);

    setColor(27U, 30U, 34U);
    fillRect(kWaveformRect.x, kWaveformRect.y,
             kWaveformRect.width, kWaveformRect.height);
    const auto* const sample = runtime.selectedSample;
    if (runtime.loadingSample) {
        setColor(235U, 236U, 232U);
        drawText("PROCESANDO...", cell(44), cell(67), 2);
    } else if (runtime.loadFailed) {
        setColor(228U, 82U, 70U);
        drawText("ERROR - VER TERMINAL", cell(40), cell(67), 2);
    } else if (sample != nullptr && sample->isLoaded()
        && sample->waveformMinimum.size() == sampler::SampleData::kWaveformPointCount
        && sample->waveformMaximum.size() == sampler::SampleData::kWaveformPointCount) {
        setColor(101U, 181U, 209U);
        const int center = kWaveformRect.y + kWaveformRect.height / 2;
        const auto span = static_cast<std::uint32_t>(model.viewEnd()) - model.viewStart();
        for (int column = 0; column < kWaveformRect.width; ++column) {
            const auto firstPosition = model.viewStart()
                + span * static_cast<std::uint32_t>(column)
                    / static_cast<std::uint32_t>(kWaveformRect.width);
            const auto lastPosition = model.viewStart()
                + span * static_cast<std::uint32_t>(column + 1)
                    / static_cast<std::uint32_t>(kWaveformRect.width);
            const auto firstPoint = std::min<std::size_t>(
                static_cast<std::size_t>(firstPosition) * sample->kWaveformPointCount
                    / audio::AudioEngine::kRegionResolution,
                sample->kWaveformPointCount - 1U);
            const auto lastPoint = std::min<std::size_t>(
                static_cast<std::size_t>(lastPosition) * sample->kWaveformPointCount
                    / audio::AudioEngine::kRegionResolution + 1U,
                sample->kWaveformPointCount);
            float minimum = 1.0F;
            float maximum = -1.0F;
            for (auto point = firstPoint; point < lastPoint; ++point) {
                minimum = std::min(minimum, sample->waveformMinimum[point]);
                maximum = std::max(maximum, sample->waveformMaximum[point]);
            }
            const int amplitude = kWaveformRect.height / 2 - cell(1);
            const int top = center - static_cast<int>(maximum * amplitude);
            const int bottom = center - static_cast<int>(minimum * amplitude);
            static_cast<void>(SDL_RenderDrawLine(
                renderer_, kWaveformRect.x + column, top,
                kWaveformRect.x + column, bottom));
        }
    } else {
        setColor(105U, 110U, 116U);
        drawText("PAD VACIO", cell(57), cell(67), 2);
    }
    const auto span = static_cast<int>(model.viewEnd()) - model.viewStart();
    const auto start = static_cast<int>(model.startPermille(model.selectedPad()));
    const auto end = static_cast<int>(model.endPermille(model.selectedPad()));
    if (start >= model.viewStart() && start <= model.viewEnd()) {
        const int startX = kWaveformRect.x
            + (start - model.viewStart()) * kWaveformRect.width / span;
        setColor(93U, 220U, 142U);
        static_cast<void>(SDL_RenderDrawLine(renderer_, startX, kWaveformRect.y,
            startX, kWaveformRect.y + kWaveformRect.height));
    }
    if (end >= model.viewStart() && end <= model.viewEnd()) {
        const int endX = kWaveformRect.x
            + (end - model.viewStart()) * kWaveformRect.width / span;
        setColor(236U, 103U, 43U);
        static_cast<void>(SDL_RenderDrawLine(renderer_, endX, kWaveformRect.y,
            endX, kWaveformRect.y + kWaveformRect.height));
    }
    if ((runtime.activePadMask & static_cast<std::uint16_t>(1U << model.selectedPad())) != 0U
        && runtime.selectedPlayhead >= model.viewStart()
        && runtime.selectedPlayhead <= model.viewEnd()) {
        const int playX = kWaveformRect.x
            + (static_cast<int>(runtime.selectedPlayhead) - model.viewStart())
                * kWaveformRect.width / span;
        setColor(248U, 242U, 116U);
        static_cast<void>(SDL_RenderDrawLine(renderer_, playX, kWaveformRect.y,
            playX, kWaveformRect.y + kWaveformRect.height));
    }
    setColor(runtime.recording ? 183U : runtime.recordMode ? 115U : 48U,
             runtime.recording ? 37U : runtime.recordMode ? 52U : 52U,
             runtime.recording ? 43U : runtime.recordMode ? 58U : 58U);
    fillRect(kRecordRect.x, kRecordRect.y, kRecordRect.width, kRecordRect.height);
    setColor(48U, 52U, 58U);
    fillRect(kCaptureSourceRect.x, kCaptureSourceRect.y,
             kCaptureSourceRect.width, kCaptureSourceRect.height);
    setColor(runtime.monitoring ? 37U : 48U,
             runtime.monitoring ? 102U : 52U,
             runtime.monitoring ? 69U : 58U);
    fillRect(kMonitorRect.x, kMonitorRect.y,
             kMonitorRect.width, kMonitorRect.height);
    setColor(48U, 52U, 58U);
    fillRect(cell(59), cell(75), cell(27), cell(4));
    setColor(55U, 59U, 64U);
    fillRect(kInputGainDownRect.x, kInputGainDownRect.y,
             kInputGainDownRect.width, kInputGainDownRect.height);
    fillRect(kInputGainUpRect.x, kInputGainUpRect.y,
             kInputGainUpRect.width, kInputGainUpRect.height);
    setColor(235U, 236U, 232U);
    const auto recordLabel = runtime.recording && runtime.captureSampleRate != 0U
        ? "REC " + std::to_string(runtime.recordedFrames / runtime.captureSampleRate) + "S"
        : runtime.recording ? std::string{"REC ON"} : std::string{"F5 REC"};
    drawText(recordLabel.substr(0U, 6U), cell(7), cell(76), 2);
    const auto sourceLabel = runtime.captureSourceLabel.empty()
        ? std::string{"F6 FUENTE"} : runtime.captureSourceLabel.substr(0U, 9U);
    drawText(sourceLabel, cell(22), cell(76), 2);
    drawText(runtime.captureIsSystemMonitor ? "SYS --"
        : runtime.monitoring ? "MON ON" : "MON NO", cell(45), cell(76), 2);
    drawText("-", cell(60), cell(76), 2);
    drawText("IN " + std::to_string(runtime.captureGainPermille / 10U) + "%",
             cell(65), cell(76), 2);
    drawText("+", cell(82), cell(76), 2);
    const auto zoom = audio::AudioEngine::kRegionResolution
        / (model.viewEnd() - model.viewStart());
    setColor(runtime.inputPeakPermille >= 1000U ? 228U : 120U,
             runtime.inputPeakPermille >= 1000U ? 82U : 126U,
             runtime.inputPeakPermille >= 1000U ? 70U : 132U);
    drawText(runtime.inputPeakPermille >= 1000U ? "CLIP"
        : "Z" + std::to_string(zoom) + "X", cell(87), cell(76), 2);
    setColor(48U, 52U, 58U);
    fillRect(kZoomOutRect.x, kZoomOutRect.y, kZoomOutRect.width, kZoomOutRect.height);
    fillRect(kZoomInRect.x, kZoomInRect.y, kZoomInRect.width, kZoomInRect.height);
    setColor(235U, 236U, 232U);
    drawText("-", cell(99), cell(76), 2);
    drawText("+", cell(108), cell(76), 2);

    setColor(31U, 34U, 39U);
    fillRect(kPanelTabRect.x, kPanelTabRect.y,
             kPanelTabRect.width, kPanelTabRect.height);
    setColor(135U, 141U, 148U);
    drawText(model.showMixerPage() ? "F7 MIX / F11 PGUP PGDN"
        : "F7 ENV / F11 PGUP PGDN", cell(6), cell(80), 2);
    const auto selected = model.selectedPad();
    const std::array<std::string, 3U> envelopeTexts{
        "ATK " + std::to_string(model.attackMs(selected)) + "MS",
        "SUS " + std::to_string(model.sustainPermille(selected) / 10U) + "%",
        "REL " + std::to_string(model.releaseMs(selected)) + "MS"};
    const auto pan = model.panPercent(selected);
    const auto pitch = model.pitchSemitones(selected);
    const std::array<std::string, 3U> mixerTexts{
        "VOL " + std::to_string(model.volumePermille(selected) / 10U) + "%",
        pan == 0 ? "PAN C" : "PAN " + std::string{pan < 0 ? "L" : "R"}
            + std::to_string(std::abs(pan)),
        "PIT " + std::string{pitch >= 0 ? "+" : "-"}
            + std::to_string(std::abs(pitch)) + "ST"};
    const std::array<std::uint16_t, 3U> envelopeValues{
        model.attackMs(selected), model.sustainPermille(selected),
        model.releaseMs(selected)};
    const std::array<std::uint16_t, 3U> envelopeMaximums{2000U, 1000U, 4000U};
    const std::array<std::uint16_t, 3U> mixerValues{
        model.volumePermille(selected),
        static_cast<std::uint16_t>(pan + 100),
        static_cast<std::uint16_t>(pitch + 24)};
    const std::array<std::uint16_t, 3U> mixerMaximums{1000U, 200U, 48U};
    for (std::size_t parameter = 0U; parameter < 3U; ++parameter) {
        const int baseX = cell(6 + static_cast<int>(parameter) * 35);
        setColor(31U, 34U, 39U);
        fillRect(baseX, cell(83), cell(33), cell(4));
        setColor(48U, 52U, 58U);
        fillRect(kEnvelopeDownRects[parameter].x, kEnvelopeDownRects[parameter].y,
                 kEnvelopeDownRects[parameter].width, kEnvelopeDownRects[parameter].height);
        fillRect(kEnvelopeUpRects[parameter].x, kEnvelopeUpRects[parameter].y,
                 kEnvelopeUpRects[parameter].width, kEnvelopeUpRects[parameter].height);
        setColor(235U, 236U, 232U);
        drawText("-", kEnvelopeDownRects[parameter].x + cell(1), cell(84), 2);
        drawText("+", kEnvelopeUpRects[parameter].x + cell(1), cell(84), 2);
        if (parameter == (model.showMixerPage() ? model.selectedMixerParameter()
                    : model.selectedEnvelopeParameter())) {
            setColor(244U, 130U, 64U);
            outlineRect(baseX + cell(5), cell(83), cell(23), cell(4));
        }
        setColor(235U, 236U, 232U);
        drawText(model.showMixerPage() ? mixerTexts[parameter] : envelopeTexts[parameter],
                 baseX + cell(6), cell(84), 2);
        setColor(236U, 103U, 43U);
        fillRect(baseX + cell(6), cell(86),
            static_cast<int>(cell(21) * (model.showMixerPage()
                ? mixerValues[parameter] : envelopeValues[parameter])
                / (model.showMixerPage()
                    ? mixerMaximums[parameter] : envelopeMaximums[parameter])), 2);
    }

    setColor(31U, 34U, 39U);
    fillRect(cell(6), cell(88), cell(108), cell(6));
    setColor(150U, 156U, 163U);
    drawText("MIDI", cell(8), cell(89), 2);
    drawText("VEL", cell(22), cell(89), 2);
    drawText("VOCES", cell(40), cell(89), 2);
    drawText("XRUNS", cell(67), cell(89), 2);
    setColor(runtime.midiConnected ? 93U : 228U,
             runtime.midiConnected ? 220U : 82U,
             runtime.midiConnected ? 142U : 70U);
    drawText(runtime.midiConnected ? "SI" : "NO", cell(8), cell(91), 2);
    setColor(235U, 236U, 232U);
    drawText(std::to_string(runtime.lastMidiVelocity), cell(22), cell(91), 2);
    drawText(std::to_string(runtime.activeVoices) + "/16", cell(40), cell(91), 2);
    setColor(runtime.xruns == 0U ? 93U : 228U,
             runtime.xruns == 0U ? 220U : 82U,
             runtime.xruns == 0U ? 142U : 70U);
    drawText(std::to_string(runtime.xruns), cell(67), cell(91), 2);
    setColor(120U, 126U, 132U);
    drawText("F1 AYUDA", cell(92), cell(89), 2);
    drawText("ESC SALIR", cell(92), cell(91), 2);

    if (showHelp_) {
        setColor(24U, 27U, 31U);
        fillRect(cell(20), cell(13), cell(80), cell(66));
        setColor(244U, 130U, 64U);
        outlineRect(cell(20), cell(13), cell(80), cell(66));
        drawText("OGRO GROOVEBOX / TECLADO", cell(23), cell(16), 2);
        setColor(235U, 236U, 232U);
        const std::array<std::string, 17U> lines{
            "PADS 1234 QWER ASDF ZXCV",
            "TAB EDITAR PASOS / FLECHAS PASO",
            "ARRIBA ABAJO SELECCIONAR PAD",
            "ESPACIO PLAY  T STOP  P PANIC",
            "MENOS MAS CAMBIAR BPM",
            "BACKSPACE LIMPIAR PASO O PAD",
            "SHIFT DELETE VACIAR PAD",
            "O CARGAR  M MODO  I START  K END",
            "F8 F9 F10 ZOOM",
            "F2 COPIAR  F3 PEGAR  F4 CROP",
            "F5 REC  F6 FUENTE  F12 MONITOR",
            "COMA/PUNTO GANANCIA DE ENTRADA",
            "PAD VACIO INICIA Y DETIENE REC",
            "F7 CAMBIA ENV / MIX DEL PAD",
            "F11 PARAM  PGUP PGDN AJUSTAR",
            "SHIFT PGUP PGDN AJUSTE GRANDE",
            "F1 CERRAR AYUDA  ESC SALIR"};
        for (std::size_t row = 0U; row < lines.size(); ++row) {
            drawText(lines[row], cell(23), cell(20 + static_cast<int>(row) * 3), 2);
        }
    }

    SDL_RenderPresent(renderer_);
}

} // namespace groovebox::ui
