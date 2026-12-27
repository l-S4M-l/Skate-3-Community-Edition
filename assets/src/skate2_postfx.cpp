// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 2 effects ==== (assets/skate2_postfx.hpp)
#include "skate3/assets/skate2_postfx.hpp"

#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/rx2_ui_textures.hpp"
#include "skate3/assets/skate2_data.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace skate3::assets {
namespace {

// WorldPainter::Palette::kaTOC, the bloom regions: (GUID high word, region name). RECOVERED: read from the table of the retail default.xex
// (0x820882B0, 363 entries of 24 bytes, every word once), typed in as skate2_grade.cpp's; the painted layer holds no other region.
constexpr std::pair<std::uint32_t, std::string_view> kBloomRegions[] = {
    {0x175, "bloom_exp1"}, {0x176, "bloom_exp2"}, {0x177, "bloom_exp3"}, {0x178, "bloom_exp4"}, {0x179, "bloom_exp5"},
    {0x17e, "bloom_slappy"}, {0x17f, "bloom_pj_low"}, {0x180, "bloom_default"}, {0x194, "bloom_waterfront"}, {0x195, "bloom_soho"},
    {0x196, "bloom_oldtown"}, {0x197, "bloom_financial"}, {0x198, "bloom_res"}, {0x199, "bloom_svm"}, {0x19a, "bloom_bigevent"},
    {0x19b, "bloom_projects"}, {0x1a3, "bloom_festart"}, {0x1a4, "bloom_feparty"}, {0x1a5, "bloom_feship"}, {0x1a7, "bloom_femain"},
    {0x1ac, "bloom_danny"}, {0x1ad, "bloom_pure"}, {0x1ae, "bloom_70s"},
};

[[noreturn]] void fail(const std::string& what) { throw std::runtime_error("Skate 2 effects: " + what); }

float number(std::span<const std::uint8_t> raw, std::size_t at) {
    if (at + 4 > raw.size()) fail("a value is too short");
    const auto v = std::bit_cast<float>(std::uint32_t{raw[at]} << 24 | std::uint32_t{raw[at + 1]} << 16 | std::uint32_t{raw[at + 2]} << 8 | raw[at + 3]);
    if (!std::isfinite(v)) fail("a value is not a number");
    return v;
}

} // namespace

std::string_view skate2_bloom_name(std::uint32_t region) {
    for (const auto& [word, name] : kBloomRegions)
        if (word == region) return name;
    return {};
}

std::shared_ptr<const Skate2PostFx> load_skate2_postfx(const std::filesystem::path& data) {
    const auto vault_shared = skate2_vault(data);
    const auto& vault = *vault_shared;
    const auto post_fx = attrib_hash64("post_fx");
    const auto raw = [&](const AttribCollection& c, std::uint64_t field) {
        const auto f = vault.resolve_field(c, field);
        if (!f || !f->value) fail(vault.name(c.key) + " has no " + attrib_hex_name(field));
        return f->value->raw;
    };
    auto out = std::make_shared<Skate2PostFx>();

    // ---- the bloom sets: the default and the painted regions'
    const auto bloom = [&](std::string_view name) {
        const auto key = attrib_hash64(name);
        const auto* c = vault.find_collection(post_fx, key);
        if (!c) return false;
        const auto value = [&](std::string_view field) { return number(raw(*c, attrib_hash64(field)), 0); };
        out->blooms[key] = {value("bloom_threshold"), value("bloom_saturation"), value("bloom_1"), value("bloom_2")};
        return true;
    };
    if (!bloom("bloom")) fail("no default bloom");
    for (const auto& [word, name] : kBloomRegions)
        if (!bloom(name)) std::cout << "SKATE2_EFFECTS no set " << name << ": the default there\n";

    // ---- the ghosts, in the setter's order (0x8236dd98: the scale's sign turned, the tint as it is)
    constexpr std::uint64_t kGhosts = 0x1A4748B5DCF9E532ull; // the `post_fx` collection PostFX binds for them (0x82694d10)
    constexpr std::pair<std::uint64_t, std::uint64_t> kGhostFields[6]{
        {0x8E41240EB411C3C9ull, 0xD595E1BCCCCAE498ull}, {0xF4310B77CB1B0CFCull, 0xBB540AF88A2DDBCCull}, {0xA3F3CA8449FFC068ull, 0x36602B304C3393A9ull},
        {0xD8919CB47B54A839ull, 0x24BCB3042B34060Cull}, {0x0DB3D3533AE66235ull, 0xCEBF3C18E9C518B5ull}, {0xD2923D1320CE3600ull, 0x8ADF46AF5D76969Aull}};
    const auto* ghosts = vault.find_collection(post_fx, kGhosts);
    if (!ghosts) fail("no lens ghosts");
    for (std::size_t i = 0; i < out->ghosts.size(); ++i) {
        const auto tint = raw(*ghosts, kGhostFields[i].first);
        out->ghosts[i] = {number(tint, 0), number(tint, 4), number(tint, 8), -number(raw(*ghosts, kGhostFields[i].second), 0)};
    }

    // ---- the lens: postfx/main's fisheye warp (0x8234c5d0), the fields Skate 3's data has too (DebugViewer's lens_warp)
    const auto* lens = vault.find_collection("postfx", "main");
    if (!lens) fail("no lens");
    out->lens_warp = {number(raw(*lens, 0x03D419B25E35E90Cull), 0), number(raw(*lens, 0xC83E225B09FC3D00ull), 0), number(raw(*lens, 0xD35E9A015DF6C989ull), 0)};
    const Skate2Big boot(data / "big" / "miscboot.big");
    const auto rx2 = boot.read("data/content/textures/globaltextures.rx2");
    if (!rx2) fail("globaltextures.rx2 missing from miscboot.big");
    auto gradient = decode_rx2_texture(*rx2, "vignette_gradient.Texture");
    if (!gradient) fail("no vignette_gradient");
    out->vignette = std::move(*gradient);

    std::cout << "SKATE2_EFFECTS " << out->blooms.size() << " bloom sets, 6 lens ghosts, fisheye " << out->lens_warp[0] << ' ' << out->lens_warp[1] << ' '
              << out->lens_warp[2] << ", vignette " << out->vignette.width << " x " << out->vignette.height << '\n';
    return out;
}

void Skate2BloomBlend::Value::change(float target) { // 0x8268ef20
    begin = std::fma(1.f - lerp, begin, end * lerp);
    end = target;
    lerp = 0.f;
}

float Skate2BloomBlend::Value::update(float rate, float dt) { // 0x823c80b0
    const float next = std::fma(rate, dt, lerp);
    lerp = next - 1.f >= 0.f ? 1.f : next;
    return std::fma(1.f - lerp, begin, end * lerp);
}

Skate2Bloom Skate2BloomBlend::update(const Skate2PostFx& fx, std::optional<std::uint32_t> region, float dt) {
    static const std::uint64_t usual = attrib_hash64("bloom");
    const auto name = region ? skate2_bloom_name(*region) : std::string_view();
    const auto key = name.empty() ? usual : attrib_hash64(name);
    const auto lanes = [&](std::uint64_t k) { // a collection the vault lacks: the default's values
        const auto found = fx.blooms.find(k);
        const auto& b = found != fx.blooms.end() ? found->second : fx.blooms.at(usual);
        return std::array<float, 4>{b.threshold, b.saturation, b.level0, b.level1};
    };
    if (!key_) { // the constructor 0x8268edf0: settled on the default
        const auto start = lanes(usual);
        for (std::size_t k = 0; k < values_.size(); ++k) values_[k].begin = values_[k].end = start[k];
        key_ = usual;
    }
    if (key != *key_) {
        key_ = key;
        const auto target = lanes(key);
        for (std::size_t k = 0; k < values_.size(); ++k) values_[k].change(target[k]);
    }
    return {values_[0].update(4.f, dt), values_[1].update(0.5f, dt), values_[2].update(0.5f, dt), values_[3].update(0.5f, dt)};
}

Skate2PostConstants skate2_post_constants(const Skate2PostFx& fx, const Skate2Bloom& bloom, std::uint32_t width, std::uint32_t height) {
    // Skate 2 draws 1152 x 640, its levels 288 x 160 and 72 x 40, and blurs in shares of the picture (sampleOffsets, in uv). So the glow is as
    // wide on the screen at every resolution. HOST: off 16:9 the shares across keep the 16:9 frame's size, as the front end's blur
    // (frame_x_scale), and a level finer than the game's is blurred at every texel of its own (skate2_post.frag), not at each game texel's.
    const float w0 = static_cast<float>(std::max(1u, width / 4)), h0 = static_cast<float>(std::max(1u, height / 4));
    const float w1 = static_cast<float>(std::max(1u, width / 16)), h1 = static_cast<float>(std::max(1u, height / 16));
    const float across = width && height ? static_cast<float>(std::uint64_t{height} * 16) / static_cast<float>(std::uint64_t{width} * 9) : 1.f;
    const auto blur = [](float x, float y, float w, float h) { // x, y: one of the game's texels in uv, on a w x h level
        const float ours = std::max(1.f, x * w + y * h);       // texels of ours in it
        return std::array<float, 4>{x, y, 1.f / ours, std::ceil(4.f * ours)};
    };
    Skate2PostConstants out;
    out.threshold = bloom.threshold;
    out.saturation = bloom.saturation;
    out.level0_across.metrics = {w0, h0, 0.f, 0.f};
    out.level0_across.settings[0] = blur(across / 288.f, 0.f, w0, h0);
    out.level1_across.metrics = out.level1_down.metrics = {w1, h1, 0.f, 0.f};
    out.level1_across.settings[0] = blur(across / 72.f, 0.f, w1, h1);
    out.level1_down.settings[0] = blur(0.f, 1.f / 72.f, w1, h1); // the across pass's own shares, on 40 rows
    out.combine.metrics = {w0, h0, 1.f, 0.f};
    out.combine.settings[0] = blur(0.f, 1.f / 160.f, w0, h0);
    out.combine.settings[1] = {bloom.level0, bloom.level1, 0.f, 0.f};
    out.ghosts.metrics = {w0, h0, 2.f, 0.f};
    out.ghosts.settings = fx.ghosts;
    return out;
}

} // namespace skate3::assets
