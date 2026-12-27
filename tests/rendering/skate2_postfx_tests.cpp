// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 2 effects ==== (assets/skate2_postfx.hpp) the area's blend over time and the passes' constants on made-up values; then, with the
// player's Skate 2 (SKATE2_DATA: its disc image or data folder; skipped without it), the reader and the bloom painted at places of the game's
// own location table.
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/apt_renderer.hpp"
#include "skate3/assets/hud_style.hpp"
#include "skate3/assets/rx2_world.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/skate2_postfx.hpp"
#include "skate3/assets/skate2_world.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>

using namespace skate3::assets;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) { if (!ok) ++failures, std::fprintf(stderr, "FAIL: %s\n", what.c_str()); }
bool near_to(float a, float b, float tolerance = 1e-5f) { return std::fabs(a - b) <= tolerance; }
bool same(const Skate2Bloom& a, const Skate2Bloom& b) {
    return near_to(a.threshold, b.threshold) && near_to(a.saturation, b.saturation) && near_to(a.level0, b.level0) && near_to(a.level1, b.level1);
}

constexpr std::uint32_t kWaterfront = 0x194, kDanny = 0x1AC, kNotPainted = 0x1AE; // (made-up sets below; the last region has none)
Skate2PostFx made_up() {
    Skate2PostFx fx;
    fx.blooms[attrib_hash64("bloom")] = {0.2f, 0.f, 2.f, 4.f};
    fx.blooms[attrib_hash64("bloom_waterfront")] = {0.6f, 1.f, 1.f, 2.f};
    fx.blooms[attrib_hash64("bloom_danny")] = {0.4f, 2.f, 3.f, 0.f};
    for (std::size_t i = 0; i < fx.ghosts.size(); ++i) fx.ghosts[i] = {0.1f * static_cast<float>(i), 0.2f, 0.3f, -1.f - static_cast<float>(i)};
    return fx;
}

void check_blend() {
    const auto fx = made_up();
    const Skate2Bloom start{0.2f, 0.f, 2.f, 4.f}, waterfront{0.6f, 1.f, 1.f, 2.f};
    Skate2BloomBlend blend;
    check(same(blend.update(fx, std::nullopt, 1.f / 60.f), start), "nothing painted: the default set, at once");
    check(same(blend.update(fx, kWaterfront, 0.f), start), "a new area starts from the picture there is");
    check(same(blend.update(fx, kWaterfront, 0.125f), {0.4f, 0.0625f, 1.9375f, 3.875f}), "an eighth of a second in: the threshold half way, the rest 1/16");
    check(same(blend.update(fx, kWaterfront, 0.f), {0.4f, 0.0625f, 1.9375f, 3.875f}), "a pause holds it");
    // another area on the way: from the values on screen
    check(same(blend.update(fx, kDanny, 0.25f), {0.4f, 0.0625f * 0.875f + 2.f * 0.125f, 1.9375f * 0.875f + 3.f * 0.125f, 3.875f * 0.875f}),
          "a change on the way goes on from the picture there is");
    for (int i = 0; i < 121; ++i) blend.update(fx, kDanny, 1.f / 60.f);
    check(same(blend.update(fx, kDanny, 1.f / 60.f), {0.4f, 2.f, 3.f, 0.f}), "settled after two seconds");
    blend.update(fx, kNotPainted, 5.f);
    check(same(blend.update(fx, kNotPainted, 0.f), start), "a region without a set takes the default");
    blend.update(fx, kWaterfront, 5.f);
    check(same(blend.update(fx, kWaterfront, 0.f), waterfront), "a long frame does not run past the set");
    check(same(blend.update(fx, std::nullopt, 5.f), start), "off the painted ground: the default again");
}

void check_constants() {
    const auto fx = made_up();
    const Skate2Bloom bloom{0.5f, 2.f, 1.5f, 0.75f};
    using Row = std::array<float, 4>;
    // Skate 2's own levels: its nine fetches at its own offsets (a 288th and a 72nd of the width, a 160th of the height; the small level's
    // second pass takes the offsets of its first, so they are a 72nd of the height). Its 1152 x 640 fills a 16:9 screen, ours has square
    // pixels: 648 rows for the passes across, 640 for those down.
    const auto own = skate2_post_constants(fx, bloom, 1152, 640), square = skate2_post_constants(fx, bloom, 1152, 648);
    check(own.threshold == 0.5f && own.saturation == 2.f, "the bright pass");
    check(own.level0_across.metrics == Row{288.f, 160.f, 0.f, 0.f} && square.level0_across.settings[0] == Row{1.f / 288.f, 0.f, 1.f, 4.f}, "the big level across");
    check(own.level1_across.metrics == Row{72.f, 40.f, 0.f, 0.f} && square.level1_across.settings[0] == Row{1.f / 72.f, 0.f, 1.f, 4.f}, "the small level across");
    check(own.level1_down.metrics == Row{72.f, 40.f, 0.f, 0.f} && own.level1_down.settings[0] == Row{0.f, 1.f / 72.f, 1.f, 4.f}, "the small level down");
    check(own.combine.metrics == Row{288.f, 160.f, 1.f, 0.f} && own.combine.settings[0] == Row{0.f, 1.f / 160.f, 1.f, 4.f} &&
              own.combine.settings[1] == Row{1.5f, 0.75f, 0.f, 0.f}, "the combine");
    check(own.ghosts.metrics == Row{288.f, 160.f, 2.f, 0.f} && own.ghosts.settings == fx.ghosts, "the ghosts");

    // A bigger picture: the same reach on the screen (8 of the game's texels), every texel of ours on the way taken
    for (const auto& [w, h] : {std::pair{2560u, 1440u}, std::pair{3840u, 2160u}, std::pair{1920u, 1080u}}) {
        const auto big = skate2_post_constants(fx, bloom, w, h);
        for (const auto* pass : {&big.level0_across, &big.level1_across, &big.level1_down, &big.combine}) {
            const auto& [x, y, spacing, pairs] = pass->settings[0];
            const float texels = (x * pass->metrics[0] + y * pass->metrics[1]) * spacing;
            check(texels <= 1.0001f && (spacing == 1.f || near_to(texels, 1.f, 1e-4f)), "no texel is stepped over");
            check(2.f * pairs * spacing >= 7.999f && 2.f * pairs * spacing < 10.f, "the reach");
        }
        check(big.level0_across.settings[0][0] == 1.f / 288.f, "16:9: as wide on the screen as the game's");
    }
    // 21:9: as wide in the picture as at 16:9 of the same height, not stretched with the window
    const auto wide = skate2_post_constants(fx, bloom, 3440, 1440), plain = skate2_post_constants(fx, bloom, 2560, 1440);
    check(near_to(wide.level0_across.settings[0][0] * 3440.f, plain.level0_across.settings[0][0] * 2560.f, 1e-3f), "an odd window does not stretch the glow");
    check(wide.combine.settings == plain.combine.settings, "nor its height");
    // the smallest picture still has a texel in each level
    const auto tiny = skate2_post_constants(fx, bloom, 1, 1);
    check(tiny.level1_down.metrics == Row{1.f, 1.f, 0.f, 0.f} && std::isfinite(tiny.level0_across.settings[0][0]), "a one-texel picture");
}

void check_disc(const std::filesystem::path& data) {
    const auto fx = load_skate2_postfx(data);
    // every painted region names a set, and each set can be drawn: the bright pass divides by 1 - threshold (bloom.frag's stage 0 limits it
    // to 0.1 .. 1, as both games' setters)
    Skate1ColourLayer painted(kSkate2BloomLayer);
    WorldArchive world(skate2_world_location(data));
    world.for_each_asset("Sim", 0, [&](const StreamAsset& asset) { painted.add_arena(asset.data); }, false);
    std::set<std::uint32_t> regions;
    for (const auto& tile : painted.tiles()) regions.insert(tile.keys.begin(), tile.keys.end());
    regions.erase(0); // not painted
    std::printf("Skate 2: %zu bloom sets, %zu painted tiles, %zu regions\n", fx->blooms.size(), painted.tile_count(), regions.size());
    check(painted.tile_count() > 0 && !regions.empty(), "San Vanelona has a painted bloom layer");
    for (const auto region : regions) {
        const auto name = skate2_bloom_name(region);
        const auto set = fx->blooms.find(attrib_hash64(name));
        check(!name.empty() && set != fx->blooms.end(), "a set for region " + std::to_string(region) + " " + std::string(name));
        if (set == fx->blooms.end()) continue;
        const auto& b = set->second;
        std::printf("  %-18s threshold %g saturation %g levels %g %g\n", std::string(name).c_str(), b.threshold, b.saturation, b.level0, b.level1);
        check(b.threshold > 0.f && b.threshold < 0.9f && b.level0 >= 0.f && b.level1 >= 0.f, std::string(name) + " can be drawn");
    }
    const auto& usual = fx->blooms.at(attrib_hash64("bloom"));
    std::printf("  %-18s threshold %g saturation %g levels %g %g\n", "(default) bloom", usual.threshold, usual.saturation, usual.level0, usual.level1);

    const auto locations = read_skate2_locations(world);
    struct Place { const char* locator; const char* bloom; };
    static constexpr Place places[]{{"F_WF_Waterfront", "bloom_waterfront"}, {"F_DT_Library", "bloom_financial"}, {"F_DT_Matrix", "bloom_exp5"},
                                    {"F_SH_Foundation", "bloom_soho"}, {"F_OT_Cathedral", "bloom_oldtown"}, {"F_PJ_Projects", "bloom_projects"},
                                    {"F_PJ_Slappys", "bloom_slappy"}, {"F_UR_CommunityPool", "bloom_res"}, {"F_SVM_Dam", "bloom_svm"},
                                    {"F_SVM_MegaCompound", "bloom_danny"}};
    for (const auto& p : places) {
        const auto* l = find_skate2_location(locations, p.locator);
        const auto region = l ? painted.region_at(l->transform[12], l->transform[14]) : std::nullopt;
        const auto name = region ? skate2_bloom_name(*region) : std::string_view();
        check(name == p.bloom, std::string(p.locator) + " has " + (l ? std::string(name) : "no location") + ", not " + p.bloom);
    }

    for (const auto& g : fx->ghosts) std::printf("  ghost %g %g %g scale %g\n", g[0], g[1], g[2], g[3]);
    check(std::all_of(fx->ghosts.begin(), fx->ghosts.end(), [](const auto& g) { return g[3] <= 0.f; }), "the ghosts are mirrored");
    std::printf("  lens %g %g %g, gradient %u x %u\n", fx->lens_warp[0], fx->lens_warp[1], fx->lens_warp[2], fx->vignette.width, fx->vignette.height);
    check(fx->lens_warp[0] > 0.f && fx->lens_warp[1] > 0.f && fx->lens_warp[2] > 0.f, "the lens");
    const auto& v = fx->vignette;
    check(v.width > 1 && v.rgba.size() == std::size_t{v.width} * v.height * 4, "the vignette's gradient");
    if (v.rgba.size() >= std::size_t{v.width} * 4) check(v.rgba[0] < 16 && v.rgba[(v.width - 1) * 4] > 240, "it runs from black (the corners) to white (the middle)");
}
// The HUD's own letters (hud_style.hpp read_skate2_fonts).
void check_fonts(const std::filesystem::path& data) {
    const auto fonts = read_skate2_fonts(data);
    check(std::ranges::any_of(fonts, [](const auto& f) { return f.name == "Helvetica LT Std" && f.metrics.mapped_glyph('A'); }), "the trick names' Helvetica");
    for (const auto& f : fonts) {
        std::printf("  font \"%s\" (%s, %u x %u, scale %g %g, offset %g %g)\n", f.name.c_str(), f.atlas.name.c_str(), f.atlas.width, f.atlas.height, f.layout.scale_x, f.layout.scale_y, f.layout.offset_x, f.layout.offset_y);
        const auto* g = f.metrics.mapped_glyph('1');
        check(g && g->width > 0.f && g->u + g->width <= static_cast<float>(f.atlas.width) && g->v + g->height <= static_cast<float>(f.atlas.height), f.name + ": a 1 inside its picture");
        check(f.layout.scale_x > 0.f && f.layout.scale_y > 0.f, f.name + ": a size");
    }
}
} // namespace

int main() try {
    check_blend();
    check_constants();
    if (const auto data = find_skate2_data()) check_disc(*data), check_fonts(*data);
    else std::puts("no Skate 2 data: its values are not checked");
    std::puts(failures ? "skate 2 effects: FAILED" : "skate 2 effects ok");
    return failures ? 1 : 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
