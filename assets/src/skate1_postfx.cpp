// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 effects ==== (assets/skate1_postfx.hpp)
#include "skate3/assets/skate1_postfx.hpp"

#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/park_models.hpp" // decode_named_rx2_texture
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <iterator>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace skate3::assets {
namespace {

// RECOVERED constants of default.xex (typed, as the values are the program's own, not the vault's)
constexpr float kDisplayGain = std::bit_cast<float>(0x3FB47AE1u); // 1.41: the gain every scene of the port still waits for (bloom.frag stage 5)
constexpr std::array<float, 3> kLuma{0.3f, 0.6f, 0.1f};           // 0x82147954, 0x8211DDD4, 0x82128D3C (0x8273FC10)
constexpr float kLensDouble = 2.f, kLensHalf = 0.5f;              // 0x820D209C, 0x8211E1F4 (0x827409A8)
constexpr float kTick = 1.f / 60.f;                               // 0x830B0F20 = 60 (0x826F7618)
constexpr float kLeast = 9.99999975e-05f;                         // 0x8215A238 (0x82741FE0, 0x82743600)
constexpr float kMotionGain = 45.f;                               // the blur programs' c252 / c253: 80 x 0.5625 = 45 across, 45 down
constexpr float kBloomLines = 180.f, kHalfLines = 360.f;          // 0x8273B8B0: 1/4 and 1/2 of 0x8273BAB0's 1280 x 720

[[noreturn]] void fail(const std::string& what) { throw std::runtime_error("Skate 1 effects: " + what); }

std::vector<std::uint8_t> slurp(const std::filesystem::path& path) {
    skate3::io::ifstream in(path, std::ios::binary);
    if (!in) fail("cannot open " + path.filename().string());
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

float number(std::span<const std::uint8_t> raw, std::size_t at) {
    if (at + 4 > raw.size()) fail("a value is too short");
    const auto v = std::bit_cast<float>(std::uint32_t{raw[at]} << 24 | std::uint32_t{raw[at + 1]} << 16 | std::uint32_t{raw[at + 2]} << 8 | raw[at + 3]);
    if (!std::isfinite(v)) fail("a value is not a number");
    return v;
}

// a over b, 4 x 4, column-major
using Matrix = std::array<double, 16>;
Matrix multiply(const Matrix& a, const Matrix& b) {
    Matrix out{};
    for (std::size_t column = 0; column < 4; ++column)
        for (std::size_t row = 0; row < 4; ++row)
            for (std::size_t k = 0; k < 4; ++k) out[column * 4 + row] += a[k * 4 + row] * b[column * 4 + k];
    return out;
}
std::optional<Matrix> invert(const std::array<float, 16>& matrix) {
    double m[4][8]{};
    for (std::size_t row = 0; row < 4; ++row) {
        for (std::size_t column = 0; column < 4; ++column) m[row][column] = matrix[column * 4 + row];
        m[row][4 + row] = 1.0;
    }
    for (std::size_t i = 0; i < 4; ++i) {
        std::size_t pivot = i;
        for (std::size_t row = i + 1; row < 4; ++row) if (std::fabs(m[row][i]) > std::fabs(m[pivot][i])) pivot = row;
        if (!(std::fabs(m[pivot][i]) > 1e-12)) return std::nullopt; // (also a NaN)
        std::swap_ranges(m[i], m[i] + 8, m[pivot]);
        const double scale = 1.0 / m[i][i];
        for (double& v : m[i]) v *= scale;
        for (std::size_t row = 0; row < 4; ++row)
            if (const double f = m[row][i]; row != i)
                for (std::size_t column = 0; column < 8; ++column) m[row][column] -= f * m[i][column];
    }
    Matrix out{};
    for (std::size_t row = 0; row < 4; ++row)
        for (std::size_t column = 0; column < 4; ++column) out[column * 4 + row] = m[row][4 + column];
    return out;
}

// HOST: a camera that went over 5 m or turned over 45 degrees in one step did not move there, it was put there. The game flags its cuts
// (0x824AF3C0); the callers here say `still`, and this catches the one that forgets.
bool jumped(const std::array<float, 16>& now, const Matrix& now_inverse, const std::array<float, 16>& before) {
    const auto before_inverse = invert(before);
    if (!before_inverse) return true;
    double far_apart = 0.0, facing = 0.0, a = 0.0, b = 0.0;
    for (std::size_t i = 0; i < 3; ++i) {
        // the eye is where clip x, y and w are 0 and z the near plane; the view direction is the row that gives w
        const double d = now_inverse[8 + i] * now[14] - (*before_inverse)[8 + i] * before[14];
        const double u = now[i * 4 + 3], v = before[i * 4 + 3];
        far_apart += d * d, facing += u * v, a += u * u, b += v * v;
    }
    return !(far_apart <= 25.0) || !(facing >= std::sqrt(0.5 * a * b));
}

// 0x82743600: every curve of one set read at one place. Two sets' values are blended (0x82744630) before the matrices are made of them.
struct Grade { float brightness, contrast, contrast_midpoint, greyscale, colour_intensity, red, green, blue, post_modulate, post_brightness; };
struct Values {
    Grade near_set, far_set;
    float near_distance, far_distance, bloom_threshold, bloom_low, bloom_med, grunge_radius, grunge_sharpness, grunge_x, grunge_y;
    float corner_radius, corner_sharpness;
};
Grade grade_at(const Skate1GradeCurves& s, float t) {
    return {s.brightness.at(t), s.contrast.at(t), s.contrast_midpoint.at(t), s.greyscale.at(t), s.colour_intensity.at(t),
            s.red.at(t), s.green.at(t), s.blue.at(t), s.post_modulate.at(t), s.post_brightness.at(t)};
}
Values values_at(const Skate1EffectSet& s, float t) {
    return {grade_at(s.near_set, t), grade_at(s.far_set, t), s.near_distance.at(t), s.far_distance.at(t), s.bloom_threshold.at(t), s.bloom_low.at(t),
            s.bloom_med.at(t), s.grunge_radius.at(t), 1.f / std::max(s.grunge_feather.at(t), kLeast), s.grunge_x.at(t), s.grunge_y.at(t),
            s.corner_radius.at(t), 1.f / std::max(s.corner_feather.at(t), kLeast)};
}
Values blend(const Values& so_far, const Values& next, float keep) {
    using Flat = std::array<float, sizeof(Values) / sizeof(float)>;
    static_assert(sizeof(Flat) == sizeof(Values) && std::is_trivially_copyable_v<Values>);
    auto a = std::bit_cast<Flat>(so_far);
    const auto b = std::bit_cast<Flat>(next);
    for (std::size_t i = 0; i < a.size(); ++i) a[i] = a[i] * keep + b[i] * (1.f - keep);
    return std::bit_cast<Values>(a);
}
// 0x82745928, in its order. `impact` is read at how far the pain has come (its own way only weighs it), as the game's code has it.
Values bailed(Values v, const Skate1PostFx& fx, const Skate1Bail& bail) {
    const auto way = [](const Skate1PostFx::BailPhase& phase, float at) {
        const float length = phase.to > phase.from ? phase.to - phase.from : kLeast;
        return std::isfinite(at) ? (at - phase.from) / length : 0.f;
    };
    const auto cut = [](float p) { return std::clamp(p, 0.f, 1.f); };
    const float fall = cut(way(fx.fall, bail.fall)), pain = cut(way(fx.pain, bail.pain)), impact = cut(way(fx.impact, bail.impact)), rest = way(fx.rest, bail.rest);
    v = blend(v, values_at(fx.fall, fall), fx.fall.keeps.at(fall));
    v = blend(v, values_at(fx.pain, pain), fx.pain.keeps.at(pain));
    v = blend(v, values_at(fx.impact, pain), 1.f - impact);
    return blend(v, values_at(fx.rest, cut(rest)), rest < 0.f ? 1.f : fx.rest.keeps.at(cut(rest)));
}

// 0x8273FC10: contrast about the midpoint over ((1 - greyscale) I + greyscale x luma), plus the brightness; then what the program
// multiplies and adds after it (both uploaded x post_quantize, which the program divides out again).
std::array<Skate1PostConstants::Row, 5> grade_rows(const Grade& set) {
    const float contrast = set.contrast, grey = set.greyscale;
    const float offset = set.brightness + set.contrast_midpoint * (1.f - contrast);
    std::array<Skate1PostConstants::Row, 5> rows{};
    for (std::size_t row = 0; row < 3; ++row) {
        for (std::size_t column = 0; column < 3; ++column) rows[row][column] = contrast * ((row == column ? 1.f - grey : 0.f) + grey * kLuma[column]);
        rows[row][3] = offset;
    }
    rows[3] = {set.red, set.green, set.blue, set.colour_intensity};
    rows[4] = {set.post_modulate, set.post_brightness, 0.f, 0.f};
    return rows;
}

} // namespace

float Skate1Curve::at(float t) const { // 0x823A0DF8
    if (!count) return 0.f;
    if (!(t >= x[0])) return y[0];
    for (std::size_t i = 1; i < count; ++i)
        if (t < x[i]) return x[i] > x[i - 1] ? y[i - 1] + (y[i] - y[i - 1]) / (x[i] - x[i - 1]) * (t - x[i - 1]) : y[i];
    return y[count - 1];
}

std::shared_ptr<const Skate1PostFx> load_skate1_postfx(const std::filesystem::path& data) {
    const auto vlt = slurp(data / "db" / "skater.vlt"), bin = slurp(data / "db" / "skater.bin");
    const auto db = AttribDatabase::load(vlt, bin, vlt, bin);
    const auto collection = [&](std::uint64_t class_key, std::string_view name) -> const AttribCollection& {
        const auto* c = db.find_collection(class_key, attrib_hash64(name));
        if (!c) fail("the disc has no " + std::string(name) + " values");
        return *c;
    };
    const auto raw = [&](const AttribCollection& c, std::uint64_t field) {
        const auto f = db.resolve_field(c, field);
        if (!f || !f->value) fail("no " + db.name(field));
        return f->value->raw;
    };
    const auto one = [&](const AttribCollection& c, std::uint64_t field, std::size_t at = 0) { return number(raw(c, field), at * 4); };
    const auto curve = [&](const AttribCollection& c, std::uint64_t field) { // four floats of bounds, the points' x, then their y
        const auto bytes = raw(c, field);
        Skate1Curve out;
        out.count = bytes.size() < 16 ? 0 : (bytes.size() - 16) / 8;
        if (out.count < 2 || out.count > out.x.size()) fail(db.name(field) + " is no curve");
        for (std::size_t i = 0; i < out.count; ++i) out.x[i] = number(bytes, 16 + i * 4), out.y[i] = number(bytes, 16 + (out.count + i) * 4);
        return out;
    };
    auto out = std::make_shared<Skate1PostFx>();
    auto& fx = *out;

    // Fields by name where the name is known (its hash is the field's key); the others by key, their part RECOVERED from the code that reads them.
    const auto effects = [&](const AttribCollection& row) {
        Skate1EffectSet set;
        const auto grade = [&](std::string side) {
            const auto named = [&](const char* name) { return curve(row, attrib_hash64(side + name)); };
            return Skate1GradeCurves{named("_brightness"), named("_contrast"), named("_contrast_midpoint"), named("_greyscale"), named("_colour_intensity"),
                                     named("_colour_red"), named("_colour_green"), named("_colour_blue"), named("_post_modulate"), named("_post_brightness")};
        };
        set.near_set = grade("near"), set.far_set = grade("far");
        set.near_distance = curve(row, 0x635DDCB474A62BD2ull), set.far_distance = curve(row, 0xB5B4F93006F0CCF3ull);
        set.bloom_threshold = curve(row, attrib_hash64("bloom_threshold"));
        set.bloom_low = curve(row, attrib_hash64("bloom_multiply_low")), set.bloom_med = curve(row, attrib_hash64("bloom_multiply_med"));
        set.grunge_radius = curve(row, 0x243C209107E37FFFull), set.grunge_feather = curve(row, 0x21CD1C1EC0DC365Aull);
        set.grunge_x = curve(row, 0x393B9DC1D5EB9743ull), set.grunge_y = curve(row, 0x368CA5B61D7AD150ull);
        set.corner_radius = curve(row, 0xBC7263966D44EB65ull), set.corner_feather = curve(row, 0xDFEF4595A9834D11ull); // read by 0x82743FBC, 0x8274400C
        return set;
    };
    constexpr std::uint64_t kEffects = 0x716E979EFF5B29C8ull;
    static_cast<Skate1EffectSet&>(fx) = effects(collection(kEffects, "game"));
    const auto phase = [&](const char* name) {
        const auto& row = collection(kEffects, name);
        Skate1PostFx::BailPhase out_phase;
        static_cast<Skate1EffectSet&>(out_phase) = effects(row);
        out_phase.from = one(row, 0x5AE897FB94323386ull), out_phase.to = one(row, 0xC1EBE5538308FFFDull);
        return out_phase;
    };
    const auto& control = collection(kEffects, "bail_control"); // (the impact has no curve of its own)
    fx.fall = phase("bail_fall"), fx.pain = phase("bail_pain"), fx.impact = phase("bail_impact"), fx.rest = phase("bail_rest");
    fx.fall.keeps = curve(control, 0x3046BCE7D443AC49ull), fx.pain.keeps = curve(control, 0x3E05F6E58FDD6EC8ull), fx.rest.keeps = curve(control, 0x3EC241B756BF27C9ull);

    const auto& director = collection(0x733F1FE94323D441ull, "default"); // its layout: +0x00 calm, +0x50 .. +0x60 the five rates
    fx.calm = curve(director, 0x3E39DF6292B7E56Cull), fx.wild = curve(director, 0x29D1BFA11A3F8F1Cull), fx.multiplier = curve(director, 0xEDCCDA2401EC907Cull);
    const float shared = one(director, 0xFDB038DC4F334C45ull);                  // +0x54, a factor of both ways
    fx.rise_seconds = one(director, 0x8D787A3D4439BB21ull) * shared;            // +0x60
    fx.fall_seconds = one(director, 0x631839246FF9B8BAull) * shared;            // +0x50
    fx.smoothing = one(director, 0x1AB2D6FB82A20F88ull);                        // +0x58
    fx.multiplier_smoothing = one(director, 0xF5401AA01DF58C7Full);             // +0x5C
    if (!(fx.rise_seconds > 0.f) || !(fx.fall_seconds > 0.f) || !(fx.smoothing >= 0.f && fx.smoothing <= 1.f) ||
        !(fx.multiplier_smoothing >= 0.f && fx.multiplier_smoothing <= 1.f)) fail("the director's rates are out of range");

    const auto rendering = attrib_hash64("rendering");
    const auto& lens = collection(rendering, "fisheye"); // the getters 0x827409A8 calls, in its order
    fx.lens_adjust = {kLensDouble * one(lens, 0xB98D4668E5DF201Eull), kLensDouble * one(lens, 0xE1A08E911A064E88ull)};
    fx.lens_power = {kLensHalf * one(lens, 0x4C6FDC39C7C08995ull), kLensHalf * one(lens, 0x715478E1C89B25BFull)};
    fx.lens_upscale = {kLensHalf * one(lens, 0xBD4FD11D8686A431ull), kLensHalf * one(lens, 0x5905218EC008C9CAull)};
    const float warp = one(lens, 0x13B56EFC09EF308Full);
    fx.lens_warp = {warp * one(lens, 0x59F7C644DEF5B7A8ull), warp * one(lens, 0xAF65240EB61442FDull)};
    fx.vignette = one(lens, 0x74AE1570D9E0CABBull);

    const auto& main = collection(attrib_hash64("postfx"), "main");
    const auto focus = 0xF53954F62983A1C0ull;              // the near blur's two distances (off: they are never reached), then the far's
    fx.far_blur = {one(main, focus, 2), one(main, focus, 3), kLensHalf * one(main, attrib_hash64("maxCoC"))};
    fx.blur_size = {one(main, 0xAAC73C007F343E21ull), one(main, 0xE90BC76A36076ACCull), one(main, 0xD2B132C5F4BD450Bull), one(main, 0x636016E024460B93ull)};
    const auto enable = raw(main, attrib_hash64("motion_blur_enable"));
    fx.motion_blur = !enable.empty() && enable[0] ? one(main, attrib_hash64("motion_blur_intensity")) : 0.f;
    if (!(fx.far_blur[1] > fx.far_blur[0])) fail("the far blur has no length");

    const auto& sky = collection(attrib_hash64("material_model"), "sky");
    for (std::size_t i = 0; i < 3; ++i) fx.sky_bloom[i] = one(sky, attrib_hash64("sky_bloom_intensity"), i);

    auto grunge = decode_named_rx2_texture(slurp(data / "content" / "textures" / "globaltextures.rx2"), "CoreX_Grunge.Texture");
    if (!grunge || !grunge->width || grunge->rgba.size() != std::size_t{4} * grunge->width * grunge->height) fail("the grunge picture did not decode");
    fx.grunge = std::move(*grunge);
    return out;
}

float Skate1Intensity::update(const Skate1PostFx& fx, float seconds, float speed, bool input, float multiplier) {
    if (!(seconds > 0.f)) return value();
    if (!std::isfinite(speed)) speed = 0.f;
    // 0x826F7618, a step each 1/60 s: the wildness climbs while he plays and falls while he gives no input, and lies between the two
    // curves of the speed. Closed form over the frame's time, so the frame rate does not matter.
    wildness_ = std::clamp(wildness_ + (input ? seconds / fx.rise_seconds : -seconds / fx.fall_seconds), 0.f, 1.f);
    const auto ease = [&](float& value, float target, float keep) { value = target + (value - target) * std::pow(keep, seconds / kTick); };
    ease(speed_, std::min(std::max(wildness_, fx.calm.at(speed)), fx.wild.at(speed)), fx.smoothing);
    ease(line_, fx.multiplier.at(multiplier), fx.multiplier_smoothing);
    return value();
}

Skate1PostConstants skate1_post_constants(const Skate1PostFx& fx, const Skate1PostFrame& frame) {
    const float t = frame.intensity, brightness = std::max(frame.brightness, 1e-3f), exposure = std::max(frame.exposure, 1e-3f);
    const float width = static_cast<float>(std::max(1u, frame.width)), height = static_cast<float>(std::max(1u, frame.height)), aspect = width / height;
    const auto sizes = skate1_post_sizes(frame.width, frame.height);
    Values v = values_at(fx, t);
    if (frame.bail) v = bailed(v, fx, *frame.bail);
    Skate1PostConstants c;
    c.scene = {kDisplayGain, 1.f / brightness, frame.tone_curve ? 1.f : 0.f, frame.hdr ? 1.f : 0.f};
    if (frame.bloom) c.bloom = {v.bloom_threshold, v.bloom_low, v.bloom_med, 0.f};
    c.bloom[3] = frame.scene_weight ? 1.f : 0.f;
    for (std::size_t i = 0; i < 3; ++i) c.sky[i] = fx.sky_bloom[i] / (exposure * brightness);
    c.sky[3] = std::ceil(height / static_cast<float>(sizes.bloom0[1]));
    c.bloom_step = {1.f / (kBloomLines * aspect), 1.f / kBloomLines, 4.f / (kBloomLines * aspect), 4.f / kBloomLines};
    c.near_set = grade_rows(v.near_set), c.far_set = grade_rows(v.far_set);
    c.distance = {v.near_distance, v.far_distance, 0.f, frame.skater_mark ? 1.f : 0.f};
    c.lens = {fx.lens_adjust[0], fx.lens_adjust[1], fx.lens_power[0], fx.lens_power[1]};
    c.lens_scale = {fx.lens_upscale[0], fx.lens_upscale[1], fx.lens_warp[0], fx.lens_warp[1]};
    c.grunge = {v.grunge_x, v.grunge_y, v.grunge_radius, v.grunge_sharpness};
    c.finish = {fx.vignette, frame.colour_cube ? 1.f : 0.f, v.corner_radius, v.corner_sharpness};
    for (std::size_t i = 0; i < 3; ++i) c.killed_it[i][i] = 1.f;
    for (std::size_t i = 0; i < 4; ++i) c.reproject[i * 5] = 1.f;

    // the blurs need the camera: its near plane turns depth into metres (clip z is the near plane, camera.cpp perspective_reverse_z)
    const auto inverse = invert(frame.view_projection);
    if (!inverse || !(frame.view_projection[14] > 0.f)) return c;
    c.distance[2] = frame.view_projection[14];
    const float reach = std::clamp((exposure - fx.blur_size[2]) / std::max(fx.blur_size[3] - fx.blur_size[2], kLeast), 0.f, 1.f);
    c.blur = {fx.far_blur[0], 1.f / (fx.far_blur[1] - fx.far_blur[0]), frame.far_blur ? fx.far_blur[2] : 0.f, 0.f};
    c.blur_step = {1.f / (kHalfLines * aspect), 1.f / kHalfLines, fx.blur_size[0] + std::max(fx.blur_size[1] - fx.blur_size[0], kLeast) * reach, 0.f};
    if (frame.motion_blur && frame.skater_mark && !frame.still && frame.previous_seconds > 0.f && !jumped(frame.view_projection, *inverse, frame.previous_view_projection)) {
        Matrix before{};
        std::copy(frame.previous_view_projection.begin(), frame.previous_view_projection.end(), before.begin());
        const auto reproject = multiply(before, *inverse);
        for (std::size_t i = 0; i < 16; ++i) c.reproject[i] = static_cast<float>(reproject[i]);
        c.blur[3] = kMotionGain * fx.motion_blur * kTick / frame.previous_seconds; // the motion of one 1/60 s step, whatever lies between the cameras
    }
    c.blur_step[3] = c.blur[2] > 0.f || c.blur[3] > 0.f ? 1.f : 0.f;
    return c;
}

Skate1PostSizes skate1_post_sizes(std::uint32_t width, std::uint32_t height) {
    const auto block = std::max(1u, static_cast<std::uint32_t>(std::lround(static_cast<float>(height) / kBloomLines)));
    const auto part = [](std::uint32_t whole, std::uint32_t by) { return std::max(1u, whole / by); };
    return {{part(width, block), part(height, block)}, {part(width, block * 4), part(height, block * 4)}, {std::max(1u, (width + 1) / 2), std::max(1u, (height + 1) / 2)}};
}

} // namespace skate3::assets
