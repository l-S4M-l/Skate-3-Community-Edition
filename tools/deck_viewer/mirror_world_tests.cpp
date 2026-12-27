// ==== mirrored world ==== (mirror_world.hpp, assets::mirror_model) the three things the mirrored world stands on:
//   1. the turned picture shows the reflected world: a point, a rail's edge and a surface's normal, seen by the reflected camera;
//   2. the mirrored skater in the mirrored pose is the mirror image of the skater in his own, so on that picture he is himself;
//   3. the pad with its sides swapped and the flicks turned over: the same trick as in the normal world; the switch as mods.txt keeps it.
#include "mirror_world.hpp"

#include "skate3/assets/skater_model.hpp"
#include "skate3/render/camera.hpp"

#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>

using namespace skate3;
using Mat = std::array<std::array<float, 4>, 3>; // rows, the last column the translation
using V = std::array<float, 3>;

static int failures = 0;
static void expect(bool ok, const char* what) {
    if (ok) return;
    ++failures;
    std::cout << "FAILED: " << what << '\n';
}
static bool near(const V& a, const V& b, float eps = 1e-4f) {
    return std::abs(a[0] - b[0]) < eps && std::abs(a[1] - b[1]) < eps && std::abs(a[2] - b[2]) < eps;
}
static Mat mul(const Mat& a, const Mat& b) {
    Mat o{};
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 4; ++c)
            o[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c] + (c == 3 ? a[r][3] : 0.f);
    return o;
}
static V at(const Mat& m, const V& p, float w) {
    V o{};
    for (int r = 0; r < 3; ++r) o[r] = m[r][0] * p[0] + m[r][1] * p[1] + m[r][2] * p[2] + m[r][3] * w;
    return o;
}
static V cross(const V& a, const V& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
static V vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }
static V mirror(const V& v) { return {-v[0], v[1], v[2]}; }

static std::mt19937 rng(3);
static float some(float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); }
static Mat some_rigid() {
    const float a = some(-3.f, 3.f), b = some(-3.f, 3.f);
    const Mat ry{{{std::cos(a), 0, std::sin(a), some(-1, 1)}, {0, 1, 0, some(-1, 1)}, {-std::sin(a), 0, std::cos(a), some(-1, 1)}}};
    const Mat rx{{{1, 0, 0, 0}, {0, std::cos(b), -std::sin(b), 0}, {0, std::sin(b), std::cos(b), 0}}};
    return mul(ry, rx);
}

static void picture() {
    using namespace skate3::render; // (its Vec3 operators)
    // where the camera sees p on the screen (x right, y down, -1..1) and how deep
    const auto seen = [](const FreeFlyCamera& cam, const V& p) {
        const auto m = cam.view_projection(16.f / 9.f);
        const auto row = [&](int r) { return m[r] * p[0] + m[4 + r] * p[1] + m[8 + r] * p[2] + m[12 + r]; };
        return V{row(0) / row(3), row(1) / row(3), row(2) / row(3)};
    };
    for (int n = 0; n < 200; ++n) {
        FreeFlyCamera cam, other;
        cam.position = {some(-50, 50), some(1, 9), some(-50, 50)};
        const Vec3 ahead{some(-1, 1), some(-.6f, .6f), some(-1, 1)};
        cam.look_at(cam.position + ahead);
        other.position = {-cam.position.x, cam.position.y, cam.position.z};
        other.look_at(other.position + Vec3{-ahead.x, ahead.y, ahead.z});
        // a hit in front of the camera, the rail it lies on and its surface's normal (both as a second point beside it)
        const float d = some(3, 30);
        const V hit{cam.position.x + ahead.x * d + some(-1, 1), cam.position.y + ahead.y * d, cam.position.z + ahead.z * d + some(-1, 1)};
        const V rail{hit[0] + some(-.5f, .5f), hit[1], hit[2] + some(-.5f, .5f)}, normal{hit[0] + some(-.3f, .3f), hit[1] + .4f, hit[2]};
        for (const V& p : {hit, rail, normal}) {
            const V a = seen(cam, p), b = seen(other, mirror(p));
            if (std::abs(a[0]) > 3.f || std::abs(a[1]) > 3.f) continue; // (well off the screen: the numbers grow without bound)
            expect(near(mirror(a), b, 2e-3f), "the turned picture is the reflected world seen by the reflected camera");
        }
    }
}

static assets::SkaterModel some_skater(bool native) {
    assets::SkaterModel m;
    m.native_frames = native;
    m.materials.resize(2);
    m.materials[0].native_frame = native;
    auto& skin = m.skin.emplace();
    skin.joint_names = {"Hips", "LeftUpLeg", "RightUpLeg", "LeftFoot", "RightFoot"};
    skin.joint_parents = {-1, 0, 0, 1, 2};
    for (std::uint32_t i = 0; i < 30; ++i) {
        assets::SkateVertex v{};
        for (float& c : v.position) c = some(-1, 1);
        for (float& c : v.normal) c = some(-1, 1);
        for (float& c : v.uv) c = some(0, 1);
        for (float& c : v.decal_uv) c = some(-1, 1);
        if (!native) for (int k = 0; k < 4; ++k) v.tangent_frame[k] = static_cast<std::int8_t>(k % 2 ? 20 + i : -30 - static_cast<int>(i));
        m.vertices.push_back(v);
        m.indices.push_back(i);
        skin.joints.push_back({static_cast<std::uint8_t>(i % 5), static_cast<std::uint8_t>((i + 2) % 5), 0, 0});
        const float w = some(0, 1);
        skin.weights.push_back({w, 1.f - w, 0.f, 0.f});
    }
    return m;
}

static void skater() {
    const auto model = some_skater(true);
    auto turned = model;
    assets::mirror_model(turned);
    expect(turned.materials[0].mirrored_frame && !turned.materials[1].mirrored_frame, "the native parts know their normal is turned");

    // binds as the game's skeleton has them: a left joint's is its right one's with x (the model's) and z (the joint's) turned
    const Mat model_x{{{-1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}}, joint_z{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, -1, 0}}};
    std::array<Mat, 5> bind{}, pose{}, other_pose{};
    bind[0] = {{{0, 1, 0, .9f}, {0, 0, 1, .1f}, {1, 0, 0, 0}}};
    constexpr std::array<int, 5> side{0, 2, 1, 4, 3};
    for (int j : {1, 3}) { bind[j] = some_rigid(); bind[side[j]] = mul(mul(joint_z, bind[j]), model_x); }
    for (int j = 0; j < 5; ++j) pose[j] = some_rigid();
    for (int j = 0; j < 5; ++j) other_pose[side[j]] = mul(mul(model_x, pose[j]), joint_z); // the mirrored pose
    const auto skinned = [&](const assets::SkaterModel& m, const std::array<Mat, 5>& p, std::size_t v, const V& what, float w) {
        V o{};
        for (int k = 0; k < 4; ++k) {
            const auto j = m.skin->joints[v][k];
            const V q = at(mul(p[j], bind[j]), what, w);
            for (int c = 0; c < 3; ++c) o[c] += q[c] * m.skin->weights[v][k];
        }
        return o;
    };
    for (std::size_t v = 0; v < model.vertices.size(); ++v) {
        const auto& a = model.vertices[v];
        const auto& b = turned.vertices[v];
        expect(near(mirror(skinned(model, pose, v, vec(a.position), 1)), skinned(turned, other_pose, v, vec(b.position), 1)),
               "the mirrored skater in the mirrored pose is the mirror image");
        // the authored T and B turn with it, so N = cross(T, B) comes out inside: mirrored_frame turns it (map.vert)
        const V ta = skinned(model, pose, v, vec(a.normal), 0), tb = skinned(turned, other_pose, v, vec(b.normal), 0);
        const V ba = skinned(model, pose, v, {a.decal_uv[0], a.decal_uv[1], .5f}, 0), bb = skinned(turned, other_pose, v, {b.decal_uv[0], b.decal_uv[1], .5f}, 0);
        expect(near(mirror(ta), tb) && near(mirror(ba), bb), "its tangent and binormal too");
        const V na = cross(ta, ba), nb = cross(tb, bb);
        expect(near(mirror(na), {-nb[0], -nb[1], -nb[2]}), "its normal is -cross(T, B)");
        expect(a.uv[0] == b.uv[0] && a.uv[1] == b.uv[1], "its graphics stay where they are on it");
    }
    expect(turned.indices[1] == model.indices[2] && turned.indices[2] == model.indices[1] && turned.indices[0] == model.indices[0], "its faces stay outward");

    for (const bool native : {true, false}) { // twice gives the model back
        const auto once = some_skater(native);
        auto twice = once;
        assets::mirror_model(twice);
        expect(twice.vertices[4].position[0] == -once.vertices[4].position[0] && twice.skin->joints[1][0] == 2, "turned once: x and the side change");
        assets::mirror_model(twice);
        bool same = twice.indices == once.indices && twice.skin->joints == once.skin->joints && !twice.materials[0].mirrored_frame;
        for (std::size_t v = 0; v < once.vertices.size(); ++v)
            same = same && std::memcmp(&once.vertices[v], &twice.vertices[v], sizeof(assets::SkateVertex)) == 0;
        expect(same, "turned twice: the model again");
    }

    assets::SkaterModel board; // a rigid board: the wheels (0 / 1 front, 2 / 3 back) change sides, the trucks and the deck do not
    board.rigid_bodies = {0, 1, 2, 3, 4, 5, 6};
    assets::mirror_model(board);
    expect(board.rigid_bodies == std::vector<std::uint8_t>{1, 0, 3, 2, 4, 5, 6}, "the board's wheels change sides");
}

static void pad() {
    namespace mw = viewer::mirrored_world;
    struct Pad { std::uint16_t buttons; std::uint8_t left_trigger, right_trigger; std::int16_t left_x, left_y, right_x, right_y; };
    const Pad p{0x1000 | 0x0004, 200, 10, -32768, 500, 12000, -9};
    const auto on = mw::flipped_pad(p, true), off = mw::flipped_pad(p, false);
    expect(on.buttons == (0x4000 | 0x0004) && on.left_trigger == 10 && on.right_trigger == 200, "on the board the grabs and the push change sides");
    expect(on.left_x == 32767 && on.right_x == -12000 && on.left_y == 500 && on.right_y == -9, "the sticks' x turns, y stays");
    expect(off.buttons == p.buttons && off.left_trigger == 200 && off.left_x == 32767, "on foot only the sticks do");
    expect(mw::flipped_pad(Pad{0x5000, 0, 0, 0, 0, 0, 0}, true).buttons == 0x5000 && mw::flipped_pad(Pad{}, true).buttons == 0, "both or neither push button: as it is");

    const auto dir = std::filesystem::temp_directory_path() / "skate3_mirror_world_tests";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    expect(!mw::saved_on(dir), "no choices saved: off");
    { std::ofstream(dir / "mods.txt") << "# a comment\noff christmas\n"; }
    expect(!mw::saved_on(dir), "not named: off");
    { std::ofstream(dir / "mods.txt") << "on media-controls\non mirrored-world\n"; }
    expect(mw::saved_on(dir), "switched on");
    expect(mw::saved_on(dir, "custom-logos", true), "a mod that is on by default and not named: on");
    { std::ofstream(dir / "mods.txt") << "# x\noff custom-logos\n"; }
    expect(!mw::saved_on(dir, "custom-logos", true), "switched off");
    std::filesystem::remove_all(dir);
}

static void flicks() {
    namespace mw = viewer::mirrored_world;
    namespace in = anim::input;
    // every flick of every board heading: turned over, in the other stance, on the board turned the other way, it is the same trick
    using G = in::GestureGroup;
    constexpr std::array<std::array<G, 2>, 7> groups{{{G::Square, G::Square}, {G::Nose, G::Nose}, {G::Tail, G::Tail}, {G::Nose90, G::NoseN90},
        {G::NoseN90, G::Nose90}, {G::Tail90, G::TailN90}, {G::TailN90, G::Tail90}}};
    std::size_t rows = 0;
    for (const auto& [group, other] : groups)
        for (const auto& row : in::gesture_mapping_table(group)) {
            const std::string name(row.gesture), turned = mw::other_flick(name);
            expect(mw::other_flick(turned) == name, "a flick turned over twice is itself");
            in::IntentMap own, swapped;
            own.insert(name, 1.f);
            swapped.insert(turned, 1.f);
            for (const bool stance : {false, true}) {
                const auto a = in::select_trick(group, own, stance), b = in::select_trick(other, swapped, !stance);
                expect(a && b && *a == *b, "the same trick in the mirrored world");
                if (!a || !b || *a != *b) std::cout << "  " << name << " / " << turned << '\n';
            }
            ++rows;
        }
    expect(rows == 270, "TU3's 270 rows");
    for (const char* late : {"L_F_Kickflip", "L_BS_Shuvit", "BS_Varial", "SlideFs180"})
        expect(mw::other_flick(late) != late && mw::other_flick(mw::other_flick(late)) == late, "the late and the slide flicks change sides");
    expect(mw::other_flick("Fingerflip") == "Fingerflip" && mw::other_flick("StepForward") == "StepForward", "the others do not");

    // a leaning flick (TU3's Ollie) and its neighbours: a stick moved any way matches the same one as in the normal world
    const std::vector<in::GesturePattern> stock{{"Ollie", {{-.2457f, .9429f}, {.3714f, -.9086f}}, .3025f}, {"Kickflip", {{-.03f, .69f}, {.91f, -.42f}}, .3025f},
        {"Heelflip", {{-.29f, .62f}, {-.68f, -.71f}}, .3025f}, {"PopShuvit", {{.26f, .94f}, {.86f, .45f}, {.91f, -.36f}}, .3025f}};
    in::GestureRecognizer normal(stock), turned(mw::flipped_flicks(stock));
    std::size_t matched = 0;
    for (int n = 0; n < 4000; ++n) {
        const std::array<float, 2> down{some(-.5f, .5f), some(.6f, 1.f)}, up{some(-1, 1), some(-1, .2f)};
        for (int t = 0; t < 8; ++t) {
            const std::array<float, 2> at = t < 3 ? down : t < 6 ? up : std::array<float, 2>{};
            const auto a = normal.sample(at, {10, 0}), b = turned.sample({-at[0], at[1]}, {10, 0});
            expect(a == b, "the mirrored stick matches the same flick");
            matched += a.has_value();
        }
    }
    expect(matched > 1000, "the sticks did match flicks");
}

int main() {
    picture();
    skater();
    pad();
    flicks();
    if (!failures) std::cout << "mirror_world: all checks passed\n";
    return failures ? 1 : 0;
}
