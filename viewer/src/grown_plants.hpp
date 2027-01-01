// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== grown plants ==== HOST: the Plants pack's (render::HostPlants) grown trees, bushes, flowers and grass in place of a map's own.
//   <folder>/plants.bin   the plants : pictures, materials, one model a kind
//   <folder>/rules.txt    what grows on what, for every map; <folder>/<map>.txt what stands where on this one. One thing a line (# = a note):
//       ground PICTURE CLASS            what a picture of the map shows: lawn meadow soil mulch bed rock sand gravel (`worn` = a lawn material with a decal)
//       print PICTURE                   the game's flat printed flowers: taken out, and flowers of class `bed` grow there
//       strip PICTURE                   an old plant's picture: its triangles go, everywhere
//       keep MATERIAL                   but not those of this material (its own name): a felled trunk one can run into
//       hedge PICTURE R G B             a clipped hedge that keeps the game's own picture: plants NAME_tuft.. lie on it as leaves; its colour against theirs
//       plant MODEL X Y Z YAW SCALE     stands for good
//       flowers MODEL,MODEL.. X Z RADIUS COUNT SCALE   a patch of them on lawn or soil, thicker in its middle
//       avoid X0 Z0 X1 Z1 Y0 Y1         nothing of `flowers` and `cover` grows in this box
//       cover CLASS,CLASS.. MODEL,MODEL.. PER_M2 SCALE PATCHY PATCH_SIZE RANGE EDGE MIN_UP   grows wherever there is such ground (cover_field.hpp)
//       again MODEL,MODEL.. PER_M2 SCALE RANGE   other plants in the same drifts as the `cover` above: how those look from afar
// Nothing of the game is in the folder: ground, lawn colour and baked light are read from the loaded map. The map's collision is not touched.
// Trees, bushes and beds are there from the start; what `cover` grows is worked out in 12 m cells round the camera and forgotten behind it.
// How much grows and how far it is seen: `steps_of`, by the player's setting (HostPlants::greenery).
#include "cover_field.hpp"
#include "hedge_faces.hpp"
#include <skate3/assets/skate_map.hpp>
#include <skate3/io/long_path.hpp>
#include <skate3/render/host_sky.hpp>
#include <skate3/render/vk_renderer.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <execution>
#include <filesystem>
#include <functional>
#include <future>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace skate3::viewer::grown_plants {
inline std::string diffuse_name(const assets::SkateMap& map, const assets::SkateMaterial& m) { // a material's picture
    std::uint32_t t = m.textures[0];
    if (m.retail) if (const auto* b = m.retail->binding("diffuse"); b && b->texture) t = b->texture;
    return t && t <= map.textures.size() ? map.textures[t - 1].name : std::string();
}
enum : std::uint32_t { TREE, BUSH, SMALL, LAWN, TALL }; // (shaders/host_plant.glsl PLANT_*)
struct Model {
    float whole_to = 0.f, height = 0.f, wide = 0.f; // wide: the farthest vertex from the root's axis
    std::uint32_t kind = 0, first = 0, steps = 0, table = 0; // table: its pivots' first word in Plants::records
    std::uint32_t far_first = 0, far_count = 0, number = 0;  // its far version (NAME_far in the pack); its place in Plants::standing.models
    std::uint32_t tone = 0x00808080u;                        // of the light on it: r, g, b, 128 = all (list line `tone`)
    bool on_hedge = false, on_top = false, hangs = false;    // a patch of the leafy layer on the game's own hedges, not on the ground (NAME_tuft.. on a side, NAME_tuft.._top)
    bool desert = false;                                     // a cactus and the like: moves as a tree, but takes the baked shade of the ground it stands on
};
struct Bytes {
    std::vector<char> b; std::size_t at = 0;
    const char* take(std::size_t n) { if (n > b.size() - at) throw std::runtime_error("plants.bin ends early"); const char* p = b.data() + at; at += n; return p; }
    std::uint32_t word() { std::uint32_t w; std::memcpy(&w, take(4), 4); return w; }
    float real() { float f; std::memcpy(&f, take(4), 4); return f; }
    std::string text() { const auto n = word(); return std::string(take(n), n); }
};
inline std::uint32_t pack_two(float a, float b) { // packSnorm2x16
    const auto one = [](float x) { return static_cast<std::uint32_t>(static_cast<std::uint16_t>(static_cast<std::int16_t>(std::lround(std::clamp(x, -1.f, 1.f) * 32767.f)))); };
    return one(a) | one(b) << 16;
}
inline float hash_of(float x, float z, float k) { const float h = std::sin(x * 12.9898f + z * 78.233f + k * 37.719f) * 43758.547f; return h - std::floor(h); }

// The shade of buildings and hills: the highest thing toward the sun over a grid square to it. (The game's own world shadow ends 29 m from the camera:
// past that a tree behind a tower would stand in the sun.) shortcut: the map's own sun; a custom sky's stands elsewhere.
class SunGrid {
    Vec3 to_sun{}, across{}, along{}, middle{};
    float cell = .5f; int side = 0;
    std::vector<float> highest;
    std::array<float, 3> at(float x, float y, float z) const {
        const Vec3 d{x - middle.x, y - middle.y, z - middle.z};
        return {(d.x * across.x + d.y * across.y + d.z * across.z) / cell + static_cast<float>(side / 2), (d.x * along.x + d.y * along.y + d.z * along.z) / cell + static_cast<float>(side / 2), d.x * to_sun.x + d.y * to_sun.y + d.z * to_sun.z};
    }
public:
    float along_with(Vec3 s) const { return s.x * to_sun.x + s.y * to_sun.y + s.z * to_sun.z; }
    void size(const std::array<float, 3>& lo, const std::array<float, 3>& hi, Vec3 sun, float finest = .5f, float most = 4000.f) {
        const auto unit = [](Vec3 v) { const float l = std::max(std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z), 1e-6f); return Vec3{v.x / l, v.y / l, v.z / l}; };
        to_sun = unit(sun); if (to_sun.y < 0.f) to_sun = {-to_sun.x, -to_sun.y, -to_sun.z};
        across = unit(Vec3{to_sun.z, 0.f, -to_sun.x + 1e-5f}); along = {to_sun.y * across.z, to_sun.z * across.x - to_sun.x * across.z, -to_sun.y * across.x};
        middle = {(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2};
        const float far_ = std::hypot(hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]);
        cell = std::max(finest, far_ / most); side = static_cast<int>(far_ / cell) + 8;
        highest.assign(std::size_t(side) * side, -INFINITY);
    }
    void cast(const float* a, const float* b, const float* c) {
        const std::array q{at(a[0], a[1], a[2]), at(b[0], b[1], b[2]), at(c[0], c[1], c[2])};
        const float x0 = std::min({q[0][0], q[1][0], q[2][0]}), x1 = std::max({q[0][0], q[1][0], q[2][0]}), y0 = std::min({q[0][1], q[1][1], q[2][1]}), y1 = std::max({q[0][1], q[1][1], q[2][1]});
        if (x1 < 0.f || y1 < 0.f || x0 >= static_cast<float>(side - 1) || y0 >= static_cast<float>(side - 1) || (x1 - x0) * cell > 320.f || (y1 - y0) * cell > 320.f) return; // (a skydome is no shade)
        const float d = (q[1][1] - q[2][1]) * (q[0][0] - q[2][0]) + (q[2][0] - q[1][0]) * (q[0][1] - q[2][1]);
        if (std::abs(d) < 1e-6f) return;
        for (int y = std::max(0, static_cast<int>(std::ceil(y0))); y <= std::min(side - 1, static_cast<int>(y1)); ++y)
            for (int x = std::max(0, static_cast<int>(std::ceil(x0))); x <= std::min(side - 1, static_cast<int>(x1)); ++x) {
                const float px = static_cast<float>(x), py = static_cast<float>(y);
                const float u = ((q[1][1] - q[2][1]) * (px - q[2][0]) + (q[2][0] - q[1][0]) * (py - q[2][1])) / d, v = ((q[2][1] - q[0][1]) * (px - q[2][0]) + (q[0][0] - q[2][0]) * (py - q[2][1])) / d;
                if (u < 0.f || v < 0.f || u + v > 1.f) continue;
                auto& h = highest[std::size_t(y) * side + x]; h = std::max(h, u * q[0][2] + v * q[1][2] + (1.f - u - v) * q[2][2]);
            }
    }
    float sunlit(float x, float y, float z, int soft) const { // 0..1, over a square of 2 x soft + 1 cells
        const auto q = at(x, y, z); const int cx = static_cast<int>(std::lround(q[0])), cy = static_cast<int>(std::lround(q[1]));
        int lit = 0, all = 0;
        for (int j = -soft; j <= soft; ++j) for (int i = -soft; i <= soft; ++i) {
            ++all;
            if (cx + i < 0 || cy + j < 0 || cx + i >= side || cy + j >= side || highest[std::size_t(cy + j) * side + cx + i] < q[2] + 1.2f) ++lit;
        }
        return static_cast<float>(lit) / static_cast<float>(all);
    }
};

// How much of the sun the map's own baked light gives the ground: its lightmaps' brightness (squared: linear light; open shade .12, a sunlit floor .45).
class BakedSun {
    struct Page { int w = 0, h = 0; std::vector<std::uint8_t> light; };
    std::map<std::uint32_t, Page> pages; // by texture number x 8 + channel + 1 (0: colours, Skate 3's; the older cities' pages hold a grey map in each channel)
    std::array<std::size_t, 256> foreign{}; // how often each level is on those
public:
    static std::uint32_t page(std::uint32_t texture, int channel) { return texture * 8u + static_cast<std::uint32_t>(channel + 1); }
    void read(const assets::SkateMap& map, std::uint32_t texture, int channel) {
        if (!texture || texture > map.textures.size() || pages.count(page(texture, channel))) return;
        Page& p = pages[page(texture, channel)];
        std::vector<std::uint8_t> rgba; std::uint32_t w = 0, h = 0;
        try { if (!blend_export::texture_pixels(map.textures[texture - 1], nullptr, rgba, w, h)) return; } catch (const std::exception&) { return; }
        const std::uint32_t by = std::max(1u, std::max(w, h) / 512u); // (a texel is some decimetres of ground: half of them do)
        p.w = static_cast<int>(w / by); p.h = static_cast<int>(h / by); p.light.resize(std::size_t(p.w) * p.h);
        for (int y = 0; y < p.h; ++y) for (int x = 0; x < p.w; ++x) {
            const auto* c = &rgba[(std::size_t(y) * by * w + std::size_t(x) * by) * 4];
            if (channel >= 0) { ++foreign[p.light[std::size_t(y) * p.w + x] = static_cast<std::uint8_t>(c[channel] * c[channel] / 255)]; continue; }
            const float r = c[0] / 255.f, g = c[1] / 255.f, b = c[2] / 255.f;
            p.light[std::size_t(y) * p.w + x] = static_cast<std::uint8_t>(std::lround(std::min(1.f, .2126f * r * r + .7152f * g * g + .0722f * b * b) * 255.f));
        }
    }
    void level() { // the older cities' brightest tenth is sunlit ground: at .45, as Skate 3's
        std::size_t all = 0, over = 0; for (std::size_t i = 1; i < 256; ++i) all += foreign[i];
        if (!all) return;
        int bright = 255; while (bright > 1 && (over += foreign[static_cast<std::size_t>(bright)]) < all / 10) --bright;
        for (auto& [key, p] : pages) if (key % 8u) for (auto& l : p.light) l = static_cast<std::uint8_t>(std::min(255.f, l * .45f * 255.f / static_cast<float>(bright)));
    }
    float sun(std::uint32_t texture, float u, float v, float facing) const { // 0..1; facing: the ground's normal . the sun; below 0 where it is darker than open shade: how much less of the sky a plant has there (-.53 at the darkest)
        const auto it = pages.find(texture);
        if (it == pages.end() || !it->second.w) return 1.f;
        const Page& p = it->second; float sum = 0.f;
        const float x = std::clamp(u, 0.f, 1.f) * static_cast<float>(p.w) - .5f, y = std::clamp(v, 0.f, 1.f) * static_cast<float>(p.h) - .5f;
        const int cx = static_cast<int>(std::floor(x)), cy = static_cast<int>(std::floor(y));
        for (int j = 0; j < 2; ++j) for (int i = 0; i < 2; ++i) sum += static_cast<float>(p.light[std::size_t(std::clamp(cy + j, 0, p.h - 1)) * p.w + std::clamp(cx + i, 0, p.w - 1)]) * (i ? x - static_cast<float>(cx) : 1.f - x + static_cast<float>(cx)) * (j ? y - static_cast<float>(cy) : 1.f - y + static_cast<float>(cy));
        const float light = sum / 255.f;
        if (light < .12f) return std::pow(std::max(light / .12f, texture % 8u ? .5f : .15f), .4f) - 1.f; // (map.frag's occlusion of the ground, softer: a plant stands up out of its dark corner. .4 by the game's own bushes in three such corners)
        return std::min((light - .12f) / std::max(.33f * facing, .10f), 1.f);
    }
    std::size_t memory() const { std::size_t n = 0; for (const auto& [t, p] : pages) n += p.light.size(); return n; }
};

struct Amount { float density, reach, whole; std::array<float, 4> shade; float shade_half; std::uint32_t room; }; // of the cover a square metre; of all ranges; of D0; of D0 in each shadow cascade and the wide map; how far that reaches (m); records for the cover
inline Amount amount_of(int step) { // 1 low, 2 medium, 3 high, 4 ultra
    switch (std::clamp(step, 1, 4)) {
    case 1: return {.2f, .6f, .52f, {.5f, .5f, .35f, .2f}, 220.f, 196608u};
    case 2: return {.6f, .8f, .92f, {.6f, .6f, .25f, .25f}, 280.f, 524288u};
    case 3: return {1.f, 1.f, 1.5f, {.7f, .7f, .35f, .3f}, 360.f, 1048576u};
    default: return {1.5f, 1.25f, 1.95f, {1.f, 1.f, .5f, .4f}, 480.f, 1835008u};
    }
}

class Plants {
    struct Standing { const Model* model; float x, y, z, yaw, scale, order, range; std::array<float, 3> up{0.f, 1.f, 0.f}; std::array<float, 4> lawn{}; std::uint32_t material = 0; float sun = 1.f; const HedgeFaces::Patch* hedge = nullptr; }; // (sun: the ground's share of it by the baked light; hedge: what a patch of leaves lies on)
    struct Ground { std::uint32_t blades = 0, light = 0; }; // (GroundTriangle::material: the lawn's material for blades, BakedSun::page)
    struct Cell { std::uint32_t first = 0, count = 0; std::shared_ptr<const std::vector<render::PlantPart>> parts; };
    static constexpr float cell_size = 12.f;
    static constexpr std::array<const char*, 11> classes{"lawn", "meadow", "soil", "mulch", "bed", "rock", "sand", "gravel", "worn", "printed", "cliff"}; // (printed: cover_print) (worn: a lawn with earth painted over it; cliff: earth with rock painted over it where it is steep)
    std::map<std::string, Model> models;
    std::vector<const Model*> cover_models; // (CoverPlant::model)
    std::vector<float> cover_ranges;        // of each of them
    std::optional<CoverField> field; std::future<CoverField> growing; // (it is worked out beside the rest of the load: settle)
    std::vector<SunGrid> sun_grids; // one for each way to the sun (one; Skate 2's city has some 19)
    std::function<Vec3(float, float)> sun_at; // toward the sun at x, z, unit length (Skate 2: its sun stands elsewhere in each part of the city; empty: `to_sun` everywhere)
    Vec3 sun_of(float x, float z) const { return sun_at ? sun_at(x, z) : to_sun; }
    std::size_t grid_of(float x, float z) const { // the one whose way to the sun is nearest this place's own
        std::size_t best = 0;
        if (sun_grids.size() > 1) { const Vec3 s = sun_of(x, z); for (std::size_t k = 1; k < sun_grids.size(); ++k) if (sun_grids[k].along_with(s) > sun_grids[best].along_with(s)) best = k; }
        return best;
    }
    BakedSun baked;
    std::vector<Ground> grounds{1};
    std::vector<std::array<float, 6>> avoid; // x0 z0 x1 z1 y0 y1
    bool avoided(float x, float y, float z) const { for (const auto& a : avoid) if (x >= a[0] && x <= a[2] && z >= a[1] && z <= a[3] && y >= a[4] && y <= a[5]) return true; return false; }
    Vec3 to_sun{0.f, 1.f, 0.f};
    float ground_sun(std::uint32_t ground, const float* light, const std::array<float, 3>& up, float x, float z) const { const Vec3 s = sun_of(x, z); return baked.sun(grounds[ground].light, light[0], light[1], std::max(0.f, up[0] * s.x + up[1] * s.y + up[2] * s.z)); }
    struct Kept : Cell { float share = 0.f; };       // (share: of its plants, the first in order; the others are only seen from nearer)
    std::map<std::tuple<int, int, int>, Kept> cells; // (band, x, z)
    std::vector<std::pair<std::uint32_t, std::uint32_t>> free_; // (first, count) of the records nobody has, in order
    Amount amount = amount_of(3);
    // of D0: a blade is 8 mm wide, less than a pixel past 7 m, a flower some 9 pixels high at 40 m: more of them would only cost (what is left grows wider, host_plant.glsl `grow`)
    float whole_of(const Model& m) const { return std::min(amount.whole, m.kind == LAWN || m.kind == TALL ? .8f : m.kind == SMALL ? 1.1f : amount.whole); }
    std::uint32_t cover_first = 0; // the first record of the room for the cover
    bool full = false, starved = false;
    std::vector<std::pair<std::uint32_t, std::vector<std::uint32_t>>> waiting_records; // (hand_over)
    std::optional<std::vector<std::shared_ptr<const std::vector<render::PlantPart>>>> waiting_parts;
    static constexpr std::array<float, 4> bands{50.f, 110.f, 300.f, 1e9f}; // ground plants seen up to 50 m, up to 110 m, up to 300 m, further: cells of their own, so that no blade of grass is kept where it is not drawn
    static constexpr std::array<int, 4> blocks{1, 2, 4, 8};             // ... of so many of the field's cells a side (few draws for the far ones)
    std::array<float, 4> band_reach{};
    render::PlantReach reach_now{1.f, .5f}; float shade_times = 1.f; // the player's two distances
    std::array<float, 4> ground_box{};                          // x0 z0 x1 z1 round all the ground
    Vec3 looked_from{}; bool unfinished = true;            // (follow: where the cells were last gone through, and whether some are still to do)

    static float seen_to(const Model& m) { // m, of a plant with a place of its own: 0 = however far (its far version costs next to nothing)
        return m.kind == TREE || (m.kind == BUSH && m.far_count) ? 0.f : m.kind == BUSH ? (m.height < .7f ? 160.f : 130.f) : m.far_count ? 420.f : m.kind == TALL ? 75.f : 55.f;
    }
    void band_of(float reach, float range) { auto& to = band_reach[static_cast<std::size_t>(std::find_if(bands.begin(), bands.end(), [&](float up_to) { return range <= up_to; }) - bands.begin())]; to = std::max(to, reach); }
    void write_record(const Standing& s, std::uint32_t base, std::vector<std::uint32_t>& words) const { // behind `words`, whose first word is Plants' record word `base`
        const Model& m = *s.model;
        const auto bits = [](float f) { return std::bit_cast<std::uint32_t>(f); };
        const auto light = [](float f) { return static_cast<std::uint32_t>(std::lround(std::clamp(std::abs(f), 0.f, 1.f) * 65535.f)); };
        std::uint32_t first_word = bits(s.lawn[0]);
        if (m.kind != LAWN) {
            first_word = 0;
            const SunGrid& hills = sun_grids[grid_of(s.x, s.z)];
            const auto lit = [&](float up) { return static_cast<std::uint32_t>(std::lround(std::min(hills.sunlit(s.x, s.y + .15f + m.height * s.scale * up, s.z, m.kind == TREE ? 3 : 1), m.desert ? s.sun : 1.f) * 255.f)); }; // (a cactus is slim: it shines no brighter than the ground it stands on)
            if (m.kind == TREE) for (int k = 0; k < 4; ++k) first_word |= lit(.1f + .3f * static_cast<float>(k)) << (8 * k); else first_word = lit(.5f) * 0x01010101u;
        }
        const auto here = static_cast<std::int32_t>(base + words.size());
        words.insert(words.end(), {bits(s.x), bits(s.y), bits(s.z), bits(s.scale), pack_two(std::cos(s.yaw), std::sin(s.yaw)), bits(hash_of(s.x, s.z, 1.f)), bits(m.whole_to * s.scale * whole_of(m)),
            static_cast<std::uint32_t>(static_cast<std::int32_t>(m.table) - here), bits(m.height * s.scale), pack_two(s.up[0], s.up[2]), bits(s.range * amount.reach),
            m.kind | (m.far_count ? 256u : 0u) | static_cast<std::uint32_t>(std::lround(s.order * 65535.f)) << 16, first_word, bits(m.kind == LAWN ? s.lawn[1] : s.sun), light(s.lawn[2]) | light(s.lawn[3]) << 16, m.kind == LAWN ? s.material : m.tone});
        if (s.hedge) { auto* w = &words[words.size() - 5]; w[0] |= 512u | (m.on_top ? 2048u : 0u) | (m.hangs ? 4096u : 0u); w[1] = s.hedge->ways; w[2] = s.hedge->lean; w[3] = s.hedge->light; w[4] = s.hedge->beside; } // (words 11 to 15)
    }
    // Their records behind `words` (whose first word is Plants' record word `base`), and the draw of them.
    render::PlantPart part_of(std::vector<Standing>& all, std::uint32_t base, std::vector<std::uint32_t>& words) const {
        std::sort(all.begin(), all.end(), [](const Standing& a, const Standing& b) { return a.order < b.order; });
        if (!base) for (std::size_t k = 0; k < all.size(); ++k) if (all[k].range > 0.f) all[k].order = (static_cast<float>(k) + .5f) / static_cast<float>(all.size()); // (evenly: choose_plants counts on it)
        const Model& m = *all.front().model;
        render::PlantPart p;
        p.first = m.first; p.steps = m.steps; p.first_record = (base + static_cast<std::uint32_t>(words.size())) / 16; p.records = static_cast<std::uint32_t>(all.size());
        p.minimum = p.root_minimum = {INFINITY, INFINITY, INFINITY}; p.maximum = p.root_maximum = {-INFINITY, -INFINITY, -INFINITY};
        p.far_first = m.far_first; p.far_count = m.far_count; p.whole_from = INFINITY;
        p.caster = m.kind != LAWN; p.tiles = m.kind == TALL ? 1 : m.kind <= BUSH ? 3 : 2; p.wide = m.kind <= BUSH; p.grass = m.kind == LAWN; p.fine = m.kind == TALL; p.least = m.kind == SMALL ? .35f : .03f; // (caster: their shadows are what puts them on the ground)
        const bool one_by_one = base != 0 && m.kind != LAWN && steps[m.steps][64] != 0; // (the growing cover's shrubs, flowers and long grass: choose_standing in vk_renderer.cpp)
        std::vector<render::PlantStand> each; if (one_by_one) each.reserve(all.size());
        for (const auto& s : all) {
            const std::array<float, 3> at{s.x, s.y, s.z}; const float side = m.wide * s.scale * (m.kind <= BUSH ? 1.5f : 1.2f) + (m.kind == TREE ? 1.2f : .4f); // (its cards grow with the distance, and the wind bends it)
            for (std::size_t r = 0; r < 3; ++r) {
                p.root_minimum[r] = std::min(p.root_minimum[r], at[r]); p.root_maximum[r] = std::max(p.root_maximum[r], at[r]);
                p.minimum[r] = std::min(p.minimum[r], at[r] - (r == 1 ? .8f + (m.kind == BUSH ? side * .6f : 0.f) : side)); p.maximum[r] = std::max(p.maximum[r], at[r] + (r == 1 ? m.height * s.scale * 1.2f + .8f : side));
            }
            p.whole_to = std::max(p.whole_to, m.whole_to * s.scale * whole_of(m)); p.whole_from = std::min(p.whole_from, m.whole_to * s.scale * whole_of(m)); p.range = std::max(p.range, s.range * amount.reach);
            if (one_by_one) each.push_back({at, side, m.height * s.scale * 1.2f + .8f, m.whole_to * s.scale * whole_of(m), s.range * amount.reach * (1.f - .5f * s.order), m.number, (base + static_cast<std::uint32_t>(words.size())) / 16});
            write_record(s, base, words);
            if (base) words[words.size() - 5] |= 1024u; // (word 11: of the growing cover, host_plant.glsl)
        }
        if (one_by_one) p.each = std::make_shared<const std::vector<render::PlantStand>>(std::move(each));
        return p;
    }
    std::uint32_t take_room(std::uint32_t count) { // the first record of so many free ones, ~0 when there is no such place
        for (auto it = free_.begin(); it != free_.end(); ++it)
            if (it->second >= count) { const auto first = it->first; it->first += count; if (!(it->second -= count)) free_.erase(it); return first; }
        return ~0u;
    }
    void give_back(std::uint32_t first, std::uint32_t count) {
        if (!count) return;
        auto it = free_.insert(std::lower_bound(free_.begin(), free_.end(), std::pair{first, 0u}), {first, count});
        if (const auto next = it + 1; next != free_.end() && it->first + it->second == next->first) { it->second += next->second; free_.erase(next); }
        if (it != free_.begin()) if (const auto before = it - 1; before->first + before->second == it->first) { before->second += it->second; free_.erase(it); }
    }

public:
    std::vector<assets::SkateVertex> vertices;
    std::vector<std::uint32_t> indices, records;
    std::vector<render::PlantPart> parts;
    std::vector<render::PlantSteps> steps;
    render::PlantStanding standing;
    std::uint32_t room = 0; // records kept free behind them (VisualMapData::host_plant_room): the cover's, then the lists of what is in view

    // Joins the plants' materials to the map, takes the old plants out of it and sets the new ones.
    // coarse: by material number, 1 = only drawn far off, in place of a finer copy that is on the map too
    Plants(assets::SkateMap& map, const std::filesystem::path& folder, const std::string& map_name, Vec3 sun, int step, const std::vector<char>& coarse = {}, std::function<Vec3(float, float)> sun_by_place = {}) : sun_at(std::move(sun_by_place)) {
        const auto began = std::chrono::steady_clock::now();
        amount = amount_of(step);
        if (!skate3::io::ifstream(folder / (map_name + ".txt")).good()) throw std::runtime_error("no list for " + map_name + ": it keeps its own plants");
        const std::size_t game_materials = map.materials.size();
        const auto [material_base, texture_bytes] = load_pack(map, folder / "plants.bin");
        // ---- what the lists say
        struct Bed { std::vector<const Model*> models; float x, z, r, scale; int count; };
        struct Plant { const Model* model; float x, y, z, yaw, scale; };
        std::vector<Bed> beds; std::vector<Plant> plants; std::vector<CoverRule> rules;
        std::map<std::string, int> ground_of; std::set<std::string> strip, print, keep; std::map<std::string, std::string> swap; std::map<std::string, std::array<float, 3>> hedge; std::unordered_map<std::uint32_t, std::array<float, 3>> hedge_tint; std::array<float, 4> light{1.f, 1.f, 0.f, .043f}; bool plain_blades = true; // (swap: the game's picture -> the pack's on the same mesh)
        std::size_t many = 0; // (plants and flowers on the lists, and the square metres of their beds)
        float cover = 0.f;    // of the growing cover: plants a square metre x its range squared, of every rule (this port's own lists: 1.6 million)
        const auto read = [&](const std::filesystem::path& path) {
            skate3::io::ifstream f(path);
            if (!f) return false;
            if (std::error_code e; skate3::io::file_size(path, e) > (64u << 20) || e) throw std::runtime_error(path.filename().string() + ": over 64 MiB");
            int number = 0;
            for (std::string line; std::getline(f, line);) {
                ++number;
                if (line.starts_with("plant ")) { // (nearly every line: read without a stream; any other way of writing it goes on below)
                    const char *c = line.data() + 6, *const end = line.data() + std::min(line.find('#'), line.size()), *const name_end = std::find(c, end, ' '); Plant p{}; bool plain = name_end != c;
                    const auto it = models.find(std::string(c, name_end)); c = name_end;
                    for (float* v : {&p.x, &p.y, &p.z, &p.yaw, &p.scale}) if (plain) { while (c != end && *c == ' ') ++c; const auto [next, error] = std::from_chars(c, end, *v); plain = error == std::errc{} && std::abs(*v) <= 1e5f && (next == end || *next == ' ' || *next == '\r'); c = next; } // (not a number: no)
                    if (plain && it != models.end() && many <= 1000000 && p.scale >= .01f && p.scale <= 100.f) { p.model = &it->second; ++many; plants.push_back(p); continue; }
                }
                std::istringstream s(line.substr(0, line.find('#')));
                std::string what, name, list;
                if (!(s >> what)) continue;
                const auto wrong = [&](const std::string& why) { return std::runtime_error(path.filename().string() + " line " + std::to_string(number) + ": " + why); };
                const auto split = [](const std::string& names) { std::vector<std::string> o; std::istringstream n(names); for (std::string one; std::getline(n, one, ',');) o.push_back(one); return o; };
                const auto model = [&](const std::string& n) { const auto it = models.find(n); if (it == models.end()) throw wrong("no model " + n); return &it->second; };
                const auto class_of = [&](const std::string& n) { const auto it = std::find(classes.begin(), classes.end(), n); if (it == classes.end()) throw wrong("no kind of ground " + n); return static_cast<int>(it - classes.begin()); };
                const auto within = [&](float least, float most, std::initializer_list<float> numbers) { for (const float v : numbers) if (!(v >= least && v <= most)) throw wrong("a number out of its range"); }; // (packs come from anybody: launcher/backend/plants.py checks them too)
                Plant p{}; Bed b{}; CoverRule r{}; std::array<float, 6> box{};
                if (what == "avoid" && s >> box[0] >> box[1] >> box[2] >> box[3] >> box[4] >> box[5]) avoid.push_back(box);
                else if (what == "ground" && s >> name >> list) ground_of[name] = class_of(list);
                else if (what == "strip" && s >> name) strip.insert(name);
                else if (what == "keep" && s >> name) keep.insert(name);
                else if (what == "print" && s >> name) print.insert(name);
                else if (what == "swap" && s >> name >> list) swap[name] = "grown_plants:" + list;
                else if (what == "hedge" && s >> name >> box[0] >> box[1] >> box[2]) hedge[name] = {box[0], box[1], box[2]};
                else if (what == "light" && s >> light[0] >> light[1] >> light[2]) { if (float through; s >> through) light[3] = std::clamp(through, 0.f, .9f); } // (how strong sun and sky are on this city's leaves, how much greener they are, -1 (golden) to 1; how much light their shade lets through)
                else if (what == "tone" && s >> list >> box[0] >> box[1] >> box[2]) { std::uint32_t t = 0; for (int k = 0; k < 3; ++k) t |= static_cast<std::uint32_t>(std::lround(std::clamp(box[k] * 128.f, 0.f, 255.f))) << (8 * k); for (const auto& n : split(list)) model(n)->tone = t; }
                else if (what == "plant" && s >> name >> p.x >> p.y >> p.z >> p.yaw >> p.scale) { within(-1e5f, 1e5f, {p.x, p.y, p.z, p.yaw}); within(.01f, 100.f, {p.scale}); ++many; p.model = model(name); plants.push_back(p); }
                else if (what == "flowers" && s >> list >> b.x >> b.z >> b.r >> b.count >> b.scale) { within(-1e5f, 1e5f, {b.x, b.z}); within(0.f, 250.f, {b.r}); within(0.f, 1e4f, {static_cast<float>(b.count)}); within(.01f, 100.f, {b.scale}); many += static_cast<std::size_t>(static_cast<float>(b.count) + 4.f * b.r * b.r); for (const auto& n : split(list)) b.models.push_back(model(n)); beds.push_back(b); }
                else if (what == "cover" && s >> name >> list >> r.per_m2 >> r.scale >> r.patchy >> r.patch_size >> r.range >> r.edge >> r.min_up) {
                    within(0.f, 100.f, {r.per_m2, r.edge}); within(.01f, 100.f, {r.scale}); within(-1.f, 1.f, {r.patchy, r.min_up}); within(.1f, 1e4f, {r.patch_size, r.range});
                    cover += r.per_m2 * r.range * r.range;
                    for (const auto& n : split(name)) r.ground_kinds |= 1u << class_of(n);
                    if (r.ground_kinds & 1u << 4) r.ground_kinds |= 1u << cover_print; // (bed)
                    for (const auto& n : split(list)) { r.models.push_back(static_cast<std::uint32_t>(cover_models.size())); cover_models.push_back(model(n)); cover_ranges.push_back(r.range); }
                    r.per_m2 *= amount.density;
                    r.seed = static_cast<std::uint32_t>(rules.size()) * 7919u + 13u; band_of(r.range * amount.reach, r.range);
                    rules.push_back(r);
                } else if (what == "again" && !rules.empty() && s >> list >> r.per_m2 >> r.scale >> r.range) { // other plants in the same drifts as the rule above: how they look from afar
                    within(0.f, 100.f, {r.per_m2}); within(.01f, 100.f, {r.scale}); within(.1f, 1e4f, {r.range});
                    cover += r.per_m2 * r.range * r.range;
                    CoverRule same = rules.back();
                    same.models.clear(); same.per_m2 = r.per_m2 * amount.density; same.scale = r.scale; same.range = r.range;
                    for (const auto& n : split(list)) { same.models.push_back(static_cast<std::uint32_t>(cover_models.size())); cover_models.push_back(model(n)); cover_ranges.push_back(r.range); }
                    band_of(r.range * amount.reach, r.range);
                    rules.push_back(same);
                } else throw wrong(line);
                if (many > 1000000 || rules.size() > 200 || cover > 1e7f) throw wrong("too many plants");
            }
            return true;
        };
        const bool ruled = read(folder / "rules.txt"), placed = read(folder / (map_name + ".txt"));
        if (!ruled && !placed) throw std::runtime_error("no rules.txt and no " + map_name + ".txt in the folder");
        for (const auto& [theirs, ours] : swap) if (std::ranges::none_of(map.textures, [&](const auto& t) { return t.name == ours; })) throw std::runtime_error("no picture " + ours + " in plants.bin");
        // ---- the map's triangles (from here on nothing throws: a list that cannot be used has changed nothing of the map): old plants become points (nothing moves in the lists other things were made for), ground is noted
        auto& g = map.geometry;
        enum : char { nothing, old_plant, printed };
        std::vector<char> what(game_materials + 1, nothing); std::vector<int> ground(game_materials + 1, -1); std::vector<std::uint32_t> blades(game_materials + 1, 0);
        const auto channel_of = [](const assets::SkateMaterial& m) { // of its baked light's page (-1: colours)
            if (m.retail) for (const auto& p : m.retail->parameters) if (p.name == assets::kSkate2LightmapChannel && !p.values.empty() && p.values.front().size() == 1 && p.values.front()[0] >= '0' && p.values.front()[0] < '4') return p.values.front()[0] - '0';
            return -1;
        };
        const auto light_of = [&](const assets::SkateMaterial& m) { return BakedSun::page(m.textures[1], channel_of(m)); };
        const auto is_coarse = [&](std::uint32_t material) { return material < coarse.size() && coarse[material]; };
        const auto no_wall = [](const std::string& s) { return std::ranges::any_of(std::array{"sky", "tree.", "animated.tree", "proxy", "model_tree", "model_occlusion", "model_diffusezclip", "model_glare", "model_xgames"}, [&](const char* k) { return s.starts_with(k); }); }; // (neither a wall nor paving nor shade)
        std::map<std::uint32_t, std::uint32_t> plain, others; // baked light -> a lawn material without worn edges, whose uv a blade can use for itself; others: the slim grass shader is not for them
        for (std::size_t i = 1; i <= game_materials; ++i) {
            const auto picture = diffuse_name(map, map.materials[i - 1]);
            if (!keep.count(map.materials[i - 1].name) && (strip.count(picture) || (map.materials[i - 1].retail && strip.count(picture + "|" + map.materials[i - 1].retail->shader)))) what[i] = old_plant; else if (print.count(picture)) what[i] = printed, ground[i] = cover_print;
            if (const auto it = ground_of.find(picture); it != ground_of.end()) ground[i] = it->second;
            if (const auto it = swap.find(picture); it != swap.end()) {
                const auto t = std::find_if(map.textures.begin(), map.textures.end(), [&](const auto& x) { return x.name == it->second; });
                auto& m = map.materials[i - 1]; m.textures[0] = static_cast<std::uint32_t>(t - map.textures.begin()) + 1u;
                if (m.retail) for (auto& b : m.retail->bindings) if (&b == m.retail->binding("diffuse")) b.texture = m.textures[0];
                if (m.textures[1]) { m.host_plant = 7u; hedge_tint[static_cast<std::uint32_t>(i)] = {1.f, 1.f, 1.f}; } // (a hedge of the game's own: map.frag lays the new picture on it by metres and gives it the plants' shade)
            }
            const auto& m = map.materials[i - 1];
            if (const auto it = hedge.find(picture); it != hedge.end() && m.textures[1]) hedge_tint[static_cast<std::uint32_t>(i)] = it->second;
            if (ground[i] == 0 && m.retail && m.retail->binding("decal")) ground[i] = 8;
            if (ground[i] == 2 && m.retail && m.retail->shader == "environment.decal_tileable") ground[i] = 10;
            if (const int kind = ground[i] == 0 && m.retail ? blades_on(m.retail->shader) : 0) (kind == 1 ? plain : others).emplace(light_of(m), static_cast<std::uint32_t>(i));
        }
        const bool rough = others.size() > plain.size(); // (most lawns of this map: drawn as Skate 1's, not by the slim grass shader. Fewer (DownTown: 17 of 161) stay without blades, or all of the map's grass would cost more)
        if (rough) plain.merge(others);
        std::unordered_map<std::uint32_t, std::uint32_t> blade_material; // a plain lawn material -> the same for blades
        for (std::size_t i = 1; i <= game_materials; ++i) {
            if (ground[i] != 0 && ground[i] != 8) continue;
            const auto like = plain.find(light_of(map.materials[i - 1]));
            if (like == plain.end()) continue;
            auto [it, fresh] = blade_material.try_emplace(like->second, 0u);
            if (fresh) { auto own = map.materials[like->second - 1]; own.host_plant = 3u; if (rough) plain_blades = false; if (own.retail && own.retail->shader.starts_with("model_")) { own.retail->shader = "model_lightmap"; plain_blades = false; std::erase_if(own.retail->bindings, [](const auto& b) { return b.role == "decal"; }); } map.materials.push_back(std::move(own)); it->second = static_cast<std::uint32_t>(map.materials.size()); }
            blades[i] = it->second;
        }
        for (std::size_t i = 1; i <= game_materials; ++i) { // (meadow, soil: greener in the distance, map.frag; 6: the game's own coarse copy of the land far off)
            auto& m = map.materials[i - 1];
            if (ground[i] == 1 || ground[i] == 2) m.host_plant = 4u; else if (m.retail && m.retail->shader.starts_with("proxyworld")) m.host_plant = 6u;
        }
        std::vector<char> wet(game_materials + 1, 0), wall(game_materials + 1, 0); // by material: water; neither far scenery nor leaves (asked here once, not once a triangle)
        for (std::size_t i = 1; i <= game_materials; ++i) if (const auto& m = map.materials[i - 1]; m.retail) wet[i] = m.retail->shader.starts_with("ocean") || m.retail->shader.starts_with("water"), wall[i] = !no_wall(m.retail->shader);
        std::vector<GroundTriangle> soil; std::vector<std::size_t> hedges;
        std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> ground_number;
        std::array<float, 3> lo{INFINITY, INFINITY, INFINITY}, hi{-INFINITY, -INFINITY, -INFINITY};
        std::size_t taken = 0, ground_triangles = 0;
        for (std::size_t t = 0; t + 2 < g.indices.size(); t += 3) {
            const assets::SkateVertex* v[3]{&g.vertices[g.indices[t]], &g.vertices[g.indices[t + 1]], &g.vertices[g.indices[t + 2]]};
            const auto material = v[0]->material;
            if (!material || material > game_materials) continue;
            if (is_coarse(material)) { if (what[material] != nothing) { g.indices[t + 1] = g.indices[t + 2] = g.indices[t]; ++taken; } continue; }
            const auto& of = map.materials[material - 1];
            if (hedge_tint.count(material)) hedges.push_back(t);
            const bool water = wet[material];
            const bool grows = ground[material] >= 0, solid = what[material] == nothing && (!of.alpha_mode || water) && wall[material]; // (paving and buildings keep plants off their edges and out from under them)
            if (grows || solid) {
                GroundTriangle q{}; float wide = 0.f;
                for (int k = 0; k < 3; ++k) {
                    for (int r = 0; r < 3; ++r) { q.p[k][r] = v[k]->position[r]; wide = std::max(wide, std::abs(v[k]->position[r] - v[0]->position[r])); }
                    for (int r = 0; r < 2; ++r) { q.uv[k][r] = v[k]->uv[r]; q.light[k][r] = std::abs(v[k]->lightmap_uv[r]); }
                }
                if (grows) { const auto [it, fresh] = ground_number.try_emplace({blades[material], light_of(of)}, static_cast<std::uint32_t>(grounds.size())); if (fresh) { grounds.push_back({blades[material], light_of(of)}); baked.read(map, of.textures[1], channel_of(of)); } q.material = it->second; }
                const bool down = (q.p[1][2] - q.p[0][2]) * (q.p[2][0] - q.p[0][0]) - (q.p[1][0] - q.p[0][0]) * (q.p[2][2] - q.p[0][2]) < 0.f; // (the underside of a rock or a bridge)
                q.kind = water ? cover_water : grows && (!down || ground[material] == cover_print) ? static_cast<std::uint8_t>(ground[material]) : std::uint8_t{31};
                if (wide < 150.f) soil.push_back(q);
                if (wide < 150.f && grows) { ++ground_triangles; for (int k = 0; k < 3; ++k) for (std::size_t r = 0; r < 3; ++r) { lo[r] = std::min(lo[r], q.p[k][r]); hi[r] = std::max(hi[r], q.p[k][r]); } } // (else far scenery)
            }
            if (what[material] != nothing) { g.indices[t + 1] = g.indices[t + 2] = g.indices[t]; ++taken; }
        }
        baked.level();
        for (const auto& p : plants) { const std::array<float, 3> at{p.x, p.y, p.z}; for (std::size_t r = 0; r < 3; ++r) { lo[r] = std::min(lo[r], at[r] - 5.f); hi[r] = std::max(hi[r], at[r] + (r == 1 ? 30.f : 5.f)); } }
        if (!(lo[0] < hi[0])) lo = {0.f, 0.f, 0.f}, hi = {1.f, 1.f, 1.f}; // (a list that only takes away or lays new pictures on hedges)
        ground_box = {lo[0], lo[2], hi[0], hi[2]};
        { const float l = std::max(std::sqrt(sun.x * sun.x + sun.y * sun.y + sun.z * sun.z), 1e-6f) * (sun.y < 0.f ? -1.f : 1.f); to_sun = {sun.x / l, sun.y / l, sun.z / l}; }
        if (!sun_at) { sun_grids.resize(1); sun_grids[0].size(lo, hi, sun); }
        else { // the ways to the sun over all that grows here, none more than 10 degrees from its place's own; each grid over its own ground only
            const auto everywhere = [&](const auto& f) { for (const auto& q : soil) if (q.kind < cover_water) for (const auto& p : q.p) f(p[0], p[1], p[2]); for (const auto& p : plants) f(p.x, p.y, p.z); };
            std::vector<Vec3> suns;
            everywhere([&](float x, float, float z) { const Vec3 s = sun_at(x, z); if (std::none_of(suns.begin(), suns.end(), [&](const Vec3& o) { return o.x * s.x + o.y * s.y + o.z * s.z > .985f; })) suns.push_back(s); });
            sun_grids.resize(suns.size());
            for (std::size_t k = 0; k < suns.size(); ++k) sun_grids[k].size({0.f, 0.f, 0.f}, {0.f, 0.f, 0.f}, suns[k]); // (their directions, for grid_of)
            std::vector<std::array<std::array<float, 3>, 2>> box(suns.size(), {{{INFINITY, INFINITY, INFINITY}, {-INFINITY, -INFINITY, -INFINITY}}});
            everywhere([&](float x, float y, float z) { auto& b = box[grid_of(x, z)]; const std::array<float, 3> at{x, y, z}; for (std::size_t r = 0; r < 3; ++r) { b[0][r] = std::min(b[0][r], at[r] - 5.f); b[1][r] = std::max(b[1][r], at[r] + (r == 1 ? 30.f : 5.f)); } });
            for (std::size_t k = 0; k < suns.size(); ++k) sun_grids[k].size(box[k][0], box[k][1], suns[k], 1.f, 2000.f); // (at most 2000 squares across: some 150 MB in all)
        }
        std::for_each(std::execution::par, sun_grids.begin(), sun_grids.end(), [&](SunGrid& hills) { for (std::size_t t = 0; t + 2 < g.indices.size(); t += 3) {
            const auto& first = g.vertices[g.indices[t]];
            if (!first.material || first.material > game_materials || is_coarse(first.material) || g.indices[t] == g.indices[t + 1]) continue;
            const auto& m = map.materials[first.material - 1];
            if (m.alpha_mode || !wall[first.material]) continue;
            hills.cast(first.position, g.vertices[g.indices[t + 1]].position, g.vertices[g.indices[t + 2]].position);
        } });
        // ---- what stands for good, in cells of one model each
        std::map<std::tuple<int, int, std::uint32_t, int>, std::vector<Standing>> groups; // (by the model's number: by its address they came in another order every time)
        const auto stand = [&](const Standing& s) { groups[{static_cast<int>(std::floor(s.x / 6.f)), static_cast<int>(std::floor(s.z / 6.f)), s.model->number, static_cast<int>(s.range)}].push_back(s); };
        std::size_t blooms = 0;
        {
            std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> grid; // the beds' ground in 2 m squares
            const auto key = [](float x, float z) { return static_cast<std::uint64_t>(static_cast<std::uint32_t>(static_cast<int>(std::floor(x / 2)))) << 32 | static_cast<std::uint32_t>(static_cast<int>(std::floor(z / 2))); };
            std::set<std::uint64_t> wanted;
            for (const auto& b : beds) for (float x = b.x - b.r - 2; x <= b.x + b.r + 2; x += 1) for (float z = b.z - b.r - 2; z <= b.z + b.r + 2; z += 1) wanted.insert(key(x, z));
            const auto sunny_side = [&](const Plant& p) { // three spots of the ground there, just past its leaves
                const Vec3 l = sun_of(p.x, p.z); const float away = (.8f * p.model->wide * p.scale + .3f) / std::max(std::hypot(l.x, l.z), .05f);
                std::array<std::array<float, 2>, 3> at{};
                for (std::size_t k = 0; k < 3; ++k) { const float turn = .7f * (static_cast<float>(k) - 1.f), c = std::cos(turn), s = std::sin(turn); at[k] = {p.x + away * (l.x * c - l.z * s), p.z + away * (l.x * s + l.z * c)}; }
                return at;
            };
            for (const auto& p : plants) if (p.model->kind == BUSH && p.model->far_count) for (const auto& a : sunny_side(p)) wanted.insert(key(a[0], a[1]));
            for (const auto& p : plants) if (p.model->kind != TREE) wanted.insert(key(p.x, p.z)); else if (p.model->desert) for (const float a : {0.f, -1.2f, 1.2f}) wanted.insert(key(p.x + a, p.z)), wanted.insert(key(p.x, p.z + a));
            for (std::uint32_t t = 0; t < soil.size(); ++t) if (soil[t].kind < cover_water && soil[t].kind != cover_print) {
                const auto& q = soil[t]; const float x0 = std::min({q.p[0][0], q.p[1][0], q.p[2][0]}), x1 = std::max({q.p[0][0], q.p[1][0], q.p[2][0]}), z0 = std::min({q.p[0][2], q.p[1][2], q.p[2][2]}), z1 = std::max({q.p[0][2], q.p[1][2], q.p[2][2]});
                for (float x = std::floor(x0 / 2) * 2; x <= x1; x += 2) for (float z = std::floor(z0 / 2) * 2; z <= z1; z += 2) if (wanted.count(key(x, z))) grid[key(x, z)].push_back(t);
            }
            const auto lie = [&](Standing& s, float highest) { // the uppermost ground there, not over `highest`: its height, normal and baked sun
                const auto it = grid.find(key(s.x, s.z));
                float y_best = -INFINITY;
                if (it != grid.end()) for (const auto t : it->second) {
                    const auto& q = soil[t].p; const float d = (q[1][2] - q[2][2]) * (q[0][0] - q[2][0]) + (q[2][0] - q[1][0]) * (q[0][2] - q[2][2]);
                    if (std::abs(d) < 1e-7f) continue;
                    const float u = ((q[1][2] - q[2][2]) * (s.x - q[2][0]) + (q[2][0] - q[1][0]) * (s.z - q[2][2])) / d, v = ((q[2][2] - q[0][2]) * (s.x - q[2][0]) + (q[0][0] - q[2][0]) * (s.z - q[2][2])) / d;
                    if (u < 0.f || v < 0.f || u + v > 1.f) continue;
                    const float y = u * q[0][1] + v * q[1][1] + (1.f - u - v) * q[2][1];
                    if (y <= y_best || y > highest) continue;
                    y_best = y;
                    const float n[3]{(q[1][1] - q[0][1]) * (q[2][2] - q[0][2]) - (q[1][2] - q[0][2]) * (q[2][1] - q[0][1]), (q[1][2] - q[0][2]) * (q[2][0] - q[0][0]) - (q[1][0] - q[0][0]) * (q[2][2] - q[0][2]), (q[1][0] - q[0][0]) * (q[2][1] - q[0][1]) - (q[1][1] - q[0][1]) * (q[2][0] - q[0][0])};
                    const float l = std::max(std::hypot(n[0], n[1], n[2]), 1e-9f) * (n[1] < 0.f ? -1.f : 1.f);
                    s.up = {n[0] / l, n[1] / l, n[2] / l};
                    const auto& c = soil[t].light; const float uv[2]{u * c[0][0] + v * c[1][0] + (1.f - u - v) * c[2][0], u * c[0][1] + v * c[1][1] + (1.f - u - v) * c[2][1]};
                    s.sun = std::max(ground_sun(soil[t].material, uv, s.up, s.x, s.z), s.model->desert ? 0.f : -1.f);
                }
                return y_best;
            };
            std::vector<HedgeFaces::Patch> leafy; // the patches of leaves on the game's own hedges
            if (!hedges.empty()) for (std::size_t k = 0; k < plants.size(); ++k) {
                const auto& p = plants[k]; const float yaw = p.yaw * 0.01745329f, c = std::cos(yaw), n = std::sin(yaw);
                if (!p.model->on_hedge) continue;
                if (p.model->on_top) leafy.push_back({k, {p.x, p.y, p.z}, {0.f, 1.f, 0.f}, {c, 0.f, -n}, {n, 0.f, c}, true}); else leafy.push_back({k, {p.x, p.y, p.z}, {c, 0.f, -n}, {n, 0.f, c}, {0.f, 1.f, 0.f}, false, p.model->hangs});
            }
            if (!leafy.empty()) {
                const HedgeFaces faces(map, hedges, hedge_tint); faces.lay(leafy);
                std::vector<HedgeFaces::Patch> cards; // an older city's own loose ivy that has no light baked on it hung there pure black (Skate 2's hill houses: 308 cards of 10262): out
                for (const auto t : hedges) {
                    const auto& of = map.materials[g.vertices[g.indices[t]].material - 1];
                    if (g.indices[t + 1] == g.indices[t] || !of.alpha_mode || of.host_plant == 7u || channel_of(of) < 0) continue;
                    const float *a = g.vertices[g.indices[t]].position, *b = g.vertices[g.indices[t + 1]].position, *c = g.vertices[g.indices[t + 2]].position; HedgeFaces::P3 n{}, e{}, f{}, at{};
                    for (std::size_t r = 0; r < 3; ++r) { e[r] = b[r] - a[r]; f[r] = c[r] - a[r]; at[r] = (a[r] + b[r] + c[r]) / 3.f; }
                    n = {e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0]};
                    const float l = std::hypot(n[0], n[1], n[2]), w = std::hypot(e[0], e[1], e[2]); if (l < 1e-6f || w < 1e-6f) continue;
                    for (std::size_t r = 0; r < 3; ++r) { n[r] /= l; e[r] /= w; }
                    cards.push_back({t, at, n, e, {n[1] * e[2] - n[2] * e[1], n[2] * e[0] - n[0] * e[2], n[0] * e[1] - n[1] * e[0]}});
                }
                faces.lay(cards); std::size_t black = 0;
                for (const auto& c : cards) if (c.buried) { g.indices[c.plant + 1] = g.indices[c.plant + 2] = g.indices[c.plant]; ++black; }
                if (black) std::cout << "PLANTS " << black << " of " << cards.size() << " triangles of the city's own ivy have no light: out\n";
            }
            auto patch = leafy.cbegin();
            for (const auto& p : plants) {
                Standing s{p.model, p.x, p.y, p.z, p.yaw * 0.01745329f, p.scale, 0.f, 0.f};
                if (p.model->kind != TREE) { lie(s, p.y + 1.f); s.up = {0.f, 1.f, 0.f}; }
                else if (p.model->desert) { // (the brightest round its foot: the slim shadow of the game's own cactus is baked there)
                    float most = -1.f;
                    for (const auto& [a, b] : std::initializer_list<std::pair<float, float>>{{0.f, 0.f}, {1.2f, 0.f}, {-1.2f, 0.f}, {0.f, 1.2f}, {0.f, -1.2f}}) { Standing at = s; at.x += a; at.z += b; if (lie(at, p.y + 1.5f) > p.y - 2.f) most = std::max(most, at.sun); }
                    if (most >= 0.f) s.sun = most;
                }
                if (patch != leafy.cend() && &p == &plants[patch->plant]) { const auto& here = *patch++; if (here.buried) continue; if (here.light) s.hedge = &here; }
                s.range = seen_to(*p.model);
                s.order = hash_of(p.x, p.z, 7.f);
                const Model& m = *s.model;
                if (m.kind == BUSH && m.far_count) { // at its foot lies the shadow the game baked there for its own bush: the light of the ground on its sunny side, the second brightest of the three (nothing grows there: a tub; then the buildings and the live shadows alone say it)
                    std::array<float, 3> seen{}; std::size_t n = 0;
                    for (const auto& a : sunny_side(p)) { Standing at = s; at.x = a[0]; at.z = a[1]; if (lie(at, p.y + 1.5f) > p.y - 1.5f) seen[n++] = at.sun; }
                    std::sort(seen.begin(), seen.begin() + static_cast<std::ptrdiff_t>(n), std::greater<>());
                    if (n) s.sun = std::max(s.sun, seen[n / 3]); else if (sun_grids[grid_of(s.x, s.z)].sunlit(s.x, s.y + .15f + .5f * m.height * s.scale, s.z, 1) > .5f) s.sun = 1.f;
                }
                standing.plants.push_back({{s.x, s.y, s.z}, m.wide * s.scale * 1.35f + (m.kind == TREE ? 1.2f : .4f), m.height * s.scale * 1.15f + .8f, m.whole_to * s.scale * whole_of(m), s.range * amount.reach, m.number, static_cast<std::uint32_t>(records.size() / 16)});
                write_record(s, 0, records);
            }
            for (const auto& b : beds) for (int k = 0; k < b.count; ++k) {
                const auto roll = [&](float n) { return hash_of(b.x + static_cast<float>(k) * .173f, b.z - static_cast<float>(k) * .311f, n); };
                const Model& m = *b.models[static_cast<std::size_t>(roll(3.f) * static_cast<float>(b.models.size())) % b.models.size()];
                const float r = b.r * std::pow(roll(1.f), .6f), a = roll(2.f) * 6.2832f, x = b.x + r * std::cos(a), z = b.z + r * std::sin(a);
                Standing s{&m, x, 0.f, z, roll(4.f) * 6.2832f, b.scale * (.78f + .42f * roll(5.f)), roll(6.f), seen_to(m)};
                s.y = lie(s, INFINITY);
                if (!std::isfinite(s.y) || s.up[1] < .62f || avoided(s.x, s.y, s.z)) continue;
                s.y -= m.kind == BUSH ? .05f * s.scale : .006f;
                stand(s); ++blooms;
            }
        }
        for (auto& [k, all] : groups) parts.push_back(part_of(all, 0, records));
        cover_first = static_cast<std::uint32_t>(records.size() / 16);
        standing.tile_share = amount.shade; standing.shade_half = amount.shade_half; standing.light = light; standing.plain_blades = plain_blades; standing.height = {INFINITY, -INFINITY};
        for (const auto& s : standing.plants) standing.height = {std::min(standing.height[0], s.root[1]), std::max(standing.height[1], s.root[1] + s.up)};
        if (!rules.empty() && ground_triangles) {
            growing = std::async(std::launch::async, [soil = std::move(soil), rules = std::move(rules)]() mutable { return CoverField(std::move(soil), std::move(rules), cell_size); });
            room = amount.room;
            free_ = {{cover_first, room}};
        }
        standing.list_record = cover_first + room;
        room += render::plant_list_records;
        for (auto& v : vertices) if (!v.material) v.material = blade_material.empty() ? static_cast<std::uint32_t>(material_base + 1) : blade_material.begin()->second; // (a lawn blade; which lawn's: its record says)
        std::cout << "PLANTS " << map_name << ": " << plants.size() << " trees and bushes and " << blooms << " bed plants in " << parts.size() << " parts; " << taken << " old triangles out; " << ground_triangles << " triangles of ground, "
                  << blade_material.size() << " lawn materials, " << static_cast<float>(baked.memory()) / 1048576.f << " MB of baked light, room for " << room - render::plant_list_records << " more; " << (texture_bytes + 524288) / 1048576 << " MB of pictures, "
                  << static_cast<float>(vertices.size() * sizeof(assets::SkateVertex) + indices.size() * 4) / 1048576.f << " MB of models, " << static_cast<float>(records.size() + std::size_t{room} * 16) * 4.f / 1048576.f << " MB of records; step " << step << "; "
                  << std::chrono::duration<float>(std::chrono::steady_clock::now() - began).count() << " s\n";
    }

    // Waits for the ground the cover grows on (called at the end of the load, still under the loading screen).
    void settle() {
        if (!growing.valid()) return;
        try { field.emplace(growing.get()); std::cout << "PLANTS " << static_cast<float>(field->memory()) / 1048576.f << " MB to grow on\n"; }
        catch (const std::exception& e) { std::cout << "PLANTS no growing cover: " << e.what() << '\n'; }
    }
    // The cover round the camera: cells that came near are worked out, those left behind forgotten. Once a frame, before it is drawn.
    // Past Plant Distance 1 a cell far off holds only the plants that are seen from there (reach_now): 1/4, 1/16 or 1/64 of them, and more as one comes nearer.
    void follow(const Vec3& eye) {
        const auto own = render::host_plants(); float times = render::host_plants_reach(own.distance, own.greenery); shade_times = render::host_plants_reach(own.shadow_distance, own.greenery);
        times = std::min(times, std::max(4.f / amount.reach, 1.f)); // (no step past 4 x High's distances: a blade is a pixel there, and Ultra had no room left for what grows)
        if (times != reach_now.times) unfinished = true;
        reach_now.times = times; reach_now.most = std::clamp(2.4f / amount.whole, 1.f, 2.f);
        settle();
        if (!field) return;
        const auto began = std::chrono::steady_clock::now();
        const auto away = [&](int b, int x, int z) { const float w = cell_size * static_cast<float>(blocks[b]), dx = std::max({static_cast<float>(x) * w - eye.x, 0.f, eye.x - static_cast<float>(x + 1) * w}), dz = std::max({static_cast<float>(z) * w - eye.z, 0.f, eye.z - static_cast<float>(z + 1) * w}); return std::hypot(dx, dz); };
        const auto sees = [&](int b, float order) { return band_reach[b] * reach_now.to(order); }; // m: how far off a plant of this order is still seen
        const auto all_to = [&](int b) { return std::min(band_reach[b] * times, std::max(band_reach[b], 800.f)); }; // (from there on even a bush is a pixel or two high: nothing worth its work)
        float room_left = 0.f; for (const auto& [first, count] : free_) room_left += static_cast<float>(count) / static_cast<float>(room - render::plant_list_records);
        if (starved) room_left = 0.f; // (what was asked for found no place, however much is free in pieces: the far ones give way, or the ground beside the player stays bare)
        if (times > 1.f) { // as many far off as there is room for: some more once all of them are there, fewer as soon as it gets short, little by little
            const float tail = std::clamp(reach_now.tail + (room_left < .12f ? -.008f : room_left > .20f && !unfinished ? .02f : 0.f), .35f, std::min(1.f / std::sqrt(amount.density), 1.f)); // (far off no more of them than High has: Ultra's are for where one stands)
            if (tail != reach_now.tail) unfinished = true;
            reach_now.tail = tail;
        } else reach_now.tail = .5f;
        if (!unfinished && std::hypot(eye.x - looked_from.x, eye.z - looked_from.z) < 1.5f) return;
        looked_from = eye; unfinished = false;
        bool changed = false;
        for (auto it = cells.begin(); it != cells.end();)
            if (const auto [b, x, z] = it->first; away(b, x, z) > all_to(b) + cell_size) { if (it->second.count) starved = false; give_back(it->second.first, it->second.count); it = cells.erase(it); changed = true; } else ++it;
        static thread_local std::vector<std::tuple<float, int, int, int>> wanted;
        wanted.clear();
        for (int b = 0; b < static_cast<int>(bands.size()); ++b) {
            if (!(band_reach[b] > 0.f)) continue;
            const float w = cell_size * static_cast<float>(blocks[b]), last = all_to(b);
            const auto of = [&](float at) { return static_cast<int>(std::floor(at / w)); };
            const int n = static_cast<int>(std::ceil(last / w)) + 1;
            for (int x = std::max(of(eye.x) - n, of(ground_box[0])); x <= std::min(of(eye.x) + n, of(ground_box[2])); ++x) for (int z = std::max(of(eye.z) - n, of(ground_box[1])); z <= std::min(of(eye.z) + n, of(ground_box[3])); ++z) {
                const float a = away(b, x, z);
                if (a >= last + cell_size * .5f) continue;
                const auto it = cells.find({b, x, z}); const float share = it == cells.end() ? 0.f : it->second.share, to = share > 0.f ? sees(b, share) : last;
                if (share < 1.f && a < to + cell_size * .5f) { if (!starved) wanted.emplace_back(share > 0.f || a > 60.f ? a - to : a - 1e5f, b, x, z); } // (new, those round the camera first; or too few in it by now)
                else if (times > 1.f && room_left < .20f && share > .04f && it->second.count && a - 2.f * cell_size > sees(b, share * .25f)) wanted.emplace_back(1e6f - a, b, x, z); // (more in it than are seen: its room is needed)
            }
        }
        std::sort(wanted.begin(), wanted.end());
        // a few a frame as one skates (they come in beyond the range, where nothing of them is seen yet); after a jump to another place as many as 4 ms allow
        static thread_local std::vector<CoverPlant> grown, some;
        for (std::size_t k = 0; k < wanted.size(); ++k) {
            const auto [a, b, x, z] = wanted[k];
            if (k >= (b == 3 ? 1u : 2u) && ((k >= 4 && a > -.3f * band_reach[b] && wanted.size() < 64) || std::chrono::steady_clock::now() - began > std::chrono::milliseconds(4))) { unfinished = true; break; }
            Kept& cell = cells[{b, x, z}];
            float share = 1.f; if (times > 1.f) while (share > .04f && away(b, x, z) - cell_size > sees(b, share * .25f)) share *= .25f;
            changed = true;
            grown.clear();
            for (int i = 0; i < blocks[b] * blocks[b]; ++i) {
                field->cell(x * blocks[b] + i % blocks[b], z * blocks[b] + i / blocks[b], some, b ? bands[b - 1] : -1.f, bands[b]);
                grown.insert(grown.end(), some.begin(), some.end());
            }
            std::map<std::uint32_t, std::vector<Standing>> by_model;
            for (const auto& p : grown) {
                const Model& m = *cover_models[p.model];
                if ((m.kind == LAWN && !grounds[p.material].blades) || avoided(p.x, p.y, p.z)) continue;
                by_model[p.model].push_back({&m, p.x, p.y - (m.kind == BUSH ? .05f * p.scale : m.kind == LAWN ? 0.f : .006f), p.z, p.yaw, p.scale, p.order, cover_ranges[p.model], {p.up[0], p.up[1], p.up[2]}, {p.uv[0], p.uv[1], p.light[0], p.light[1]}, grounds[p.material].blades, m.kind == LAWN ? 1.f : ground_sun(p.material, p.light, {p.up[0], p.up[1], p.up[2]}, p.x, p.z)});
            }
            std::uint32_t count = 0; std::vector<std::uint32_t> there; // (of each model, before the share)
            for (auto& [m, all] : by_model) {
                std::sort(all.begin(), all.end(), [](const Standing& p, const Standing& q) { return p.order < q.order; });
                const float n = static_cast<float>(all.size());
                for (std::size_t i = 0; i < all.size(); ++i) all[i].order = (static_cast<float>(i) + .5f) / n; // (evenly: choose_plants counts on it)
                there.push_back(static_cast<std::uint32_t>(all.size()));
                all.erase(std::partition_point(all.begin(), all.end(), [&](const Standing& p) { return p.order < share; }), all.end());
                count += static_cast<std::uint32_t>(all.size());
            }
            const bool fits = count <= cell.count; // (into its own old place; else that stays until there is another)
            if (fits && cell.count) { give_back(cell.first, cell.count); starved = false; }
            const auto first = count ? take_room(count) : 0u;
            if (first == ~0u) { // tried again as soon as another cell has given its place back
                if (!full) std::cout << "PLANTS no room for more ground plants: some cells stay bare for now\n";
                full = starved = unfinished = true; if (!(cell.share > 0.f)) cells.erase({b, x, z}); break;
            }
            if (!fits) give_back(cell.first, cell.count);
            cell.first = first; cell.count = count; cell.share = by_model.empty() ? 1.f : share; cell.parts.reset();
            if (!count) continue;
            std::vector<std::uint32_t> words; words.reserve(std::size_t{count} * 16); std::vector<render::PlantPart> parts_here;
            for (std::size_t i = 0; auto& [m, all] : by_model) {
                const auto n = there[i++]; if (all.empty()) continue;
                parts_here.push_back(part_of(all, first * 16, words)); parts_here.back().of = n;
            }
            cell.parts = std::make_shared<const std::vector<render::PlantPart>>(std::move(parts_here));
            waiting_records.emplace_back(first, std::move(words));
        }
        if (!changed) return;
        std::vector<std::shared_ptr<const std::vector<render::PlantPart>>> all; all.reserve(cells.size()); // (their lists, not a copy of some 20000 parts: 3 ms each time)
        for (const auto& [k, cell] : cells) if (cell.parts) all.push_back(cell.parts);
        waiting_parts = std::move(all);
    }
    // What follow() changed, given to the renderer when no frame is being drawn: the frame before is drawn on its own thread, from the same lists.
    void hand_over(render::VulkanRenderer& renderer) {
        renderer.set_plant_reach(reach_now, shade_times);
        for (auto& [first, words] : waiting_records) renderer.write_plant_records(first, std::move(words));
        waiting_records.clear();
        if (waiting_parts) { renderer.set_ground_plants(std::move(*waiting_parts)); waiting_parts.reset(); }
    }
    void forget() { cells.clear(); waiting_records.clear(); waiting_parts.reset(); starved = false; unfinished = true; free_ = {{cover_first, room - render::plant_list_records}}; } // (the map was uploaded anew: nothing of the cover is on the card)

private:
    std::pair<std::size_t, std::size_t> load_pack(assets::SkateMap& map, const std::filesystem::path& path) { // -> materials before the pack's, bytes of its pictures
        Bytes in;
        {
            skate3::io::ifstream f(path, std::ios::binary);
            if (!f) throw std::runtime_error("no plants.bin in the folder");
            std::error_code e; const auto size = skate3::io::file_size(path, e);
            if (e || size > (1u << 30)) throw std::runtime_error("plants.bin: over 1 GiB");
            in.b.resize(static_cast<std::size_t>(size));
            if (!f.read(in.b.data(), static_cast<std::streamsize>(size))) throw std::runtime_error("plants.bin ends early");
        }
        if (std::memcmp(in.take(4), "S3TT", 4) != 0 || in.word() != 3u) throw std::runtime_error("plants.bin: another format");
        const auto texture_base = static_cast<std::uint32_t>(map.textures.size()), material_base = static_cast<std::uint32_t>(map.materials.size());
        std::size_t texture_bytes = 0;
        for (auto n = in.word(); n; --n) {
            assets::SkateTexture t;
            t.name = "grown_plants:" + in.text();
            t.width = in.word(); t.height = in.word();
            if (!t.width || !t.height || t.width > 4096 || t.height > 4096) throw std::runtime_error("plants.bin: a picture's size");
            const std::size_t size = std::size_t{t.width} * t.height * 4;
            const auto* p = reinterpret_cast<const std::uint8_t*>(in.take(size));
            t.rgba.assign(p, p + size);
            texture_bytes += size + size / 3; // (with its mips)
            map.textures.push_back(std::move(t));
        }
        const auto material_count = in.word();
        for (std::uint32_t i = 0; i < material_count; ++i) {
            assets::SkateMaterial m;
            m.name = "grown_plants:" + in.text();
            m.colour = {1.f, 1.f, 1.f};
            m.roughness = .85f;
            const auto colour = in.word(), bumps = in.word(); // (one-based)
            if (!colour || !bumps || std::max(colour, bumps) > map.textures.size() - texture_base) throw std::runtime_error("plants.bin: a material without its picture");
            m.textures[0] = texture_base + colour;
            m.host_plant_normal = texture_base + bumps;
            m.host_plant = in.word();
            m.host_plant_season = in.word();
            m.alpha_mode = m.host_plant == 1u || m.host_plant == 5u ? 1u : 0u;
            m.alpha_cutoff = in.real();
            m.host_sun_lit = true; // lit live by the world's sun and sky: no baked light of its own
            map.materials.push_back(std::move(m));
        }
        for (auto n = in.word(); n; --n) {
            const auto name = in.text();
            auto& m = models[name];
            m.kind = in.word(); m.whole_to = in.real(); m.height = in.real();
            m.desert = m.kind == TREE && std::ranges::any_of(std::array{"cactus", "ocotillo", "yucca", "agave"}, [&](const char* k) { return name.starts_with(k); });
            m.on_hedge = m.kind == BUSH && name.find("_tuft") != std::string::npos; m.on_top = m.on_hedge && name.ends_with("_top"); m.hangs = m.on_hedge && name.find("_hang_tuft") != std::string::npos;
            if (m.kind > TALL) throw std::runtime_error("plants.bin: the kind of " + name);
            const auto rows = in.word();
            m.table = static_cast<std::uint32_t>(records.size());
            for (std::uint32_t k = 0; k < rows * 8; ++k) records.push_back(in.word());
            if (!(m.whole_to >= 0.f && m.whole_to <= 1e5f && m.height >= 0.f && m.height <= 1e3f)) throw std::runtime_error("plants.bin: the size of " + name);
            const auto v = in.word(), k = in.word();
            if (std::size_t{v} * sizeof(assets::SkateVertex) + std::size_t{k} * 4 > in.b.size() - in.at) throw std::runtime_error("plants.bin ends early");
            const auto base = static_cast<std::uint32_t>(vertices.size());
            m.first = static_cast<std::uint32_t>(indices.size());
            vertices.resize(base + std::size_t{v}); indices.resize(m.first + std::size_t{k});
            std::memcpy(vertices.data() + base, in.take(std::size_t{v} * sizeof(assets::SkateVertex)), std::size_t{v} * sizeof(assets::SkateVertex));
            std::memcpy(indices.data() + m.first, in.take(std::size_t{k} * 4), std::size_t{k} * 4);
            for (std::size_t i = m.first; i < indices.size(); ++i) { if (indices[i] >= v) throw std::runtime_error("plants.bin: an index past its vertices"); indices[i] += base; }
            for (std::size_t i = base; i < vertices.size(); ++i) {
                auto& x = vertices[i];
                if (!(std::max({std::abs(x.position[0]), std::abs(x.position[1]), std::abs(x.position[2])}) <= 1e3f) || !(x.lightmap_uv[0] >= 0.f && x.lightmap_uv[0] <= 65535.f) || x.material > material_count || (m.kind == LAWN) != (x.material == 0u) || (static_cast<std::uint32_t>(x.lightmap_uv[0]) & 255u) > rows || (static_cast<std::uint32_t>(x.lightmap_uv[0]) >> 8) > rows)
                    throw std::runtime_error("plants.bin: a vertex of " + name);
                if (x.material) x.material += material_base; // (a lawn blade's: at the end, once the lawns are known)
                m.wide = std::max(m.wide, std::hypot(x.position[0], x.position[2]));
            }
            render::PlantSteps s{}; // the triangles are sorted by the order their vertices go in
            std::size_t t = m.first;
            for (std::size_t i = 0; i < s.size(); ++i) {
                const auto order = [&](std::size_t q) { return std::min({vertices[indices[q]].lightmap_uv[1], vertices[indices[q + 1]].lightmap_uv[1], vertices[indices[q + 2]].lightmap_uv[1]}); };
                while (t + 2 < indices.size() && (i == 64 || order(t) <= static_cast<float>(i) / 64.f)) t += 3;
                s[i] = static_cast<std::uint32_t>(t - m.first);
            }
            m.steps = static_cast<std::uint32_t>(steps.size());
            steps.push_back(s);
        }
        for (auto& [name, m] : models) {
            if (const auto it = models.find(name + "_far"); it != models.end()) { m.far_first = it->second.first; m.far_count = steps[it->second.steps][64]; m.wide = std::max(m.wide, it->second.wide); }
            else if (m.kind == TREE && !name.ends_with("_far")) throw std::runtime_error("plants.bin: no far stand-in of " + name);
            else if (m.kind == BUSH && !m.on_hedge) m.whole_to *= 2.5f; // (not the leafy layer on the hedges: they look the same without it from afar)
            m.number = static_cast<std::uint32_t>(standing.models.size());
            standing.models.push_back({m.first, m.steps, m.far_first, m.far_count, m.kind == SMALL ? .35f : .03f, m.kind <= BUSH && !m.on_hedge, m.kind == TREE ? 3.5f : 3.f});
        }
        records.resize((records.size() + 15) / 16 * 16);
        return {material_base, texture_bytes};
    }
};
} // namespace skate3::viewer::grown_plants
