// ==== hdr ==== render/hdr.hpp and the shaders' own maths (renderer/shaders/hdr_math.glsl, compiled here as C++): research/HDR_OUTPUT.md
#include "skate3/render/hdr.hpp"
#include <cstdio>
#include <cstdlib>
#include <vector>
#pragma warning(disable : 4244 4305) // GLSL's literals carry no f: they are doubles here
namespace {
using std::pow;
float min(float a, float b) { return a < b ? a : b; }
float max(float a, float b) { return a > b ? a : b; }
float clamp(float v, float lo, float hi) { return min(max(v, lo), hi); }
#include "../../renderer/shaders/hdr_math.glsl"

int checks = 0;
void require(bool ok, const char* what) { ++checks; if (!ok) { std::printf("FAILED: %s\n", what); std::exit(1); } }
bool near_to(float a, float b, float tolerance) { return std::fabs(a - b) <= tolerance; }
struct Format { int format, colorSpace; };
} // namespace

int main() {
    using namespace skate3::render;
    // Up to white nothing changes: the picture below it is Skate 3's own, on any screen.
    for (int i = 0; i <= 255; ++i) {
        const float c = static_cast<float>(i) / 255.f, light = std::pow(c, 2.2f);
        require(hdr_highlight(c) == 1.f, "a colour up to white is left alone");
        for (const float peak : {1.f, 1.5f, 2.5f, 10.f}) require(hdr_to_screen(light, peak) == light, "light up to white reaches the screen as it is");
    }
    // Above white: no step at white, always rising, and at the tone curve's end the light it squeezed (its own inverse, from white on).
    require(hdr_gain(.9f, .9f) == 1.f && hdr_gain(1.4f, 0.f) == 1.f && near_to(hdr_gain(1.4f, 1.f), 1.4f * hdr_highlight(1.4f), 1e-5f),
            "a graded colour: left alone up to white and where a channel is dark, a white one takes the whole highlight");
    require(near_to(hdr_highlight(1.0001f), 1.f, 1e-5f), "no step at white");
    require(near_to(std::pow(hdr_encoded_top * hdr_highlight(hdr_encoded_top), 2.2f), hdr_light_top, .01f), "the top is 3.15 x white");
    float before = 1.f;
    for (float c = 1.f; c <= hdr_encoded_top; c += .002f) {
        const float light = std::pow(c * hdr_highlight(c), 2.2f);
        require(light >= before, "brighter in, brighter out");
        before = light;
        // tone_out: encoded = 1.4058 sqrt(1 - (1 - x)^2). Its light x, scaled to meet white with the same slope:
        const auto x_of = [](float e) { const float r = e / hdr_encoded_top; return 1.f - std::sqrt(std::max(0.f, 1.f - r * r)); };
        const float exact = 1.f + 3.056f * (x_of(c) - x_of(1.f));
        require(light > exact * .94f && light < exact * 1.13f, "near the tone curve's own inverse");
    }
    // A screen's peak: reached at the top, never passed, nothing stretched on a brighter screen.
    for (const float peak : {1.2f, 2.5f, 3.f}) {
        require(near_to(hdr_to_screen(hdr_light_top, peak), peak, 1e-3f), "the brightest highlight is the screen's peak");
        require(hdr_to_screen(50.f, peak) <= peak, "never past the peak");
        before = 0.f;
        for (float l = 0.f; l < 6.f; l += .01f) { const float v = hdr_to_screen(l, peak); require(v >= before, "no step or dip"); before = v; }
    }
    require(hdr_to_screen(2.f, 10.f) == 2.f, "no stretch on a brighter screen");
    // PQ against the standard's own values (SMPTE ST 2084 / BT.2408)
    require(near_to(hdr_pq(0.f), 0.f, 1e-4f) && near_to(hdr_pq(100.f), .5081f, 5e-4f) && near_to(hdr_pq(203.f), .5806f, 5e-4f) &&
                near_to(hdr_pq(1000.f), .7518f, 5e-4f) && near_to(hdr_pq(10000.f), 1.f, 1e-4f), "PQ");
    // Levels: the user's screen (400 nits SDR white, 5300 from his Windows HDR Calibration), an HDR400 laptop, nothing known, by hand
    HdrLevels l = hdr_levels({HdrMode::automatic}, {true, 400.f, 5300.f});
    require(l.white == 400.f && l.peak == 5300.f && l.hud == 1.f, "Windows' own brightness and calibration are taken as they are");
    for (const float nonsense : {0.f, 80.f, 50000.f}) require(hdr_levels({HdrMode::automatic}, {true, 400.f, nonsense}).peak == 1000.f, "no usable peak: 1000");
    l = hdr_levels({HdrMode::automatic}, {true, 480.f, 400.f});
    require(l.white == 200.f && l.peak == 400.f, "room for highlights on a dim screen");
    l = hdr_levels({HdrMode::automatic}, {});
    require(l.white == 200.f && l.peak == 1000.f, "nothing known");
    l = hdr_levels({HdrMode::on, 300.f, 250.f, 50.f}, {true, 400.f, 600.f});
    require(l.peak == 250.f && l.white == 250.f && near_to(std::pow(l.hud, 2.2f), .5f, 1e-3f), "by hand; white never over the peak");
    l = hdr_levels({HdrMode::on, 9999.f, 99999.f, 0.f}, {});
    require(l.white == hdr_white_max && l.peak == hdr_peak_max && l.hud > .5f, "a hand-edited value stays in range");
    // When, and which format: the lists the RTX 3070 gives with Windows' HDR on and off (format / colour space)
    require(!hdr_wanted(HdrMode::off, {true}) && hdr_wanted(HdrMode::on, {}) && hdr_wanted(HdrMode::automatic, {true}) && !hdr_wanted(HdrMode::automatic, {}), "when HDR is wanted");
    const std::vector<Format> on{{44, 0}, {50, 0}, {37, 0}, {43, 0}, {97, 1000104002}, {64, 1000104008}, {64, 0}}, off{{44, 0}, {50, 0}, {37, 0}, {43, 0}, {64, 0}};
    require(hdr10_format(on.data(), on.size()) == 5, "HDR10 on an HDR screen");
    require(hdr10_format(off.data(), off.size()) == -1, "none on an SDR screen: 10 bits alone is not HDR");
    const std::vector<Format> amd{{44, 0}, {58, 1000104008}};
    require(hdr10_format(amd.data(), amd.size()) == 1, "the other channel order");
    require(hdr10_format(on.data(), 0) == -1, "an empty list");
    std::printf("hdr: %d checks\n", checks);
}
