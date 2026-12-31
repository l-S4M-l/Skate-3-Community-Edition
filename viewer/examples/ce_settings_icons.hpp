#pragma once
// ==== settings tabs ==== HOST: the icons of the settings menu in the pause menu's movie (settings_tabs.hpp): a tile for each row, a symbol for each
// tab. Each symbol is a test of a point in a 32 x 32 square, y down.

#include "ce_mods_icon.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>

namespace skate3::viewer::host::ce_settings_icons {

inline bool box(float x, float y, float x0, float y0, float x1, float y1) { return x >= x0 && x < x1 && y >= y0 && y < y1; }
inline bool frame(float x, float y, float x0, float y0, float x1, float y1, float t) { return box(x, y, x0, y0, x1, y1) && !box(x, y, x0 + t, y0 + t, x1 - t, y1 - t); }
inline bool disc(float x, float y, float cx, float cy, float r) { return std::hypot(x - cx, y - cy) < r; }
inline bool line(float x, float y, float ax, float ay, float bx, float by, float half) {
    const float dx = bx - ax, dy = by - ay, t = std::clamp(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0.f, 1.f);
    return std::hypot(x - ax - t * dx, y - ay - t * dy) < half;
}
inline bool shape(float x, float y, std::initializer_list<std::array<float, 2>> points) { // even-odd
    bool in = false;
    const auto* p = points.begin();
    for (std::size_t i = 0, j = points.size() - 1; i < points.size(); j = i++)
        if ((p[i][1] > y) != (p[j][1] > y) && x < (p[j][0] - p[i][0]) * (y - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0]) in = !in;
    return in;
}
inline bool rays(float x, float y, float from, float to, float half) {
    for (int k = 0; k < 8; ++k) {
        const float a = .785398163f * static_cast<float>(k), c = std::cos(a), s = std::sin(a);
        if (line(x, y, 16.f + from * c, 16.f + from * s, 16.f + to * c, 16.f + to * s, half)) return true;
    }
    return false;
}

struct Icon { const char* name; bool (*in)(float x, float y); };
inline constexpr std::uint32_t size = ce_mods_icon::size;
inline constexpr std::array<Icon, 22> icons{{
    {"display", [](float x, float y) { return frame(x, y, 2, 5, 30, 23, 3) || box(x, y, 13, 23, 19, 26) || box(x, y, 9, 25.5f, 23, 28); }},
    {"graphics", [](float x, float y) { return frame(x, y, 2, 5, 30, 27, 2.8f) || disc(x, y, 22, 12, 2.4f) || shape(x, y, {{5, 25}, {12, 13}, {17, 20}, {20, 17}, {27, 25}}); }},
    {"rate", [](float x, float y) { const float r = std::hypot(x - 16, y - 19); return (r < 14 && r > 10.6f && y < 25) || line(x, y, 16, 19, 21.5f, 11.5f, 1.5f) || r < 3; }},
    {"hdr", [](float x, float y) { return disc(x, y, 16, 16, 6.3f) || rays(x, y, 9.8f, 13, 1.5f); }},
    {"fullscreen", [](float x, float y) { return frame(x, y, 3, 5, 29, 27, 3.4f) && !box(x, y, 12, 0, 20, 32) && !box(x, y, 0, 13, 32, 19); }},
    {"resolution", [](float x, float y) { return frame(x, y, 2, 5, 30, 27, 2.8f) || box(x, y, 7, 14, 17, 22.2f); }},
    {"scale", [](float x, float y) { return box(x, y, 4, 19, 13, 28) || line(x, y, 15, 17, 23, 9, 1.7f) || shape(x, y, {{28, 4}, {28, 14.5f}, {17.5f, 4}}); }},
    {"fov", [](float x, float y) { return disc(x, y, 16, 27, 17.5f) && disc(x, y, 16, 5, 17.5f) && (!disc(x, y, 16, 16, 5) || disc(x, y, 16, 16, 2.6f)); }},
    {"brightness", [](float x, float y) { return disc(x, y, 16, 16, 12.5f) && (x < 16 || !disc(x, y, 16, 16, 9.4f)); }},
    {"performance", [](float x, float y) { return shape(x, y, {{19.5f, 2}, {6, 18}, {14, 18}, {12, 30}, {26, 13}, {17.5f, 13}}); }},
    {"aa", [](float x, float y) { return x >= 4 && x < 28 && y < 28 && y >= 22 - 6 * std::floor((x - 4) / 6); }},
    {"grade", [](float x, float y) { return (disc(x, y, 16, 20, 8.8f) || shape(x, y, {{16, 2.5f}, {8.2f, 16}, {23.8f, 16}})) && !(x > 16 && disc(x, y, 16, 20, 5.6f)); }},
    {"effects", [](float x, float y) {
         return shape(x, y, {{12.5f, 7.5f}, {15, 16}, {23.5f, 18.5f}, {15, 21}, {12.5f, 29.5f}, {10, 21}, {1.5f, 18.5f}, {10, 16}})
             || shape(x, y, {{24.5f, 2}, {25.9f, 6.6f}, {30.5f, 8}, {25.9f, 9.4f}, {24.5f, 14}, {23.1f, 9.4f}, {18.5f, 8}, {23.1f, 6.6f}}); }},
    {"motion", [](float x, float y) { return disc(x, y, 22, 16, 7.5f) || box(x, y, 6, 9, 14, 11.8f) || box(x, y, 1.5f, 14.6f, 12, 17.4f) || box(x, y, 6, 20.2f, 14, 23); }}, // ==== motion blur ====
    {"vulkan", [](float x, float y) {
         if (frame(x, y, 7.5f, 7.5f, 24.5f, 24.5f, 3) || box(x, y, 13, 13, 19, 19)) return true;
         const auto pin = [](float a) { return std::abs(a - 11) < 1.4f || std::abs(a - 16) < 1.4f || std::abs(a - 21) < 1.4f; };
         return (pin(x) && ((y >= 3 && y < 7.5f) || (y >= 24.5f && y < 29))) || (pin(y) && ((x >= 3 && x < 7.5f) || (x >= 24.5f && x < 29))); }},
    {"vsync", [](float x, float y) {
         const float r = std::hypot(x - 16, y - 16);
         return (r < 12 && r > 8.6f && !box(x, y, 19, 9, 32, 16) && !box(x, y, 0, 16, 13, 23)) || shape(x, y, {{20.5f, 15.5f}, {31.5f, 15.5f}, {26, 8.5f}})
             || shape(x, y, {{.5f, 16.5f}, {11.5f, 16.5f}, {6, 23.5f}}); }},
    {"counter", [](float x, float y) { // "60"
         return (frame(x, y, 4, 8, 14.5f, 24, 2.8f) && !box(x, y, 11, 10.8f, 15, 14.6f)) || box(x, y, 6, 14.6f, 12, 17.4f) || frame(x, y, 17.5f, 8, 28, 24, 2.8f); }},
    {"background", [](float x, float y) { return box(x, y, 3, 12, 21, 27) ? !box(x, y, 5.6f, 17, 18.4f, 24.4f) : frame(x, y, 10, 5, 29, 20, 2.6f) && !box(x, y, 0, 10, 23, 32); }},
    {"gpu", [](float x, float y) {
         const float r = std::hypot(x - 17.5f, y - 15);
         return box(x, y, 2, 5, 4.6f, 28) || (box(x, y, 6, 7, 30, 23) && !(r < 6.4f && r > 2.4f)) || box(x, y, 9, 24.5f, 20, 27.5f); }},
    {"white", [](float x, float y) { return disc(x, y, 16, 12, 8.8f) || box(x, y, 12, 18, 20, 22.5f) || box(x, y, 12.5f, 24, 19.5f, 28); }},
    {"peak", [](float x, float y) { return box(x, y, 5, 4, 27, 7.2f) || shape(x, y, {{16, 9.5f}, {7.5f, 19}, {24.5f, 19}}) || box(x, y, 13.4f, 19, 18.6f, 28); }},
    {"hud", [](float x, float y) { return frame(x, y, 2, 5, 30, 27, 2.6f) || box(x, y, 6.6f, 9.6f, 14, 12.4f) || box(x, y, 19, 19.6f, 25.4f, 22.4f); }},
}};

// How much of a pixel the symbol covers, 0..1 (4 x 4 samples), drawn `part` of the picture wide.
inline float cover(const Icon& icon, std::uint32_t x, std::uint32_t y, float part) {
    constexpr int samples = 4;
    int hit = 0;
    for (int k = 0; k < samples * samples; ++k) {
        const float u = (static_cast<float>(x) + (static_cast<float>(k % samples) + .5f) / samples) / size, v = (static_cast<float>(y) + (static_cast<float>(k / samples) + .5f) / samples) / size;
        const float sx = (u - .5f) / part * 32.f + 16.f, sy = (v - .5f) / part * 32.f + 16.f;
        hit += sx > 0.f && sx < 32.f && sy > 0.f && sy < 32.f && icon.in(sx, sy);
    }
    return static_cast<float>(hit) / (samples * samples);
}
// ==== worn icons ==== (user 2026-12-25: "make the icons look more like the original menu because they have a worn look to the edges") HOST: the pause
// menu's own pictures are printed on scuffed card. Smooth noise, 0..1, the same on every start: `cells` bumps across the picture.
inline float noise(float u, float v, float cells, std::uint32_t seed) {
    const auto at = [seed](int x, int y) {
        std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u + static_cast<std::uint32_t>(y) * 668265263u + seed * 2246822519u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return static_cast<float>((h ^ (h >> 16)) & 0xffffu) / 65535.f;
    };
    const float x = u * cells, y = v * cells, fx = x - std::floor(x), fy = y - std::floor(y), sx = fx * fx * (3.f - 2.f * fx), sy = fy * fy * (3.f - 2.f * fy);
    const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
    return std::lerp(std::lerp(at(ix, iy), at(ix + 1, iy), sx), std::lerp(at(ix, iy + 1), at(ix + 1, iy + 1), sx), sy);
}
inline std::uint32_t seed_of(const Icon& icon) { std::uint32_t h = 7; for (const char* c = icon.name; *c; ++c) h = h * 31u + static_cast<std::uint8_t>(*c); return h; }
// The symbol's cover with its print rubbed at the edges: eaten back where the noise is high, whole inside.
inline float worn_cover(const Icon& icon, std::uint32_t x, std::uint32_t y, float part, float wear) {
    const float whole = cover(icon, x, y, part);
    if (whole <= 0.f) return 0.f;
    float inside = whole;
    for (const auto& [dx, dy] : {std::pair{-2, 0}, {2, 0}, {0, -2}, {0, 2}}) {
        const int nx = std::clamp(static_cast<int>(x) + dx, 0, static_cast<int>(size) - 1), ny = std::clamp(static_cast<int>(y) + dy, 0, static_cast<int>(size) - 1);
        inside = std::min(inside, cover(icon, static_cast<std::uint32_t>(nx), static_cast<std::uint32_t>(ny), part));
    }
    const float u = static_cast<float>(x) / size, v = static_cast<float>(y) / size;
    const float rub = std::clamp((noise(u, v, 34.f, seed_of(icon)) - .55f) * 3.f, 0.f, 1.f) * wear;
    return whole * (1.f - rub * (1.f - inside));
}
// A row's tile: the dark card with the symbol cut out, so the row's own themed accent and glow show through (ce_mods_icon.hpp), in the slate of the
// pause menu's tiles with its grain, scuffed to the bare card along the top and the right corner as they are.
inline assets::SkateTexture tile(const Icon& icon) {
    assets::SkateTexture out{std::string("ce:settings-row-") + icon.name, size, size};
    out.rgba.resize(size * size * 4);
    for (std::uint32_t y = 0; y < size; ++y)
        for (std::uint32_t x = 0; x < size; ++x) {
            const auto at = (y * size + x) * 4;
            const float u = (static_cast<float>(x) + .5f) / size, v = (static_cast<float>(y) + .5f) / size;
            const float top = v - .082f, right = .918f - u, left = u - .082f, bottom = .918f - v; // from the tile's edges
            const float grain = (noise(u, v, 64.f, 1) - .5f) * 15.f + (noise(u, v, 11.f, 2) - .5f) * 13.f - 7.f * v;
            const float reach = .013f + .030f * std::clamp(1.f - std::hypot(top, right) / .20f, 0.f, 1.f);
            const float edge = std::min({top, right * (v < .5f ? 1.f : 2.2f), left * 3.f, bottom * 3.f});
            const float scuff = std::clamp((reach * (.25f + 1.5f * noise(u, v, 30.f, 3)) - edge) * 110.f, 0.f, 1.f) * std::clamp(noise(u, v, 9.f, 4) * 2.4f - .55f, 0.f, 1.f);
            const float chip = std::clamp((.008f * noise(u, v, 22.f, 5) - std::min({top, right, left, bottom}) + .001f) * 128.f, 0.f, 1.f);
            constexpr std::array<float, 3> slate{45.f, 61.f, 71.f}, card{150.f, 138.f, 122.f};
            for (std::size_t k = 0; k < 3; ++k) out.rgba[at + k] = static_cast<std::uint8_t>(std::lround(std::clamp(std::lerp(slate[k] + grain, card[k] + 2.f * grain, scuff), 0.f, 255.f)));
            out.rgba[at + 3] = static_cast<std::uint8_t>(std::lround(255.f * ce_mods_icon::tile_cover(x, y, .418f, .028f) * (1.f - chip) * (1.f - worn_cover(icon, x, y, .74f, .28f))));
        }
    return out;
}
// A tab's symbol on nothing, in the colours of the pause menu's own (its star, globe ...): the current one white in the middle and cyan at its ends,
// each with their hair cracks and rubbed edges.
inline assets::SkateTexture tab(const Icon& icon, bool selected) {
    assets::SkateTexture out{std::string(selected ? "ce:settings-tab-on-" : "ce:settings-tab-") + icon.name, size, size};
    out.rgba.resize(size * size * 4);
    const std::uint32_t seed = seed_of(icon);
    for (std::uint32_t y = 0; y < size; ++y)
        for (std::uint32_t x = 0; x < size; ++x) {
            const auto at = (y * size + x) * 4;
            const float u = static_cast<float>(x) / size, v = static_cast<float>(y) / size;
            const float t = std::clamp(std::hypot(u - .5f, v - .5f) * 2.1f - .15f, 0.f, 1.f), grain = (noise(u, v, 48.f, seed + 1) - .5f) * (selected ? 16.f : 20.f);
            // a crack: where slow noise crosses its middle, broken off by another
            const float line = std::abs(noise(u, v, 5.f, seed + 2) + .22f * noise(u, v, 21.f, seed + 3) - .61f);
            const float crack = std::clamp(1.f - line * 42.f, 0.f, 1.f) * std::clamp(noise(u, v, 3.5f, seed + 4) * 4.f - 1.9f, 0.f, 1.f);
            const std::array<float, 3> c = selected ? std::array<float, 3>{250.f - 122.f * t, 254.f - 38.f * t, 254.f - 26.f * t} : std::array<float, 3>{92.f, 111.f, 140.f};
            for (std::size_t k = 0; k < 3; ++k) out.rgba[at + k] = static_cast<std::uint8_t>(std::lround(std::clamp((c[k] + grain) * (1.f - .45f * crack), 0.f, 255.f)));
            out.rgba[at + 3] = static_cast<std::uint8_t>(std::lround(255.f * worn_cover(icon, x, y, .92f, .5f) * (1.f - .55f * crack)));
        }
    return out;
}

} // namespace skate3::viewer::host::ce_settings_icons
