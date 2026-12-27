// SPDX-License-Identifier: GPL-3.0-only
// ==== hdr ==== (research/HDR_OUTPUT.md) The HDR picture's maths. Float functions only, so tests/rendering/hdr_tests.cpp compiles
// these same lines as C++: one source, no copy to drift.
// "Encoded" is the game's own picture value: 1 = white. Above 1 is what its output clamp cuts off: the tone curve ends at 0.997 and
// the final x 1.41 (bloom.frag stage 5, RECOVERED) takes that to 1.4058.
const float hdr_gamma = 2.2;
const float hdr_encoded_top = 1.4058;
// Skate 3's tone curve squeezes a highlight's light into 1 .. 1.4058. Undone (from white on, along the curve's own slope there), its end
// is 3.148 x white where the plain gamma gives 2.116: 1 + 0.488.
const float hdr_light_top = 3.148;
const float hdr_shoulder = 0.488;

// What every channel of a pixel is multiplied by (encoded), from its brightest channel: 1 up to white, so nothing the SDR picture shows
// changes; above, the light the tone curve squeezed. The 4th power keeps the slope finite at the top (the exact inverse's is not).
float hdr_highlight(float brightest) {
    if (brightest <= 1.0) return 1.0;
    float t = min((brightest - 1.0) / (hdr_encoded_top - 1.0), 1.0);
    return pow(1.0 + hdr_shoulder * t * t * t * t, 1.0 / hdr_gamma);
}
// ==== Classic Look ==== what a graded colour is multiplied by for a scene pixel this bright: the whole colour, not each channel's own part over
// white (one channel alone is over it in a blue sky or a leaf, and lit up as coloured bands), and the more so the whiter it shows.
float hdr_gain(float brightest, float least) { return 1.0 + max(brightest * hdr_highlight(brightest) - 1.0, 0.0) * least; }
// Light in units of white -> what a screen of `peak` (same units) shows: untouched up to white, then eased so hdr_light_top meets the peak.
// A peak above hdr_light_top changes nothing (no stretch).
float hdr_to_screen(float light, float peak) {
    if (light <= 1.0 || peak <= 1.0 || peak >= hdr_light_top) return min(light, max(peak, 1.0));
    float y = (light - 1.0) / (peak - 1.0), top = (hdr_light_top - 1.0) / (peak - 1.0);
    return min(1.0 + (peak - 1.0) * y * (1.0 + y / (top * top)) / (1.0 + y), peak);
}
// SMPTE ST 2084 (PQ): nits -> the HDR10 signal 0..1.
float hdr_pq(float nits) {
    float y = pow(clamp(nits / 10000.0, 0.0, 1.0), 0.1593017578125);
    return pow((0.8359375 + 18.8515625 * y) / (1.0 + 18.6875 * y), 78.84375);
}
