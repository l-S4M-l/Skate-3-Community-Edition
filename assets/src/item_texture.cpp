// SPDX-License-Identifier: GPL-3.0-only
#include "skate3/assets/item_texture.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <execution>
#include <numeric>

namespace skate3::assets {
namespace {
bool hex_text(std::string_view t) {
    return !t.empty() && t.size() <= 18 && t.find_first_not_of("0123456789abcdefABCDEFx") == std::string_view::npos;
}
bool usable(const SkateTexture& t) { return t.width && t.height && t.rgba.size() >= std::size_t(t.width) * t.height * 4; }
using Pixel = std::array<float, 4>;
struct Box { std::uint32_t x, y, w, h; };
// Bilinear at x / y (0..1 across the box), edges clamped to the box; by_alpha: a clear texel gives no colour
Pixel fetch(const SkateTexture& t, const Box& b, float x, float y, bool by_alpha) {
    x = std::clamp(x * float(b.w) - .5f, 0.f, float(b.w - 1)), y = std::clamp(y * float(b.h) - .5f, 0.f, float(b.h - 1));
    const auto x0 = static_cast<std::uint32_t>(x), y0 = static_cast<std::uint32_t>(y);
    const float tx = x - float(x0), ty = y - float(y0);
    Pixel out{};
    float seen = 0.f;
    for (std::uint32_t k = 0; k < 4; ++k) {
        const auto sx = b.x + std::min(x0 + (k & 1), b.w - 1), sy = b.y + std::min(y0 + (k >> 1), b.h - 1);
        const auto* p = &t.rgba[(std::size_t(sy) * t.width + sx) * 4];
        const float at = (k & 1 ? tx : 1.f - tx) * (k >> 1 ? ty : 1.f - ty), colour = by_alpha ? at * float(p[3]) : at;
        for (std::size_t c = 0; c < 3; ++c) out[c] += float(p[c]) * colour;
        out[3] += float(p[3]) * at;
        seen += colour;
    }
    if (seen > 0.f) for (std::size_t c = 0; c < 3; ++c) out[c] /= seen;
    return out;
}
} // namespace

std::vector<ItemTexture> parse_item_textures(std::string_view text) {
    std::vector<ItemTexture> out;
    while (!text.empty()) {
        const auto end = text.find('|');
        const auto entry = text.substr(0, end);
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        const auto equals = entry.find('='), colon = entry.find(':');
        if (equals == std::string_view::npos || colon >= equals) continue;
        const auto model = entry.substr(0, colon), material = entry.substr(colon + 1, equals - colon - 1), picture = entry.substr(equals + 1);
        if (hex_text(model) && hex_text(material) && picture.starts_with(local_cas_graphic_prefix) && is_local_cas_graphic(picture))
            out.push_back({std::string(model), std::string(material), std::string(picture)});
    }
    return out;
}
std::string item_textures_text(const std::vector<ItemTexture>& list) {
    std::string out;
    for (std::size_t i = list.size() > item_textures_kept ? list.size() - item_textures_kept : 0; i < list.size(); ++i)
        out += (out.empty() ? "" : "|") + list[i].model + ':' + list[i].material + '=' + list[i].picture;
    return out;
}

SkateTexture paint_item_texture(const SkateTexture& map, const SkateTexture& sheet, std::uint32_t width, std::uint32_t height,
                                const std::optional<std::array<float, 3>>& dye, bool whole) {
    if (!usable(map)) return map;
    const bool art = usable(sheet) && sheet.width > 4 && sheet.height > 4 && width && height;
    Box picture{};
    SkateTexture out;
    out.name = map.name;
    out.colour_space = map.colour_space;
    out.width = map.width, out.height = map.height;
    if (art) { // where the picture lies in its sheet (decode_graphic, fit_rgba and VideoReader::pixels fit it so); the map takes its detail
        const double fit = std::min(double(sheet.width - 4) / width, double(sheet.height - 4) / height);
        picture.w = std::clamp(static_cast<std::uint32_t>(width * fit + .5), 1u, sheet.width - 4);
        picture.h = std::clamp(static_cast<std::uint32_t>(height * fit + .5), 1u, sheet.height - 4);
        picture.x = (sheet.width - picture.w) / 2, picture.y = (sheet.height - picture.h) / 2;
        out.width = std::max(out.width, std::min(sheet.width, std::bit_ceil(std::min(width, 4096u))));
        out.height = std::max(out.height, std::min(sheet.height, std::bit_ceil(std::min(height, 4096u))));
    }
    out.rgba.resize(std::size_t(out.width) * out.height * 4);
    // the programs square the map before i_modulateColor1; the whole-item tint multiplies it as it is
    Pixel tint{1.f, 1.f, 1.f, 1.f};
    if (dye) for (std::size_t c = 0; c < 3; ++c) tint[c] = whole ? std::clamp((*dye)[c], 0.f, 1.f) : std::sqrt(std::clamp((*dye)[c], 0.f, 1.f));
    const Box all{0, 0, map.width, map.height};
    std::vector<std::uint32_t> rows(out.height);
    std::iota(rows.begin(), rows.end(), 0u);
    std::for_each(std::execution::par, rows.begin(), rows.end(), [&](std::uint32_t y) { // (a moving picture paints every frame)
        const float v = (float(y) + .5f) / float(out.height);
        for (std::uint32_t x = 0; x < out.width; ++x) {
            const float u = (float(x) + .5f) / float(out.width);
            const auto under = fetch(map, all, u, v, false);
            const auto over = art ? fetch(sheet, picture, u, v, true) : Pixel{};
            const float cover = over[3] / 255.f;
            auto* px = &out.rgba[(std::size_t(y) * out.width + x) * 4];
            for (std::size_t c = 0; c < 3; ++c)
                px[c] = static_cast<std::uint8_t>(std::clamp(under[c] * tint[c] * (1.f - cover) + over[c] * cover + .5f, 0.f, 255.f));
            px[3] = static_cast<std::uint8_t>(under[3] + .5f);
        }
    });
    return out;
}

} // namespace skate3::assets
