// SPDX-License-Identifier: GPL-3.0-only
// ==== waists ==== (user 2026-12-24: "make sure all the skate 1 and 2 pants dont do that thing where they like clip on the skaters waist and u
// can see where the bottom of the torso is") Every pair of trousers of Skate 1 and Skate 2 under every kind of top, as the game builds the
// skater (CasLiveSkater), drawn from all round by a small software renderer that sorts what is seen at the waist:
//   hole  see-through between the top and the trousers, or into the body (the game draws no back faces): cm2 in the worst view
//   poke  the bare skin in front of the trousers' waistband, or the trousers in front of a top's cloth: cm2 in the worst view
//   spike how far the trousers' outline bulges out at one height over 4 cm above and below it, where it shows: mm at the worst place,
//         against the same pair under a bare torso (its own shape)
// A pair fails when, in one view, it is 10 % and some cm2 worse than the worst of Skate 3's own trousers under that top (a hole: 1 cm2 under a
// bare torso, 6 under a top; a poke: 9; --room: all of them), or bulges 6 mm more than theirs and than itself under a bare torso. (P: set
// 2026-12-25 just over what the game's own pictures, looked at one by one, passed.)
// Usage: skate3_waist_fit_tests <game data> <repo root> [options]. Without options (ctest): a bare torso in every pose and one of each kind of Skate 3's
// tops standing.
//   --kinds / --all-tops      one of each kind of top of every game / every top
//   --pants w,.. --tops w,..  those whose "<from> <name>" has one of the words ("bare": the bare torso); --belt w,..: wearing those belts
//   --body skate2|skate1  --shape thin|fat  --both-genders  --poses (crouch, push, grab, sit too)
//   --list out.tsv            every outfit's numbers and its code for --cosmetic-thumbnail-retail
//   --sheet out.ppm [--views turn/height,..] [--pose name]  the outfits drawn, a row each
//   --save folder       the outfits written as skaters the game can play (--character FILE)
//   --lines                   the builder's own lines, outfit by outfit; --verbose: all of them, mixed
// Skate 1 / 2 through SKATE1_DATA / SKATE2_DATA; without them there is nothing to compare: the test is skipped (77).
#include "skate3/io/long_path.hpp"
#include "cas_live_skater.hpp"
#include "skate3/assets/create_skater.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <set>

using skate3::viewer::host::CasLiveSkater;
namespace assets = skate3::assets;
namespace cac = skate3::assets::cac;
using assets::CosmeticSource;
using V3 = std::array<float, 3>;

namespace {
V3 operator+(const V3& a, const V3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 operator-(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 operator*(const V3& a, float s) { return {a[0] * s, a[1] * s, a[2] * s}; }
float dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 cross(const V3& a, const V3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
V3 unit(const V3& a) { const float n = std::sqrt(dot(a, a)); return n > 1e-9f ? a * (1.f / n) : a; }
constexpr float pi = 3.14159265f;

// ---- poses: joints turned about their bind places (degrees; the skater faces +z), the rest carried along
struct Turn { const char* joint; V3 degrees; };
struct Pose { const char* name; std::vector<Turn> turns; };
const std::vector<Pose>& poses() {
    static const std::vector<Pose> all{
        {"stand", {}},
        {"crouch", {{"SPINE", {14, 0, 0}}, {"SPINE1", {14, 0, 0}}, {"SPINE2", {10, 0, 0}}, {"LEFTUPLEG", {-80, 12, 0}}, {"RIGHTUPLEG", {-80, -12, 0}}, {"LEFTLEG", {95, 0, 0}}, {"RIGHTLEG", {95, 0, 0}}}},
        {"push", {{"SPINE", {10, 10, 0}}, {"SPINE1", {8, 8, 0}}, {"LEFTUPLEG", {-45, 0, 0}}, {"RIGHTUPLEG", {28, 0, 0}}, {"LEFTLEG", {40, 0, 0}}, {"RIGHTLEG", {25, 0, 0}}}},
        {"grab", {{"SPINE", {-4, 0, 12}}, {"SPINE1", {-6, 0, 12}}, {"SPINE2", {-4, 0, 8}}, {"LEFTSHOULDER", {0, 0, 20}}, {"RIGHTSHOULDER", {0, 0, -20}}, {"LEFTARM", {0, 0, 100}}, {"RIGHTARM", {0, 0, -100}}, {"LEFTUPLEG", {-55, 0, 0}}, {"RIGHTUPLEG", {-30, 0, 0}}, {"LEFTLEG", {70, 0, 0}}, {"RIGHTLEG", {50, 0, 0}}}},
        {"sit", {{"SPINE", {8, 0, 0}}, {"SPINE1", {8, 0, 0}}, {"LEFTUPLEG", {-95, 8, 0}}, {"RIGHTUPLEG", {-95, -8, 0}}, {"LEFTLEG", {35, 0, 0}}, {"RIGHTLEG", {60, 0, 0}}}},
    };
    return all;
}
std::vector<V3> posed(const assets::SkaterModel& m, const Pose& pose) {
    std::vector<V3> out(m.vertices.size());
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = {m.vertices[i].position[0], m.vertices[i].position[1], m.vertices[i].position[2]};
    if (pose.turns.empty() || !m.skin) return out;
    const auto& s = *m.skin;
    struct Move { std::array<V3, 3> r{V3{1, 0, 0}, V3{0, 1, 0}, V3{0, 0, 1}}; V3 t{}; }; // rows, then the shift
    const auto apply = [](const Move& a, const V3& p) { return V3{dot(a.r[0], p), dot(a.r[1], p), dot(a.r[2], p)} + a.t; };
    std::vector<std::optional<Move>> moves(s.joint_names.size());
    const auto upper = [](std::string n) { for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return n; };
    const std::function<const Move&(std::size_t)> of = [&](std::size_t j) -> const Move& {
        if (moves[j]) return *moves[j];
        Move parent;
        if (s.joint_parents[j] >= 0) parent = of(static_cast<std::size_t>(s.joint_parents[j]));
        const auto name = upper(s.joint_names[j]);
        const auto turn = std::find_if(pose.turns.begin(), pose.turns.end(), [&](const Turn& t) { return name == t.joint; });
        if (turn != pose.turns.end()) {
            const auto& b = s.inverse_bind[j]; // (column-major, a rigid move: its place in the bind pose)
            V3 at{};
            for (int k = 0; k < 3; ++k) at[static_cast<std::size_t>(k)] = -(b[static_cast<std::size_t>(k * 4)] * b[12] + b[static_cast<std::size_t>(k * 4 + 1)] * b[13] + b[static_cast<std::size_t>(k * 4 + 2)] * b[14]);
            const float x = turn->degrees[0] * pi / 180.f, y = turn->degrees[1] * pi / 180.f, z = turn->degrees[2] * pi / 180.f;
            const auto turned = [&](V3 p) { // x, then y, then z
                p = {p[0], p[1] * std::cos(x) - p[2] * std::sin(x), p[1] * std::sin(x) + p[2] * std::cos(x)};
                p = {p[0] * std::cos(y) + p[2] * std::sin(y), p[1], -p[0] * std::sin(y) + p[2] * std::cos(y)};
                return V3{p[0] * std::cos(z) - p[1] * std::sin(z), p[0] * std::sin(z) + p[1] * std::cos(z), p[2]};
            };
            const V3 cx = turned({1, 0, 0}), cy = turned({0, 1, 0}), cz = turned({0, 0, 1}); // columns
            Move own;
            own.r = {V3{cx[0], cy[0], cz[0]}, V3{cx[1], cy[1], cz[1]}, V3{cx[2], cy[2], cz[2]}};
            own.t = at - V3{dot(own.r[0], at), dot(own.r[1], at), dot(own.r[2], at)};
            Move both;
            const std::array<V3, 3> cols{V3{own.r[0][0], own.r[1][0], own.r[2][0]}, V3{own.r[0][1], own.r[1][1], own.r[2][1]}, V3{own.r[0][2], own.r[1][2], own.r[2][2]}};
            for (std::size_t r = 0; r < 3; ++r)
                for (std::size_t c = 0; c < 3; ++c) both.r[r][c] = dot(parent.r[r], cols[c]);
            both.t = apply(parent, own.t);
            parent = both;
        }
        moves[j] = parent;
        return *moves[j];
    };
    for (std::size_t j = 0; j < moves.size(); ++j) of(j);
    for (std::size_t i = 0; i < out.size(); ++i) {
        V3 p{};
        for (std::size_t k = 0; k < 4; ++k)
            if (s.weights[i][k] > 0.f) p = p + apply(*moves[s.joints[i][k]], out[i]) * s.weights[i][k];
        out[i] = p;
    }
    return out;
}

// ---- what is seen at the waist
enum Kind : std::uint8_t { top, skin_top, pants, other, belt, tucked, next_belt };
struct Seen { float hole = 0.f, poke = 0.f, spike = 0.f; std::string hole_at, poke_at, spike_at; std::vector<std::array<float, 2>> views; }; // (views: hole and poke of each)
struct Tri { std::array<V3, 3> p; Kind kind; bool band; bool outside = true; }; // outside: not the inside of a waistband (line_waist)
constexpr float half = 0.30f, px = 0.0025f;
constexpr int side = static_cast<int>(2.f * half / px);

bool arm_joint(std::string_view n) {
    std::string u(n);
    for (auto& c : u) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return u.find("ARM") != std::string::npos || u.find("HAND") != std::string::npos;
}

struct Waist { float low = 0.f, high = 0.f; }; // the band looked at (bind pose heights)

struct Picture { std::vector<std::array<int, 2>> views; std::vector<std::uint8_t> rgb; }; // turn / height in degrees; a strip of them, side x side each

Seen look(const assets::SkaterModel& m, const Pose& pose, const Waist& waist, bool bare, float winding, std::size_t own_points, Picture* picture = nullptr) {
    const auto at = posed(m, pose);
    std::vector<char> on_arm(m.vertices.size(), 0);
    if (m.skin) {
        std::vector<char> arm(m.skin->joint_names.size(), 0);
        for (std::size_t j = 0; j < arm.size(); ++j) arm[j] = arm_joint(m.skin->joint_names[j]);
        for (std::size_t i = 0; i < on_arm.size(); ++i) {
            float w = 0.f;
            for (std::size_t k = 0; k < 4; ++k) if (arm[m.skin->joints[i][k]]) w += m.skin->weights[i][k];
            on_arm[i] = w > 0.3f;
        }
    }
    std::vector<Tri> tris;
    // (a top's points past its own are the strip that goes down into the trousers, close_hem: the waistband over it is no fault)
    std::uint32_t top_first = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < m.vertices.size() && top_first == 0xFFFFFFFFu; ++i) if (m.materials[m.vertices[i].material - 1].name == "Retail_OuterTorso") top_first = static_cast<std::uint32_t>(i);
    V3 middle{};
    std::size_t in_middle = 0;
    for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
        const std::array<std::uint32_t, 3> ix{m.indices[t], m.indices[t + 1], m.indices[t + 2]};
        const auto mat = m.vertices[ix[0]].material;
        const auto& name = m.materials[mat - 1].name;
        const Kind kind = name == "Retail_OuterTorso" ? (bare ? skin_top : ix[0] >= top_first + own_points ? tucked : top) : name == "Retail_InnerTorso" ? top : name == "Retail_Pants" ? pants : name == "Retail_Belt" ? belt : name.starts_with("Retail_Belt_") ? next_belt : other;
        float y = 0.f;
        bool arm = false;
        for (const auto i : ix) y += m.vertices[i].position[1] / 3.f, arm = arm || on_arm[i];
        const bool band = kind != other && kind != belt && kind != next_belt && !arm && y > waist.low && y < waist.high;
        const auto bind = [&](int k) { const auto& p = m.vertices[ix[static_cast<std::size_t>(k)]].position; return V3{p[0], p[1], p[2]}; };
        const V3 n = unit(cross(bind(1) - bind(0), bind(2) - bind(0))), out_of = unit(V3{bind(0)[0], 0.f, bind(0)[2]});
        tris.push_back({{at[ix[0]], at[ix[1]], at[ix[2]]}, kind, band, winding * dot(n, out_of) > 0.1f && std::abs(n[1]) < 0.9f});
        if (band && kind == pants) for (const auto i : ix) middle = middle + at[i], ++in_middle;
    }
    if (!in_middle) throw std::runtime_error("no trousers at the waist");
    middle = middle * (1.f / static_cast<float>(in_middle));
    std::erase_if(tris, [&](const Tri& t) { return std::none_of(t.p.begin(), t.p.end(), [&](const V3& p) { const V3 d = p - middle; return std::abs(d[0]) < 0.6f && std::abs(d[2]) < 0.6f && d[1] > -0.5f; }); });
    Seen out;
    std::vector<float> nearest(side * side), front(side * side), front_top(side * side), front_pants(side * side), any_pants(side * side);
    std::vector<const Tri*> near_tri(side * side), front_tri(side * side);
    std::vector<std::array<int, 2>> views;
    if (picture) views = picture->views, picture->rgb.assign(views.size() * side * side * 3, 235);
    else for (const int up : {-25, 0, 25, 50, 72}) for (int turn = 0; turn < 360; turn += 30) views.push_back({turn, up});
    std::vector<char> mark(side * side);
    for (std::size_t v_at = 0; v_at < views.size(); ++v_at) {
            const auto [turn, up_degrees] = views[v_at];
            const float a = static_cast<float>(turn) * pi / 180.f, e = static_cast<float>(up_degrees) * pi / 180.f;
            std::fill(mark.begin(), mark.end(), char(0));
            const V3 eye{std::sin(a) * std::cos(e), std::sin(e), std::cos(a) * std::cos(e)}; // from the waist to the camera; 0: the front
            const V3 dir = eye * -1.f, right = unit(cross(dir, V3{0, 1, 0})), above = cross(right, dir);
            std::fill(nearest.begin(), nearest.end(), 1e9f);
            std::fill(front.begin(), front.end(), 1e9f);
            std::fill(front_top.begin(), front_top.end(), 1e9f);
            std::fill(front_pants.begin(), front_pants.end(), 1e9f);
            std::fill(any_pants.begin(), any_pants.end(), 1e9f);
            std::fill(near_tri.begin(), near_tri.end(), nullptr);
            std::fill(front_tri.begin(), front_tri.end(), nullptr);
            for (const auto& t : tris) {
                std::array<V3, 3> q;
                for (std::size_t k = 0; k < 3; ++k) {
                    const V3 d = t.p[k] - middle;
                    q[k] = {(dot(d, right) + half) / px, (dot(d, above) + half) / px, dot(d, dir)};
                }
                const float area = (q[1][0] - q[0][0]) * (q[2][1] - q[0][1]) - (q[2][0] - q[0][0]) * (q[1][1] - q[0][1]);
                if (std::abs(area) < 1e-6f) continue;
                const bool faces = area * winding > 0.f;
                const int x0 = std::max(0, static_cast<int>(std::ceil(std::min({q[0][0], q[1][0], q[2][0]}) - .5f))), x1 = std::min(side - 1, static_cast<int>(std::floor(std::max({q[0][0], q[1][0], q[2][0]}) - .5f)));
                const int y0 = std::max(0, static_cast<int>(std::ceil(std::min({q[0][1], q[1][1], q[2][1]}) - .5f))), y1 = std::min(side - 1, static_cast<int>(std::floor(std::max({q[0][1], q[1][1], q[2][1]}) - .5f)));
                for (int y = y0; y <= y1; ++y)
                    for (int x = x0; x <= x1; ++x) {
                        const float fx = static_cast<float>(x) + .5f, fy = static_cast<float>(y) + .5f;
                        const float w0 = ((q[1][0] - fx) * (q[2][1] - fy) - (q[2][0] - fx) * (q[1][1] - fy)) / area;
                        const float w1 = ((q[2][0] - fx) * (q[0][1] - fy) - (q[0][0] - fx) * (q[2][1] - fy)) / area;
                        const float w2 = 1.f - w0 - w1;
                        if (w0 < -1e-4f || w1 < -1e-4f || w2 < -1e-4f) continue;
                        const float z = w0 * q[0][2] + w1 * q[1][2] + w2 * q[2][2];
                        const auto i = static_cast<std::size_t>(y * side + x);
                        if (z < nearest[i]) nearest[i] = z, near_tri[i] = &t;
                        if (!faces) continue;
                        if (z < front[i]) front[i] = z, front_tri[i] = &t;
                        if ((t.kind == top || t.kind == skin_top) && z < front_top[i]) front_top[i] = z;
                        if (t.kind == pants && z < any_pants[i]) any_pants[i] = z;
                        if (t.kind == pants && t.outside && z < front_pants[i]) front_pants[i] = z;
                    }
            }
            // the waistband's own width in this view: beside it, under a hem that stands out over narrower trousers, is no hole
            int band_left = side, band_right = -1;
            for (int y = side - 1, rows = 0; y >= 0 && rows < static_cast<int>(0.02f / px); --y) {
                bool any = false;
                for (int x = 0; x < side; ++x)
                    if (any_pants[static_cast<std::size_t>(y * side + x)] < 1e8f) any = true, band_left = std::min(band_left, x), band_right = std::max(band_right, x);
                rows += any;
            }
            const int trim = (band_right - band_left) / 6;
            std::size_t hole = 0, poke = 0;
            for (int x = 0; x < side; ++x) {
                int run = 0;          // see-through pixels since the last thing seen, going down
                bool under_top = false; // that thing was a top (or the skin) at the waist
                for (int y = side - 1; y >= 0; --y) {
                    const auto i = static_cast<std::size_t>(y * side + x);
                    const auto *n = near_tri[i], *f = front_tri[i];
                    // a back face, and nothing close behind it (looking up under a loose top's hem is no fault of the trousers: every top is open there)
                    const bool inside = n && n != f && n->band && n->kind != other && (n->kind != top || up_degrees >= 0) && (!f || front[i] - nearest[i] > 0.08f);
                    if (inside) ++hole, mark[i] = 1;
                    if (!f) { if (!inside) ++run; }
                    else {
                        if (pose.turns.empty() && run && under_top && f->band && f->kind == pants && x > band_left + trim && x < band_right - trim && run < static_cast<int>(0.15f / px)) {
                            hole += static_cast<std::size_t>(run);
                            for (int k = 1; k <= run; ++k) mark[i + static_cast<std::size_t>(k * side)] = 1;
                        }
                        run = 0;
                        under_top = f->band && f->kind != pants;
                    }
                    if (!f || !f->band) continue;
                    // (from steep above a belly stands out over any waistband)
                    if (f->kind == skin_top && up_degrees <= 50 && front_pants[i] - front[i] < 0.04f) ++poke, mark[i] = 2;
                    if (!bare && f->kind == pants && front_top[i] - front[i] < 0.04f) ++poke, mark[i] = 2;
                }
            }
            if (picture)
                for (int y = 0; y < side; ++y)
                    for (int x = 0; x < side; ++x) {
                        const auto i = static_cast<std::size_t>(y * side + x);
                        auto* c = &picture->rgb[((static_cast<std::size_t>(side - 1 - y) * views.size() + v_at) * side + static_cast<std::size_t>(x)) * 3];
                        if (front_tri[i]) {
                            const auto& t = *front_tri[i];
                            const float light = .35f + .65f * std::abs(dot(unit(cross(t.p[1] - t.p[0], t.p[2] - t.p[0])), unit(eye + right * .4f)));
                            const V3 tone = t.kind == top || t.kind == tucked ? V3{90, 140, 220} : t.kind == skin_top ? V3{225, 170, 130} : t.kind == pants ? V3{110, 170, 110} : t.kind == belt ? V3{230, 60, 50} : t.kind == next_belt ? V3{240, 190, 40} : V3{200, 160, 150};
                            for (std::size_t k = 0; k < 3; ++k) c[k] = static_cast<std::uint8_t>(tone[k] * light);
                        }
                        if (mark[i] == 1) c[0] = 255, c[1] = 0, c[2] = 255;
                        if (mark[i] == 2) c[0] = 255, c[1] = static_cast<std::uint8_t>(c[1] / 2 + 60), c[2] = 0;
                    }
            const auto where = [&] { return std::to_string(turn) + "/" + std::to_string(up_degrees); };
            constexpr float cm2 = px * px * 1e4f;
            out.views.push_back({static_cast<float>(hole) * cm2, static_cast<float>(poke) * cm2});
            if (const float v = static_cast<float>(hole) * cm2; v > out.hole) out.hole = v, out.hole_at = where();
            if (const float v = static_cast<float>(poke) * cm2; v > out.poke) out.poke = v, out.poke_at = where();
        }
    if (!picture && pose.turns.empty()) { // the outline by direction (5 degrees) and height (1 cm), in the bind pose
        constexpr int turns = 72, levels = 44;
        const float low = waist.low - 0.12f;
        std::vector<float> legs(turns * levels, 0.f), over(turns * levels, 0.f);
        for (const auto& t : tris) {
            if (t.kind == other || t.kind == belt || t.kind == next_belt || t.kind == tucked) continue;
            const V3 ab = t.p[1] - t.p[0], ac = t.p[2] - t.p[0], n = cross(ab, ac), c = (t.p[0] + t.p[1] + t.p[2]) * (1.f / 3.f) - middle;
            if ((n[0] * c[0] + n[2] * c[2]) * winding <= 0.f) continue;
            const int k = std::clamp(static_cast<int>(std::ceil(std::sqrt(std::max(dot(ab, ab), dot(ac, ac))) / 0.004f)), 1, 40);
            for (int i = 0; i <= k; ++i)
                for (int j = 0; i + j <= k; ++j) {
                    const V3 p = t.p[0] + ab * (static_cast<float>(i) / static_cast<float>(k)) + ac * (static_cast<float>(j) / static_cast<float>(k)) - middle;
                    const int l = static_cast<int>(std::floor((p[1] + middle[1] - low) / 0.01f)), a = static_cast<int>((std::atan2(p[0], p[2]) / (2.f * pi) + 1.f) * turns) % turns;
                    if (l < 0 || l >= levels) continue;
                    auto& r = (t.kind == pants ? legs : over)[static_cast<std::size_t>(l * turns + a)];
                    r = std::max(r, std::hypot(p[0], p[2]));
                }
        }
        for (int l = 18; l + 4 < levels; ++l) // (the hips up: lower down two legs, or a short pair's openings, are no round outline)
            for (int a = 0; a < turns; ++a) {
                const float r = legs[static_cast<std::size_t>(l * turns + a)], up = std::max(legs[static_cast<std::size_t>((l + 4) * turns + a)], over[static_cast<std::size_t>((l + 4) * turns + a)]), down = legs[static_cast<std::size_t>((l - 4) * turns + a)];
                if (r <= 0.f || up <= 0.f || down <= 0.f || over[static_cast<std::size_t>(l * turns + a)] >= r) continue;
                if (const float mm = (r - 0.5f * (up + down)) * 1000.f; mm > out.spike) out.spike = mm, out.spike_at = std::to_string(a * 5) + "@" + std::to_string(static_cast<int>((low + 0.01f * static_cast<float>(l)) * 100.f));
            }
    }
    return out;
}

const char* word(CosmeticSource s) { return s == CosmeticSource::skate2 ? "S2" : s == CosmeticSource::skate1 ? "S1" : s == CosmeticSource::marquee ? "MQ3" : "S3"; }
struct Item { int part = -1; std::string name, from, type, code; CosmeticSource source{}; bool female = false; };
struct Job { std::size_t pants, top; bool female; CasLiveSkater::Request request; std::vector<Seen> seen; std::string error; };
} // namespace

int main(int argc, char** argv) try {
    if (argc < 3) { std::cerr << "usage: skate3_waist_fit_tests <game data> <repo root> [options]\n"; return 2; }
    std::map<std::string, std::string> opt;
    for (int i = 3; i < argc; ++i)
        if (std::string a = argv[i]; a.starts_with("--")) opt[a.substr(2)] = i + 1 < argc && !std::string_view(argv[i + 1]).starts_with("--") ? argv[++i] : "1";
    const std::filesystem::path data = argv[1];
    auto* const said = std::cout.rdbuf();
    if (!opt.contains("verbose")) std::cout.rdbuf(nullptr); // (the builder's own lines)
    const auto say = [&](const std::string& line) { std::cout.rdbuf(said); std::cout.clear(); std::cout << line << std::endl; if (!opt.contains("verbose")) std::cout.rdbuf(nullptr); };
    CasLiveSkater::shapes_only = true;
    CasLiveSkater live;
    if (!live.open(data / "content/createacharacter.big", data, std::filesystem::path(argv[2]) / "private")) { say("FAIL no Create-A-Skater data"); return 1; }
    assets::CasSession cas;
    cas.record_path = std::filesystem::temp_directory_path() / "skate3-waist-fit-tests" / "record.txt";
    cas.open_sources = [] { return assets::cas_sources(); };
    if (!cas.ensure_loaded()) { say("FAIL the part database"); return 1; }

    // every shape once (its first variant)
    const auto items = [&](int slot, const std::string& only) {
        std::vector<Item> out;
        std::set<std::string> seen;
        for (const int i : cas.parts.by_slot[static_cast<std::size_t>(slot)]) {
            const auto& p = cas.parts.parts[static_cast<std::size_t>(i)];
            if (p.source == CosmeticSource::custom || !seen.insert(p.model).second || (slot == cac::outer_torso && p.flag(cac::is_skinned))) continue;
            Item item{i, {}, std::string(word(p.source)) + (p.marquee && p.source != CosmeticSource::marquee ? "M" : ""), cas.parts.text(p, slot == cac::pants ? cac::leg_model_required : cac::top_type), "0x" + p.model + ":0x" + p.material, p.source,
                      cas.parts.gender(p) == cac::PartDb::female};
            const auto m = live.db()->models.find(std::strtoull(p.model.c_str(), nullptr, 16));
            item.name = m == live.db()->models.end() ? p.model : m->second.name;
            if (!only.empty()) { // any of a comma list, each a part of "<from> <name>"
                bool found = false;
                std::istringstream words(only);
                for (std::string w; std::getline(words, w, ',');) found = found || (item.from + " " + item.name).find(w) != std::string::npos;
                if (!found) continue;
            }
            out.push_back(std::move(item));
        }
        return out;
    };
    auto pairs = items(cac::pants, opt.contains("pants") ? opt["pants"] : "");
    if (opt.empty()) std::erase_if(pairs, [](const Item& p) { return p.source == CosmeticSource::marquee; }); // (Skate 3's marquee ones are neither the measure nor judged)
    auto tops = items(cac::outer_torso, opt.contains("tops") ? opt["tops"] : "");
    if (!opt.contains("tops") || opt["tops"].find("bare") != std::string::npos) for (const bool female : {false, true}) tops.insert(tops.begin(), Item{-1, "bare torso", "S3", "bare", "bare", CosmeticSource::skate3, female});
    if (!opt.contains("all-tops") && !opt.contains("tops")) { // one of each kind of top, of Skate 3's or (--kinds) of each game
        std::set<std::string> kinds;
        if (!opt.contains("kinds")) std::erase_if(tops, [](const Item& t) { return t.source != CosmeticSource::skate3; });
        std::erase_if(tops, [&](const Item& t) { return t.part >= 0 && !kinds.insert(t.from.substr(0, 2) + t.type + (t.female ? "f" : "m")).second; });
    }
    if (!opt.contains("pants") && std::none_of(pairs.begin(), pairs.end(), [](const Item& p) { return p.source == CosmeticSource::skate1 || p.source == CosmeticSource::skate2; })) {
        say("SKIPPED no Skate 1 / Skate 2 trousers (SKATE1_DATA / SKATE2_DATA)");
        return 77;
    }
    say("WAIST " + std::to_string(pairs.size()) + " pairs of trousers, " + std::to_string(tops.size()) + " tops");

    std::vector<int> belts;
    if (opt.contains("belt"))
        for (const auto& b : items(cac::belt, opt["belt"])) {
            say("BELT " + b.from + ' ' + b.name + ' ' + b.code);
            belts.push_back(b.part);
        }

    std::vector<Job> jobs;
    const auto body = opt["body"] == "skate2" ? CosmeticSource::skate2 : opt["body"] == "skate1" ? CosmeticSource::skate1 : CosmeticSource::skate3;
    for (std::size_t p = 0; p < pairs.size(); ++p)
        for (std::size_t t = 0; t < tops.size(); ++t) {
            const bool female = tops[t].female;
            if (pairs[p].female != female && !opt.contains("both-genders")) continue;
            if (body == CosmeticSource::skate1 && female) continue;
            cas.new_player(!female);
            cas.record.installed[cac::pants] = pairs[p].part;
            cas.record.set_worn(cac::belt, belts);
            if (body != CosmeticSource::skate3) cas.set_body(body);
            if (tops[t].part >= 0) cas.record.installed[cac::outer_torso] = tops[t].part;
            else if (cas.record = cas.built(); !cas.bare_torso()) /* (built: with the arms the bare torso takes its skin from) */ throw std::runtime_error("no bare torso (arm part " + std::to_string(cas.record.installed[cac::arm]) + ")");
            auto r = CasLiveSkater::parse(cas.profile_text());
            std::erase_if(r.parts, [](const auto& q) { return q.slot != "OuterTorso" && q.slot != "InnerTorso" && q.slot != "Pants" && q.slot != "Leg" && q.slot != "Rostral" && q.slot != "Arm" && !q.slot.starts_with("Belt"); });
            r.morphs.fat = opt["shape"] == "fat" ? 1.f : 0.f;
            r.morphs.thin = opt["shape"] == "thin" ? 1.f : 0.f;
            jobs.push_back({p, t, female, std::move(r), {}, {}});
        }
    if (jobs.empty()) { say("FAIL nothing to measure"); return 1; }

    // the band round Skate 3's own waists, and which way its triangles run
    Waist waist;
    float winding = 0.f;
    {
        cas.new_player(true);
        const auto m = live.build_for_puppet(CasLiveSkater::parse(cas.profile_text())).model;
        float high = -1e9f, turn = 0.f;
        for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
            const auto& a = m.vertices[m.indices[t]];
            if (m.materials[a.material - 1].name != "Retail_Pants") continue;
            const auto& b = m.vertices[m.indices[t + 1]]; const auto& c = m.vertices[m.indices[t + 2]];
            const V3 pa{a.position[0], a.position[1], a.position[2]}, pb{b.position[0], b.position[1], b.position[2]}, pc{c.position[0], c.position[1], c.position[2]};
            high = std::max(high, std::max({pa[1], pb[1], pc[1]}));
            if (pa[1] < 0.9f) continue;
            const V3 n = cross(pb - pa, pc - pa);
            turn += n[0] * pa[0] + n[2] * pa[2];
        }
        winding = turn > 0.f ? 1.f : -1.f;
        waist = {high - 0.20f, high + 0.12f};
        say("WAIST Skate 3's stands at " + std::to_string(high) + " m, winding " + std::to_string(static_cast<int>(winding)));
    }

    // each top's own number of points, over Skate 3's default trousers
    std::vector<std::size_t> own_points(tops.size(), 0);
    for (std::size_t t = 0; t < tops.size(); ++t)
        if (tops[t].part >= 0) {
            cas.new_player(!tops[t].female);
            cas.record.installed[cac::outer_torso] = tops[t].part;
            if (body != CosmeticSource::skate3) cas.set_body(body);
            const auto m = live.build_for_puppet(CasLiveSkater::parse(cas.profile_text())).model;
            own_points[t] = static_cast<std::size_t>(std::count_if(m.vertices.begin(), m.vertices.end(), [&](const auto& v) { return m.materials[v.material - 1].name == "Retail_OuterTorso"; }));
        }

    // --lines: what the builder says about each outfit, one after the other
    if (opt.contains("lines")) {
        for (const auto& j : jobs) {
            say("OUTFIT " + pairs[j.pants].from + ' ' + pairs[j.pants].name + " | " + tops[j.top].from + ' ' + tops[j.top].name);
            for (const auto& q : j.request.parts)
                if (const auto m = live.db()->models.find(q.asset); m != live.db()->models.end()) say("  " + q.slot + ' ' + m->second.name + " inner cut \"" + m->second.attribute("InnerCutTypeRequired") + m->second.attribute("InnerCutType") + '"');
            std::cout.rdbuf(said);
            live.build_for_puppet(j.request);
            std::cout.rdbuf(nullptr);
        }
        return 0;
    }

    // --save folder: the chosen skaters written as the game's own caches are (<row>.s3skater with cloth and maps), to ride one: --character FILE
    if (opt.contains("save")) {
        CasLiveSkater::shapes_only = false;
        std::filesystem::create_directories(opt["save"]);
        for (std::size_t j = 0; j < jobs.size(); ++j)
            say("SAVED " + std::to_string(j) + ' ' + (live.save(jobs[j].request, std::filesystem::path(opt["save"]) / (std::to_string(j) + ".s3skater")) ? "" : "FAILED ") +
                pairs[jobs[j].pants].from + ' ' + pairs[jobs[j].pants].name + " | " + tops[jobs[j].top].from + ' ' + tops[jobs[j].top].name);
        return 0;
    }

    // --sheet out.ppm [--views turn/height,...] [--pose name]: the chosen skaters drawn, a row each (magenta: a hole, orange: a poke)
    if (opt.contains("sheet")) {
        Picture strip;
        std::istringstream list(opt.contains("views") ? opt["views"] : "0/0,90/0,180/0,0/45,180/45");
        for (std::string v; std::getline(list, v, ',');) { std::array<int, 2> a{}; if (sscanf_s(v.c_str(), "%d/%d", &a[0], &a[1]) == 2) strip.views.push_back(a); }
        const auto pose = std::find_if(poses().begin(), poses().end(), [&](const Pose& q) { return q.name == opt["pose"]; });
        std::vector<std::vector<std::uint8_t>> rows(jobs.size());
        std::atomic<std::size_t> next_row = 0;
        std::vector<std::thread> drawing;
        for (unsigned w = 0; w < std::max(1u, std::thread::hardware_concurrency()); ++w)
            drawing.emplace_back([&] {
                for (std::size_t j; (j = next_row++) < jobs.size();) {
                    auto mine = strip;
                    try { look(live.build_for_puppet(jobs[j].request).model, pose == poses().end() ? poses()[0] : *pose, waist, tops[jobs[j].top].part < 0, winding, own_points[jobs[j].top], &mine); }
                    catch (const std::exception&) {}
                    mine.rgb.resize(strip.views.size() * side * side * 3);
                    rows[j] = std::move(mine.rgb);
                }
            });
        for (auto& w : drawing) w.join();
        std::ofstream out(opt["sheet"], std::ios::binary);
        out << "P6\n" << strip.views.size() * side << ' ' << jobs.size() * side << "\n255\n";
        for (std::size_t j = 0; j < jobs.size(); ++j) {
            out.write(reinterpret_cast<const char*>(rows[j].data()), static_cast<std::streamsize>(rows[j].size()));
            say("ROW " + std::to_string(j) + ' ' + pairs[jobs[j].pants].from + ' ' + pairs[jobs[j].pants].name + " | " + tops[jobs[j].top].from + ' ' + tops[jobs[j].top].name);
        }
        return 0;
    }

    const auto began = std::chrono::steady_clock::now();
    std::atomic<std::size_t> next = 0;
    std::vector<std::thread> workers;
    for (unsigned w = 0; w < std::max(1u, std::thread::hardware_concurrency() / 2); ++w) // (half the cores: the other tests run beside it)
        workers.emplace_back([&] {
            for (std::size_t j; (j = next++) < jobs.size();) try {
                const auto m = live.build_for_puppet(jobs[j].request).model;
                for (std::size_t k = 0; k < (opt.contains("poses") || tops[jobs[j].top].part < 0 ? poses().size() : 1); ++k) jobs[j].seen.push_back(look(m, poses()[k], waist, tops[jobs[j].top].part < 0, winding, own_points[jobs[j].top]));
            } catch (const std::exception& e) { jobs[j].error = e.what(); }
        });
    for (auto& w : workers) w.join();
    say("WAIST " + std::to_string(jobs.size()) + " skaters measured in " + std::to_string(std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count()) + " s");

    // the measure: the worst of Skate 3's own trousers under that top
    int failures = 0;
    std::map<std::pair<std::size_t, std::size_t>, Seen> measure; // by top and pose
    for (const auto& j : jobs) {
        if (!j.error.empty()) { ++failures; say("FAIL " + pairs[j.pants].name + " under " + tops[j.top].name + ": " + j.error); continue; }
        if (pairs[j.pants].source != CosmeticSource::skate3 || pairs[j.pants].female != j.female) continue;
        for (std::size_t k = 0; k < j.seen.size(); ++k) {
            auto& m = measure[{j.top, k}];
            m.hole = std::max(m.hole, j.seen[k].hole), m.poke = std::max(m.poke, j.seen[k].poke), m.spike = std::max(m.spike, j.seen[k].spike);
            m.views.resize(j.seen[k].views.size());
            for (std::size_t v = 0; v < m.views.size(); ++v) for (std::size_t n = 0; n < 2; ++n) m.views[v][n] = std::max(m.views[v][n], j.seen[k].views[v][n]);
        }
    }
    std::ofstream list;
    if (opt.contains("list")) { list.open(opt["list"]); list << "pants_from\tpants\ttop_from\ttop\ttop_type\tgender\tpose\thole\tat\tpoke\tat\tspike\tat\ts3_hole\ts3_poke\ts3_spike\tpicture\n"; }
    std::map<std::size_t, float> own_shape; // each pair's outline under a bare torso, where nothing is pressed in
    for (const auto& j : jobs) if (tops[j.top].part < 0 && !j.seen.empty()) own_shape[j.pants] = std::max(own_shape[j.pants], j.seen[0].spike);
    const auto room = [&](bool hole, bool bare) { return opt.contains("room") ? std::stof(opt["room"]) : !hole ? 9.f : bare ? 1.f : 6.f; }; // (from below, the first 12 views, one looks up a trouser leg cut off 0.5 m under the waist)
    struct Worst { float over = 0.f; std::string text; std::size_t bad = 0; };
    std::map<std::size_t, Worst> worst;
    for (const auto& j : jobs)
        for (std::size_t k = 0; k < j.seen.size(); ++k) {
            const auto& s = j.seen[k];
            const auto& m = measure[{j.top, k}];
            const auto &p = pairs[j.pants], &t = tops[j.top];
            char line[512];
            std::snprintf(line, sizeof line, "%s\t%s\t%s\t%s\t%s\t%s\t%s\t%.1f\t%s\t%.1f\t%s\t%.1f\t%s\t%.1f\t%.1f\t%.1f", p.from.c_str(), p.name.c_str(), t.from.c_str(), t.name.c_str(), t.type.c_str(), j.female ? "f" : "m",
                          poses()[k].name, s.hole, s.hole_at.c_str(), s.poke, s.poke_at.c_str(), s.spike, s.spike_at.c_str(), m.hole, m.poke, m.spike);
            if (list) list << line << '\t' << p.code << '+' << t.code << '\n'; // (--cosmetic-thumbnail-retail takes it)
            if (p.source != CosmeticSource::skate1 && p.source != CosmeticSource::skate2) continue;
            // view by view: over the worst of Skate 3's own there by more than room() cm2 + 10 %, or 6 mm more of a bulge than its own shape and theirs
            float over = own_shape.contains(j.pants) ? s.spike - std::max(own_shape[j.pants], m.spike) - 6.f : 0.f;
            for (std::size_t v = 0; v < s.views.size() && v < m.views.size(); ++v) for (std::size_t n = 0; n < 2; ++n) over = std::max(over, s.views[v][n] - 1.1f * m.views[v][n] - room(n == 0, t.part < 0 && v >= (std::string_view(poses()[k].name) == "sit" ? 24u : 12u)));
            auto& w = worst[j.pants];
            if (over > 0.f) ++w.bad;
            if (over > w.over) w.over = over, w.text = line;
        }
    std::size_t bad = 0;
    for (const auto& [p, w] : worst) if (w.bad) ++bad, say("FAIL " + std::to_string(w.bad) + " of its outfits; the worst: " + w.text);
    say("WAIST " + std::to_string(bad) + " of " + std::to_string(worst.size()) + " Skate 1 / Skate 2 pairs show it");
    if (bad) ++failures;
    say(failures ? "FAILED" : "PASSED");
    return failures ? 1 : 0;
} catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; return 1; }
