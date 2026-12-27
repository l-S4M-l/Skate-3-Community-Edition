// SPDX-License-Identifier: GPL-3.0-only
// ==== HUD Style ==== the HUD game the mod asks for (hud_style.hpp).
#include "skate3/assets/hud_style.hpp"
#include "skate3/assets/apt_renderer.hpp"
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/rx2_ui_textures.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/skate2_data.hpp"
#include "skate3/assets/skate2_world.hpp"
#include <algorithm>
#include <cstring>
#include <optional>
#include <stdexcept>

namespace skate3::assets {
namespace {
HudStyleRequest& state() { static HudStyleRequest s; return s; }
} // namespace

const HudStyleRequest& hud_style_request() { return state(); }
void set_hud_style(HudGame game) {
    auto& s = state();
    if (s.game == game) return;
    s.game = game;
    ++s.revision;
}

bool hud_game_available(HudGame game) {
    // looked up once (Skate 1's disc image is mounted by the lookup)
    static std::optional<bool> skate2, skate1;
    switch (game) {
    case HudGame::skate2:
        if (!skate2) skate2 = find_skate2_data().has_value();
        return *skate2;
    case HudGame::skate1:
        if (!skate1) skate1 = find_skate1_data().has_value();
        return *skate1;
    default: return true;
    }
}

const char* hud_game_name(HudGame game) {
    switch (game) {
    case HudGame::skate2: return "Skate 2";
    case HudGame::skate1: return "Skate 1";
    default: return "Skate 3";
    }
}

std::vector<HudFont> read_skate1_fonts(const std::filesystem::path& data_dir) {
    // RECOVERED: the table at 0x8309A8A0 of Skate 1's default.xex: file, the movies' name, scale, offsets (all of them draw one line)
    struct Row { const char *file, *name; float scale, x, y; };
    // Left out: bitkitbold, indytype and tradebld (8 bits a texel), which no movie shown here uses.
    static constexpr Row rows[] = {{"indytype_stroke", "NewCourierBlotStroke", 0.0253f, -0.0138f, -1.0784f}, {"tradebldstroke", "TradeBld Stroke", 0.0253f, 0.f, 0.f},
                                   {"skatemonospaced", "Skate Monospaced Numbers", 0.0253f, 0.f, 0.f}};
    const BigArchive archive(data_dir / "big" / "miscboot.big");
    std::vector<HudFont> fonts;
    for (const auto& row : rows) {
        const auto fail = [&](const char* what) { throw std::runtime_error(std::string("Skate 1 font ") + row.file + ": " + what); };
        const auto* entry = archive.find(std::string("data/fonts/") + row.file + ".gfn");
        if (!entry) fail("not on the disc");
        const auto bytes = archive.read(*entry);
        const auto u16 = [&](std::size_t at) { if (at + 2 > bytes.size()) fail("cut short"); return static_cast<std::uint32_t>(bytes[at] << 8 | bytes[at + 1]); };
        const auto u32 = [&](std::size_t at) { return u16(at) << 16 | u16(at + 2); };
        if (bytes.size() < 0x80 || std::memcmp(bytes.data(), "FntG", 4) != 0) fail("no FntG");
        HudFont font{row.name, {}, {row.scale, row.scale, row.x, row.y, true}, {}};
        // 12 bytes a glyph: character, width, height, u, v, advance, x, y (from the baseline)
        const std::size_t count = u16(10), glyphs = u32(0x14), shape = u32(0x1C);
        for (std::size_t i = 0; i < count; ++i) {
            const auto at = glyphs + i * 12;
            u32(at + 8);
            const auto code = static_cast<std::uint16_t>(u16(at));
            font.metrics.character_map[code] = code;
            font.metrics.glyphs[code] = {static_cast<float>(bytes[at + 2]), static_cast<float>(bytes[at + 3]), static_cast<float>(u16(at + 4)), static_cast<float>(u16(at + 6)),
                                         static_cast<float>(bytes[at + 8]), static_cast<float>(static_cast<std::int8_t>(bytes[at + 9])), static_cast<float>(static_cast<std::int8_t>(bytes[at + 10]))};
        }
        font.metrics.ascent = font.metrics.line_height = font.metrics.size = 1.f / row.scale; // the text's height, in the font's pixels
        // The picture: a 16-byte head (its kind, width and height), then blocks of 4 x 4 texels, row by row, 4 bits each A, R, G, B.
        const std::uint32_t width = u16(shape + 4), height = u16(shape + 6);
        const std::size_t texels = shape + 16;
        if (bytes[shape] != 0x15 || !width || !height || width % 4 || height % 4 || width > 4096 || height > 4096) fail("an unknown kind of picture");
        if (texels + std::size_t{width} * height * 2 > bytes.size()) fail("cut short");
        font.atlas.name = std::string("skate1_") + row.file;
        font.atlas.width = width, font.atlas.height = height;
        font.atlas.rgba.resize(std::size_t{width} * height * 4);
        for (std::uint32_t y = 0; y < height; ++y)
            for (std::uint32_t x = 0; x < width; ++x) {
                auto* out = font.atlas.rgba.data() + (std::size_t{y} * width + x) * 4;
                const auto v = u16(texels + (std::size_t{y / 4} * width * 4 + (x / 4) * 16 + (y % 4) * 4 + x % 4) * 2);
                for (unsigned k = 0; k < 4; ++k) out[k] = static_cast<std::uint8_t>((v >> (k == 3 ? 12 : 8 - 4 * k) & 15u) * 17);
            }
        fonts.push_back(std::move(font));
    }
    return fonts;
}

std::vector<HudFont> read_skate2_fonts(const std::filesystem::path& data_dir) {
    const auto vault = skate2_vault(data_dir);
    const BigArchive archive(data_dir / "big" / "miscboot.big");
    std::vector<HudFont> fonts;
    for (const auto& row : vault->collections()) {
        if (row.class_key != attrib_hash64("fe_fonts")) continue;
        const auto value = [&](std::string_view field) -> const AttribValue* { const auto f = vault->resolve_field(row, field); return f ? f->value : nullptr; };
        const auto *name = value("AptName"), *file = value("FileName"), *sx = value("ScaleX"), *sy = value("ScaleY"), *ox = value("OffsetX"), *oy = value("OffsetY");
        if (!name || !file || !sx || !sy || !ox || !oy || !name->is_text() || !file->is_text() || name->text().empty()) continue;
        const std::string path = "data/fe/fonts/" + std::string(file->text());
        const auto *metrics = archive.find(path + ".bmpFont"), *picture = archive.find(path + ".rx2");
        if (!metrics || !picture) continue; // a row the disc has no font for
        auto atlases = decode_rx2_ui_textures(archive.read(*picture), path + ".rx2");
        if (atlases.empty()) throw std::runtime_error("Skate 2 font " + path + ": no picture");
        fonts.push_back({std::string(name->text()), parse_apt_bitmap_font(archive.read(*metrics)), {sx->as_float(), sy->as_float(), ox->as_float(), oy->as_float()}, std::move(atlases.front())});
        fonts.back().atlas.name = "skate2_" + std::string(file->text());
    }
    if (fonts.empty()) throw std::runtime_error("Skate 2's fonts are not on the disc");
    return fonts;
}

void tilt_skate2_hud(std::string_view source, std::vector<render::UiVertex>& vertices, std::size_t first, double edge_offset) {
    static constexpr std::string_view left[] = {"hud2/trickdisplay2.apt", "hud2/hudabd.apt", "hud2/hud_online_eventlog2.apt"};
    static constexpr std::string_view right[] = {"hud2/hudobjective2.apt", "hud2/leaderboardhud.apt", "hud2/hudtutorial.apt", "hud2/dpo.apt",
                                                 "hud2/hudonlinevoting.apt"};
    const auto is = [&](std::string_view movie) { return source.ends_with(movie); };
    const float side = std::ranges::any_of(left, is) ? 1.f : std::ranges::any_of(right, is) ? -1.f : 0.f;
    if (side == 0.f) return;
    const float x_scale = render::frame_x_scale(apt_screen());
    // HOST: on a screen wider than 16:9 the movie moves itself out by a negative offset (left ones add it, right ones take it away); it is
    // turned where a 16:9 screen has it, or the outer edge would come too near and leave the screen.
    const float moved = side * std::min(0.f, static_cast<float>(edge_offset));
    for (std::size_t i = first; i < vertices.size(); ++i) {
        auto& v = vertices[i];
        const float x = v.position[0] / x_scale * 640.f - moved;                  // stage units from the middle
        const float distance = std::max(624.f + side * .19509032f * x, 1.f);      // sin 11.25; never behind the eye
        const float shrink = 540.f / distance;
        v.position[0] = (x * .98078528f * shrink + moved) / 640.f * x_scale;       // cos 11.25
        v.position[1] *= shrink;
        v.w = distance / 624.f;
    }
}

} // namespace skate3::assets
