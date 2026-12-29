// ==== picture bloom ==== the Graphics Overhaul's Bloom: its chain (render/picture_bloom.hpp) and the shader's own maths
// (renderer/shaders/picture_bloom.glsl, compiled here as C++). No GPU. research/OVERHAUL_BLOOM.md
#include "skate3/render/picture_bloom.hpp"
#include <cstdio>
#include <cstdlib>
#pragma warning(disable : 4244 4305) // GLSL's literals carry no f: they are doubles here
namespace {
using std::pow;
using std::sqrt;
float min(float a, float b) { return a < b ? a : b; }
float max(float a, float b) { return a > b ? a : b; }
#include "../../renderer/shaders/picture_bloom.glsl"

int checks = 0;
void require(bool ok, const char* what) { ++checks; if (!ok) { std::printf("FAILED: %s\n", what); std::exit(1); } }
// The height (share of the picture's) inside which half of the glow's weight lies.
float half_width(const skate3::render::PictureBloomLevels& l, std::uint32_t height) {
    float sum = 0.f, last = 0.f;
    for (std::size_t i = 0; i < l.count; ++i) {
        const float size = static_cast<float>(height) / static_cast<float>(l.level[i].height) / static_cast<float>(height);
        if (sum + l.level[i].weight >= .5f) return last + (size - last) * (.5f - sum) / l.level[i].weight;
        sum += l.level[i].weight;
        last = size;
    }
    return last;
}
} // namespace

int main() {
    using namespace skate3::render;
    // to light and back: every 8-bit value of the scene comes out as it went in, brighter in is brighter out, white is where the last colour step puts it
    float before = -1.f;
    for (int i = 0; i <= 254; ++i) {
        const float shown = static_cast<float>(i) / 255.f, light = picture_bloom_light(shown);
        require(std::lround(picture_bloom_shown(light) * 255.f) == i, "a scene value survives the way to light and back");
        require(light > before && light >= 0.f && light <= 1.f, "light rises with the scene's value, within the tone curve");
        before = light;
    }
    require(picture_bloom_light(1.f) == 1.f && picture_bloom_shown(5.f) <= 1.f, "the tone curve's end holds");
    require(std::fabs(picture_bloom_light(1.f / 1.41f) - picture_bloom_white) < .002f, "white on screen (x 1.41) is picture_bloom_white");
    // what spreads: nothing in the dark, little at white, never less for more light
    before = 0.f;
    for (int i = 0; i <= 100; ++i) {
        const float share = picture_bloom_share(static_cast<float>(i) / 100.f);
        require(share >= before, "a brighter pixel never spreads a smaller share");
        before = share;
    }
    require(picture_bloom_share(.07f) == 0.f && picture_bloom_share(picture_bloom_white) > .15f && picture_bloom_share(picture_bloom_white) < .3f && picture_bloom_share(1.f) >= 1.f,
            "shade keeps its light, a white wall or sign gives a little, the sun all of it");
    // the glow's own limit: a faint one stays as it is, more light is never less glow, and a whole sky at the curve's end does not white out what is before it
    require(picture_bloom_kept(.002f) > .98f, "a faint glow is hardly held back");
    before = 0.f;
    for (int i = 0; i <= 150; ++i) {
        const float glow = static_cast<float>(i) / 100.f, kept = glow * picture_bloom_kept(glow);
        require(kept >= before && kept < .12f, "a brighter glow never adds less, and never more than its limit");
        before = kept;
    }
    require(picture_bloom_shown(.02f + before) * 1.41f < .75f, "a dark shape before the brightest sky stays readable");
    // the chain, at every size a player or Render Video has: 4:3, 16:9, ultrawide, tiny, 4 x 4K
    constexpr std::uint32_t sizes[][2] = {{640, 480}, {1280, 720}, {1920, 1080}, {2560, 1440}, {3440, 1440}, {5120, 1440}, {3840, 2160}, {15360, 8640}, {1600, 1200}, {1, 1}, {4, 900}, {33, 17}};
    for (const auto& [w, h] : sizes) {
        const auto l = picture_bloom_levels(w, h);
        float sum = 0.f;
        require(l.count >= 1 && l.count <= PictureBloomLevels::most, "the chain has a level");
        for (std::size_t i = 0; i < l.count; ++i) {
            const std::uint32_t from_w = i ? l.level[i - 1].width : w, from_h = i ? l.level[i - 1].height : h;
            require(l.level[i].width == std::max(1u, (from_w + 1) / 2) && l.level[i].height == std::max(1u, (from_h + 1) / 2), "each level is half the one before");
            require(l.level[i].weight > 0.f, "every level counts (the way up divides by it)");
            sum += l.level[i].weight;
        }
        require(std::fabs(sum - 1.f) < 1e-5f, "the weights add up to 1");
    }
    // the glow is as wide in the picture at any resolution
    const float at_1440 = half_width(picture_bloom_levels(2560, 1440), 1440);
    for (const std::uint32_t h : {720u, 1080u, 2160u, 4320u}) {
        const float at = half_width(picture_bloom_levels(h * 16 / 9, h), h);
        require(at > at_1440 * .6f && at < at_1440 * 1.7f, "the glow's width does not follow the resolution");
    }
    std::printf("picture bloom: %d checks passed\n", checks);
}
