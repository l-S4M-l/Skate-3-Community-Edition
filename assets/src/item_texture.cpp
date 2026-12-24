// SPDX-License-Identifier: GPL-3.0-only
#include "skate3/assets/item_texture.hpp"
#include "skate3/assets/cas_parts.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdio>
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
using P2 = std::array<float, 2>;
float cross(P2 a, P2 b) { return a[0] * b[1] - a[1] * b[0]; }
P2 minus(P2 a, P2 b) { return {a[0] - b[0], a[1] - b[1]}; }
} // namespace

ItemTexturePlacement checked_item_texture_placement(ItemTexturePlacement p) {
    for (std::size_t k = 0; k < 4; ++k) if (!std::isfinite(p[k])) p[k] = item_texture_start[k];
    return {std::remainder(p[0], 6.2831853f), std::clamp(p[1], .02f, 50.f), std::clamp(p[2], -50.f, 50.f), std::clamp(p[3], -50.f, 50.f)};
}
std::string item_texture_placement_text(const ItemTexturePlacement& p) {
    char text[96];
    std::snprintf(text, sizeof text, "%.4f,%.4f,%.4f,%.4f", p[0], p[1], p[2], p[3]);
    return text;
}
std::optional<ItemTexturePlacement> parse_item_texture_placement(std::string_view text) {
    ItemTexturePlacement p{};
    const char *at = text.data(), *end = at + text.size();
    for (std::size_t k = 0; k < 4; ++k) {
        if (k && (at == end || *at++ != ',')) return std::nullopt;
        const auto r = std::from_chars(at, end, p[k]);
        if (r.ec != std::errc{}) return std::nullopt;
        at = r.ptr;
    }
    return at == end ? std::optional(checked_item_texture_placement(p)) : std::nullopt;
}
std::vector<ItemTexture> parse_item_textures(std::string_view text) {
    std::vector<ItemTexture> out;
    while (!text.empty()) {
        const auto end = text.find('|');
        const auto entry = text.substr(0, end);
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        const auto equals = entry.find('='), colon = entry.find(':');
        if (equals == std::string_view::npos || colon >= equals) continue;
        const auto model = entry.substr(0, colon), rest = entry.substr(colon + 1, equals - colon - 1), picture = entry.substr(equals + 1);
        const auto material = rest.substr(0, rest.find(':'));
        const bool placed = material.size() < rest.size();
        const auto placement = placed ? parse_item_texture_placement(rest.substr(material.size() + 1)) : std::nullopt;
        if (hex_text(model) && hex_text(material) && (placement || !placed) && picture.starts_with(local_cas_graphic_prefix) && is_local_cas_graphic(picture))
            out.push_back({std::string(model), std::string(material), std::string(picture), placement});
    }
    return out;
}
std::string item_textures_text(const std::vector<ItemTexture>& list) {
    std::string out;
    for (std::size_t i = list.size() > item_textures_kept ? list.size() - item_textures_kept : 0; i < list.size(); ++i)
        out += (out.empty() ? "" : "|") + list[i].model + ':' + list[i].material + (list[i].placement ? ':' + item_texture_placement_text(*list[i].placement) : "") + '=' + list[i].picture;
    return out;
}

SkateTexture paint_item_texture(const SkateTexture& map, const SkateTexture& sheet, std::uint32_t width, std::uint32_t height,
                                const std::optional<std::array<float, 3>>& dye, bool whole, std::uint32_t side) {
    if (!usable(map)) return map;
    const bool art = usable(sheet) && sheet.width > 4 && sheet.height > 4 && width && height;
    Box picture{};
    SkateTexture out;
    out.name = map.name;
    out.colour_space = map.colour_space;
    out.width = std::max(map.width, side), out.height = std::max(map.height, side);
    if (art) { // where the picture lies in its sheet (decode_graphic, fit_rgba and VideoReader::pixels fit it so); the map takes its detail
        const double fit = std::min(double(sheet.width - 4) / width, double(sheet.height - 4) / height);
        picture.w = std::clamp(static_cast<std::uint32_t>(width * fit + .5), 1u, sheet.width - 4);
        picture.h = std::clamp(static_cast<std::uint32_t>(height * fit + .5), 1u, sheet.height - 4);
        picture.x = (sheet.width - picture.w) / 2, picture.y = (sheet.height - picture.h) / 2;
        out.width = std::max(out.width, std::min(sheet.width, std::bit_ceil(std::min(width, 4096u))));
        out.height = std::max(out.height, std::min(sheet.height, std::bit_ceil(std::min(height, 4096u))));
    }
    out.rgba.resize(std::size_t(out.width) * out.height * 4);
    // the programs square the map before i_modulateColor1 (over 1 for the bright presets: a white tee); the whole-item tint multiplies it as it is
    Pixel tint{1.f, 1.f, 1.f, 1.f};
    if (dye) for (std::size_t c = 0; c < 3; ++c) tint[c] = whole ? std::clamp((*dye)[c], 0.f, 1.f) : std::sqrt(std::max((*dye)[c], 0.f));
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

ItemTextureFrame item_texture_frame(const CasPartGeometry& part) {
    struct Face { std::array<P2, 3> at, uv; float area, depth; P2 middle; };
    const auto& m = part.model;
    const bool board = part.slot.starts_with("Skate"), pair = part.slot == "Pants" || part.slot == "Leg" || part.slot == "Feet" || part.slot == "Sock";
    const auto seen = [&](const SkateVertex& v) -> P2 { return {v.position[0], board ? v.position[2] : v.position[1]}; };
    const auto depth = [&](const SkateVertex& v) { return board ? -v.position[1] : v.position[2]; }; // towards who looks at it
    P2 lo{INFINITY, INFINITY}, hi{-INFINITY, -INFINITY};
    std::vector<Face> faces;
    for (std::size_t i = 0; i + 2 < m.indices.size(); i += 3) {
        Face f{};
        for (std::size_t k = 0; k < 3; ++k) {
            if (m.indices[i + k] >= m.vertices.size()) return {};
            const auto& v = m.vertices[m.indices[i + k]];
            f.at[k] = seen(v), f.uv[k] = {v.uv[0], v.uv[1]}, f.depth += depth(v) / 3.f;
            for (std::size_t c = 0; c < 2; ++c) lo[c] = std::min(lo[c], f.at[k][c]), hi[c] = std::max(hi[c], f.at[k][c]), f.middle[c] += f.at[k][c] / 3.f;
        }
        f.area = cross(minus(f.at[1], f.at[0]), minus(f.at[2], f.at[0]));
        if (std::abs(f.area) > 1e-10f) faces.push_back(f);
    }
    if (faces.empty()) return {};
    // the middle of what is seen: of one leg or shoe of a pair, a top's a little over its middle (the chest), a hair's over the face (its middle
    // is the face: through it, the back of the hair)
    const float wide = (hi[0] - lo[0]) * (pair ? .5f : 1.f), high = hi[1] - lo[1], unit = .5f * std::min(wide, high);
    const P2 aim{pair ? hi[0] - .5f * wide : lo[0] + .5f * wide, lo[1] + (part.slot == "OuterTorso" ? .6f : part.slot == "Hair" ? .8f : .5f) * high};
    const Face* front = nullptr; // the nearest face to who looks there; none there: the closest one beside it
    float best = -INFINITY;
    P2 at{};
    for (const auto& f : faces) {
        const float b = cross(minus(aim, f.at[0]), minus(f.at[2], f.at[0])) / f.area, c = cross(minus(f.at[1], f.at[0]), minus(aim, f.at[0])) / f.area;
        const bool on = b >= 0.f && c >= 0.f && b + c <= 1.f;
        const float score = on ? 1e3f + f.depth : f.depth - 10.f * std::hypot(f.middle[0] - aim[0], f.middle[1] - aim[1]);
        if (score <= best) continue;
        best = score, front = &f;
        for (std::size_t k = 0; k < 2; ++k)
            at[k] = on ? f.uv[0][k] + b * (f.uv[1][k] - f.uv[0][k]) + c * (f.uv[2][k] - f.uv[0][k]) : (f.uv[0][k] + f.uv[1][k] + f.uv[2][k]) / 3.f;
    }
    // the map's steps there: the mean over the faces round it that look the same way and lie on the same stretch of the map
    std::array<float, 4> sum{};
    float weight = 0.f;
    const auto steps = [](const Face& f) -> std::array<float, 4> { // du, dv to the right, then up
        const auto e = minus(f.at[1], f.at[0]), g = minus(f.at[2], f.at[0]), a = minus(f.uv[1], f.uv[0]), b = minus(f.uv[2], f.uv[0]);
        return {(a[0] * g[1] - b[0] * e[1]) / f.area, (a[1] * g[1] - b[1] * e[1]) / f.area, (b[0] * e[0] - a[0] * g[0]) / f.area, (b[1] * e[0] - a[1] * g[0]) / f.area};
    };
    const auto turned = [](const std::array<float, 4>& s) { return s[0] * s[3] - s[1] * s[2]; };
    const float way = turned(steps(*front));
    for (const auto& f : faces) {
        if ((f.area > 0.f) != (front->area > 0.f) || std::hypot(f.middle[0] - front->middle[0], f.middle[1] - front->middle[1]) > .5f * unit ||
            std::abs(f.depth - front->depth) > .5f * unit || std::hypot(f.uv[0][0] - at[0], f.uv[0][1] - at[1]) > .25f) continue;
        const auto s = steps(f);
        if (turned(s) * way <= 0.f) continue;
        for (std::size_t k = 0; k < 4; ++k) sum[k] += s[k] * std::abs(f.area);
        weight += std::abs(f.area);
    }
    ItemTextureFrame out;
    for (auto& v : sum) v = weight > 0.f ? v / weight * unit : 0.f;
    if (!(std::abs(turned(sum)) > 1e-7f) || !std::isfinite(turned(sum))) return out;
    out.at = {at[0] - std::floor(at[0]), at[1] - std::floor(at[1])};
    out.step = sum;
    return out;
}

SkateTexture place_item_texture(SkateTexture base, const std::vector<SkateTexture>& picture, const ItemTexturePlacement& placement, const ItemTextureFrame& frame) {
    if (!usable(base) || picture.empty()) return base;
    const auto [turn, size, right, up] = checked_item_texture_placement(placement);
    const float w = float(base.width), h = float(base.height), shape = float(picture[0].width) / float(picture[0].height);
    const float pw = size * std::min(1.f, shape), ph = size * std::min(1.f, 1.f / shape), cs = std::cos(turn), sn = std::sin(turn);
    const auto& s = frame.step;
    const float det = s[0] * s[3] - s[1] * s[2];
    if (!(std::abs(det) > 0.f)) return base;
    P2 lo{w, h}, hi{0.f, 0.f}; // the texels its corners span
    for (int k = 0; k < 4; ++k) {
        const float lx = (k & 1 ? .5f : -.5f) * pw, ly = (k & 2 ? .5f : -.5f) * ph, x = right + cs * lx - sn * ly, y = up + sn * lx + cs * ly;
        const P2 at{(frame.at[0] + x * s[0] + y * s[2]) * w, (frame.at[1] + x * s[1] + y * s[3]) * h};
        for (std::size_t c = 0; c < 2; ++c) lo[c] = std::min(lo[c], at[c]), hi[c] = std::max(hi[c], at[c]);
    }
    const auto x0 = std::uint32_t(std::clamp(lo[0], 0.f, w)), y0 = std::uint32_t(std::clamp(lo[1], 0.f, h));
    const auto x1 = std::uint32_t(std::clamp(hi[0] + 1.f, 0.f, w)), y1 = std::uint32_t(std::clamp(hi[1] + 1.f, 0.f, h));
    if (x0 >= x1 || y0 >= y1) return base;
    const SkateTexture* art = &picture.back(); // the level whose texels are about the map's
    const float across = std::hypot(s[0] * w, s[1] * h) * pw, down = std::hypot(s[2] * w, s[3] * h) * ph;
    for (const auto& level : picture)
        if (float(level.width) <= 1.5f * across && float(level.height) <= 1.5f * down) { art = &level; break; }
    const Box all{0, 0, art->width, art->height};
    std::vector<std::uint32_t> rows(y1 - y0);
    std::iota(rows.begin(), rows.end(), y0);
    std::for_each(std::execution::par, rows.begin(), rows.end(), [&](std::uint32_t y) { // (the Adjust screen paints as the stick moves)
        for (std::uint32_t x = x0; x < x1; ++x) {
            const float du = (float(x) + .5f) / w - frame.at[0], dv = (float(y) + .5f) / h - frame.at[1];
            const float rx = (du * s[3] - dv * s[2]) / det - right, ry = (dv * s[0] - du * s[1]) / det - up;
            const float u = (cs * rx + sn * ry) / pw + .5f, v = .5f - (cs * ry - sn * rx) / ph;
            if (!(u >= 0.f && u < 1.f && v >= 0.f && v < 1.f)) continue;
            const auto over = fetch(*art, all, u, v, false); // (premultiplied)
            auto* px = &base.rgba[(std::size_t(y) * base.width + x) * 4];
            for (std::size_t c = 0; c < 3; ++c) px[c] = static_cast<std::uint8_t>(std::clamp(float(px[c]) * (1.f - over[3] / 255.f) + over[c] + .5f, 0.f, 255.f));
        }
    });
    return base;
}

} // namespace skate3::assets
