#pragma once
// ==== hdr ==== HDR10 output (research/HDR_OUTPUT.md): the settings, what Windows says about the window's screen, and the levels drawn with.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace skate3::render {

enum class HdrMode : std::uint8_t { off, on, automatic }; // automatic: while Windows' HDR is on for the window's screen
struct HdrSettings {
    HdrMode mode = HdrMode::off;
    float white = 0.f; // nits of the picture's white; 0 = Windows' own SDR brightness
    float peak = 0.f;  // nits of the brightest highlight; 0 = Windows' (the player's HDR calibration, else the screen's own)
    float hud = 100.f; // the HUD's and menus' white, percent of the picture's
    bool operator==(const HdrSettings&) const = default;
};
struct ScreenHdr { // the screen the window is on, as Windows reports it (zeros: it could not say)
    bool enabled = false;
    float sdr_white = 0.f, peak = 0.f; // nits
};
struct HdrLevels {
    float white = 200.f, peak = 1000.f; // nits
    float hud = 1.f;                    // what an encoded HUD colour is multiplied by
};
struct HdrState { // for the menu
    bool on = false;
    ScreenHdr screen;
    HdrLevels levels;
};

inline constexpr float hdr_white_min = 80.f, hdr_white_max = 500.f, hdr_peak_min = 200.f, hdr_peak_max = 4000.f, hdr_hud_min = 25.f;

inline HdrLevels hdr_levels(const HdrSettings& s, const ScreenHdr& screen) {
    HdrLevels l;
    // The player's own Windows HDR Calibration, else the screen's number (Windows reports the one it has). It may be far above what the screen
    // is built for: a screen that eases highlights in by itself keeps the test pattern visible up there (the user's: 5300, a 400 nits screen).
    l.peak = s.peak > 0.f ? std::clamp(s.peak, hdr_peak_min, hdr_peak_max) : screen.peak >= hdr_peak_min && screen.peak <= 10000.f ? screen.peak : 1000.f;
    // Windows' white, as an SDR game has it on that screen, but never without room for a highlight above it.
    l.white = s.white > 0.f ? std::clamp(s.white, hdr_white_min, hdr_white_max)
                            : std::clamp(screen.sdr_white > 0.f ? screen.sdr_white : 200.f, hdr_white_min, std::clamp(l.peak * .5f, hdr_white_min, hdr_white_max));
    l.white = std::min(l.white, l.peak);
    l.hud = std::pow(std::clamp(s.hud, hdr_hud_min, 100.f) / 100.f, 1.f / 2.2f);
    return l;
}
inline bool hdr_wanted(HdrMode mode, const ScreenHdr& screen) { return mode == HdrMode::on || (mode == HdrMode::automatic && screen.enabled); }

// The surface's HDR10 format among `count` (format, colour space) pairs, or -1: 10 bits a colour with the ST 2084 colour space. Plain
// numbers (Vulkan's), so the choice is tested without a card.
template <class SurfaceFormat>
int hdr10_format(const SurfaceFormat* formats, std::size_t count) {
    constexpr int a2r10g10b10 = 58, a2b10g10r10 = 64, hdr10_st2084 = 1000104008;
    for (std::size_t i = 0; i < count; ++i)
        if (static_cast<int>(formats[i].colorSpace) == hdr10_st2084 &&
            (static_cast<int>(formats[i].format) == a2b10g10r10 || static_cast<int>(formats[i].format) == a2r10g10b10)) return static_cast<int>(i);
    return -1;
}

// Windows' word on the window's screen. Asks the display driver: not every frame.
ScreenHdr query_screen_hdr(void* hwnd);
// True when that answer may have changed: the window is on another screen, the screens or their HDR changed, or the player came back to the
// window (Windows' SDR brightness slider sends nothing). Cheap; looks at most four times a second.
class ScreenWatch {
public:
    ScreenWatch() = default;
    ScreenWatch(const ScreenWatch&) = delete;
    ScreenWatch& operator=(const ScreenWatch&) = delete;
    ~ScreenWatch();
    bool changed(void* hwnd);
private:
    void* factory_ = nullptr; // IDXGIFactory1
    void* monitor_ = nullptr;
    bool focused_ = false;
    long long looked_ = 0;
};

} // namespace skate3::render
