// ==== skate 1 / 2 physics ==== Skate 1's own logic (research/SKATE1_PHYSICS.md). What it must do, on made-up numbers, and that its results
// stay the ones that were compared bit for bit with Skate 1's own code (`same`: a hash over many inputs).
#include "skate1_air.hpp"
#include "skate1_grind.hpp"
#include "skate1_ground.hpp"
#include "skate1_pumping.hpp"
#include "skate1_turning.hpp"
#include "skate3/anim/input/skate1_gestures.hpp"
#include "skate1_wipeout.hpp"

#include <cstdio>

namespace {
namespace s1 = skate3::viewer::skate1;
namespace in1 = skate3::anim::input::skate1;
namespace grind = skate3::viewer::reference::grind;
namespace wo = skate3::viewer::reference::wipeout;
using V = std::array<float, 4>;

int failures = 0;
void check(bool ok, const char* what) {
    if (ok) return;
    ++failures;
    std::printf("FAIL %s\n", what);
}
struct Hash {
    std::uint64_t value = 14695981039346656037ull;
    void operator()(float f) { value = (value ^ std::bit_cast<std::uint32_t>(f)) * 1099511628211ull; }
};
void same(const Hash& hash, std::uint64_t proven, const char* what) {
    if (hash.value == proven) return;
    ++failures;
    std::printf("FAIL %s: 0x%016llx, proven 0x%016llx\n", what, static_cast<unsigned long long>(hash.value), static_cast<unsigned long long>(proven));
}
std::uint32_t seed = 1;
float real(float low, float high) {
    seed = seed * 1664525u + 1013904223u;
    return low + (high - low) * (static_cast<float>(seed >> 8) / 16777216.f);
}
template <class Graph> void curve(Graph& g, float top) {
    float x = 0.f;
    for (std::size_t i = 0; i < g.x.size(); ++i) {
        g.x[i] = x;
        g.y[i] = real(0.f, top);
        x += real(0.05f, 0.3f);
    }
}
constexpr float dt = 1.f / 60.f;

void pumping() {
    s1::PumpingSettings s;
    curve(s.min_crouch_vs_ground_angle, 1.f);
    curve(s.compression_vs_ground_angle, 1.f);
    curve(s.compression_vs_deck_angle, 1.f);
    s.average_height = 0.8f;
    s.minimum_factor = 0.01f;
    s.height_change_damping = 0.5f;
    s.maximum_deceleration = 3.f;
    s.ground_compression_scale = s.deck_compression_scale = 1.f;
    s.pump_angle = 20.f;
    s.angular_speed_damping = 0.5f;
    s.effect_factor = 10.f;
    s.maximum_acceleration = 12.f;
    s.effect_factor_absorption = 1.f;
    s.maximum_velocity = 10.f;
    s.maximum_height_change = 0.03f;
    const auto ride = [&](float radius, float speed, float rise, Hash* hash) { // the last tick's push
        s1::Pumping p;
        float angle = 0.f, height = 0.8f;
        for (int k = 0; k < 20; ++k) {
            angle += speed * dt / radius;
            height += rise;
            const V normal{-std::sin(angle), std::cos(angle), 0.f, 0.f};
            p.update(s, {{radius * std::sin(angle), radius - radius * std::cos(angle), 0.f, 1.f}, normal, {height * normal[0], height * normal[1], 0.f, 0.f}, 0.3f, 0},
                     {speed, 0.f, 0.f, 0.f}, dt);
            if (hash) (*hash)(p.state.pump_acceleration), (*hash)(p.ideal_compression), (*hash)(p.state.ground_normal_absorption);
        }
        return p.state.pump_acceleration;
    };
    check(ride(4.f, 6.f, 0.01f, nullptr) > 0.f, "rising in a transition pumps");
    check(ride(4.f, 6.f, -0.01f, nullptr) < 0.f, "sinking in one brakes");
    check(ride(4.f, 10.5f, 0.01f, nullptr) == 0.f, "not above the top speed");
    check(ride(30.f, 6.f, 0.01f, nullptr) == 0.f && ride(-4.f, 6.f, 0.01f, nullptr) == 0.f, "nearly flat ground and a hump give nothing");
    Hash hash;
    for (int k = 0; k < 200; ++k) ride(real(1.f, 22.f), real(1.f, 11.f), real(-0.03f, 0.03f), &hash);
    same(hash, 0x69fa048e64327582ull, "pumping");
}

void air() {
    s1::BodySpinSettings s;
    curve(s.input_filter, 1.f);
    curve(s.maximum_change, 1.f);
    s.maximum_speed = 400.f;
    s.maximum_auto_speed = 5.f;
    s.minimum_auto_speed = 0.1f;
    s.maximum_heading_adjust = 120.f;
    s.smoothing = 0.1f;
    check(s1::manual_spin(s, 0.f, 1.f, s1::kFallingFilterRate) == 0.f, "no stick, no turning");
    Hash hash;
    for (int k = 0; k < 2000; ++k) {
        s1::ref::known_air::State a;
        s1::ref::known_air::ReckoningFields r;
        const auto up = [] {
            const V v{real(-0.8f, 0.8f), 1.f, real(-0.8f, 0.8f), 0.f};
            return s1::ref::normalize(v);
        };
        a.time_in_state_180 = real(0.f, 2.f);
        a.collision_time_196 = a.time_in_state_180 + real(-0.1f, 1.5f);
        a.landing_heading_valid_209 = k % 7 != 1;
        a.start_flipped_210 = k % 2 != 0;
        a.landing_normal_64 = up();
        a.landing_heading_80 = {real(-1.f, 1.f), real(-0.3f, 0.3f), real(-1.f, 1.f), 0.f};
        r.landing_normal_1152 = up();
        r.heading_axis_1200 = {real(-1.f, 1.f), real(-0.3f, 0.3f), real(-1.f, 1.f), 0.f};
        r.body_spin_speed_1572 = real(-6.f, 6.f);
        const float target = s1::known_air_spin(s, a, r, k % 3 ? 0.f : real(-1.f, 1.f), k % 5 < 2, dt);
        hash(target);
        hash(s1::follow_spin(s, r.body_spin_speed_1572, target, a.time_in_state_180));
    }
    same(hash, 0x06487156887079acull, "turning in the air");
    const V before{3.f, 2.f, -4.f, 0.f}, after = s1::relaunch_velocity(before);
    check(after[1] < before[1] && std::fabs(after[0]) < std::fabs(before[0]), "a fall out of a jump starts lower and shorter");
}

void ground() {
    const s1::FootForceSettings s{0.2f, 0.25f, 40.f, 60.f, 500.f};
    s1::FootForceInput in{1.f, 0.f, 8.f, true, true, {0.f, 1.f, 0.f, 0.f}, {0.f, 0.02f, 0.f, 0.f}};
    auto f = s1::foot_forces(s, in);
    check(f[0][1] == -60.f && f[1][1] == -60.f && f[0][6] == 0.2f && f[1][6] == -0.2f, "both feet press with the riding force at 8 m/s");
    in.front_wheels_down = false;
    f = s1::foot_forces(s, in);
    check(f[0][1] == -70.f && f[1][1] == -60.f, "the rising body adds only over wheels in the air");
    in.balance = -0.5f;
    f = s1::foot_forces(s, in);
    check(f[0][1] == -140.f && f[1][1] == 0.f, "in a manual one foot takes it all");
    in = {0.f, 0.f, 8.f, true, true, {0.f, 1.f, 0.f, 0.f}, {}};
    check(s1::foot_forces(s, in)[0][1] == 0.f, "nothing in the first tick after a reset");
    const V d = s1::com_to_deck({{{0.f, 0.f, -1.f, 0.f}, {0.f, 1.f, 0.f, 0.f}, {1.f, 0.f, 0.f, 0.f}, {5.f, 6.f, 7.f, 0.f}}}, {0.5f, 1.f, 0.25f, 0.f}, {0.25f, 0.125f, 0.f, 0.f});
    check(d[0] == 0.25f && d[1] == 0.875f && d[2] == -0.25f, "the body over the board is turned by the skeleton root and by nothing else");

    // Skate 2: off a wall he left standing sideways, turned upright in the air; the landing tick still has the wall's frame.
    using Frame = skate3::viewer::reference::Frame;
    const Frame wall{{{1.f, 0.f, 0.f, 0.f}, {0.f, 0.f, -1.f, 0.f}, {0.f, 1.f, 0.f, 0.f}, {}}};
    const Frame upright{{{1.f, 0.f, 0.f, 0.f}, {0.f, 1.f, 0.f, 0.f}, {0.f, 0.f, 1.f, 0.f}, {}}};
    s1::Skate2BodyFrame body;
    const auto after = [&](std::uint32_t state, bool own_arc) { body.tick(wall, 103u, false); body.tick(upright, state, own_arc); return s1::com_to_deck(*body.kept, {0.f, 1.f, 0.f, 0.f}, {})[1]; };
    for (const std::uint32_t keeps : {201u, 300u, 500u, 501u, 502u, 503u, 600u, 601u, 602u}) check(after(keeps, false) == 0.f, "a state that keeps the frame of the body");
    for (const std::uint32_t writes : {100u, 101u, 102u, 103u, 105u, 200u, 400u, 404u, 701u}) check(after(writes, false) == 1.f, "a state that writes the frame of the body");
    check(after(200u, true) == 0.f, "a fall on the body's own arc keeps it");
}

void fall() {
    wo::RagdollDriveSettings s{};
    s.strength = {1.f, 1.f};
    for (auto& bone : s.bone) bone = {};
    s.bone[4][0] = 0.6f;
    s.bone[4][1] = 0.2f;
    const auto first = s1::fall_strengths(s, 1.5f, 0.f), half = s1::fall_strengths(s, 1.5f, 0.75f), last = s1::fall_strengths(s, 1.5f, 2.f);
    check(first.bones[4].strengths == std::array{0.6f, 0.6f} && last.bones[4].strengths == std::array{0.2f, 0.f}, "a limb goes from its first strength to its last");
    check(std::fabs(half.bones[4].strengths[0] - 0.25f) < 1e-6f, "with the cube of the time left");

    const auto closes = [&](const std::array<std::uint32_t, 4>& d) { return 1.f / std::fma(std::bit_cast<float>(d[1]), dt, 1.f); };
    check(std::fabs(closes(s1::soft_drive(0.2f, dt)) - 0.2f) < 1e-6f, "a limp joint closes its strength of the gap in a tick");
    check(closes(s1::soft_drive(3.f, dt)) == 1.f, "at most all of it");
    check(s1::soft_drive(0.f, dt)[3] == 1u && s1::soft_channel(3, 0.9f, dt)[3] == 1u, "no strength is no drive; colliding does not hold the place");
    check(s1::soft_channel(4, 0.4f, dt)[3] == 1u && s1::soft_channel(4, 0.6f, dt)[3] == 0u, "a limp joint holds its place above half strength");

    wo::RecoverySettings wait{};
    wait.maximum_time = 6.f;
    constexpr std::uint32_t button = 0x0010'0000u;
    const auto up = [&](wo::State& w, bool forbidden, bool pressed, bool still, float time) {
        w.over = still;
        w.time = time;
        s1::manage_recovery(w, forbidden ? 1u : 0u, pressed ? button : 0u, wait);
        return w.request_teleport;
    };
    wo::State soon{}, late{}, alone{}, never{};
    check(!up(soon, false, true, false, 0.5f) && up(soon, false, false, true, 0.8f), "the button works as soon as the body lies still");
    check(!up(late, false, true, false, 1.6f) && up(late, false, false, false, 1.7f), "or after 1.6 s");
    check(!up(alone, false, false, true, 5.9f) && up(alone, false, false, true, 6.1f), "without it only at the time limit");
    check(!up(never, true, true, true, 7.f), "never while something forbids it");
}

void turning() {
    in1::TurnSettings s;
    curve(s.turn_by_speed, 1.f);
    curve(s.quickness, 1.f);
    curve(s.quickness_step, 1.f);
    curve(s.wobble_blend, 1.f);
    s.direction_slow = {0.01f, 0.04f, 0.01f, 0.05f};
    s.direction = {0.03f, 0.02f, 0.01f, 0.04f};
    s.lean_slow = {0.02f, 0.05f, 0.f, 0.1f};
    s.lean = {0.1f, 0.3f, 0.f, 0.08f};
    s.quickness_max_delta = 0.01f;
    s.max_lean = 0.9f;
    s.quickness_max_lean_delta = 0.08f;
    s.holding_down = 0.08f;
    s.holding_minimum = 0.005f;
    s.holding_up = 0.03f;
    s.physics_weight = 0.4f;
    s.input_quickness_max = 0.03f;
    s.input_quickness_blend = 0.02f;
    s.holding_integral = 0.1f;
    s.direction_max = 0.12f;
    s.wobble_scalar = 0.3f;
    s.holding_acceleration = 0.01f;
    s.full_speed = 16.f;
    Hash hash;
    in1::TurnState state;
    float stick = 0.f;
    for (int k = 0; k < 4000; ++k) {
        if (k % 25 == 0) stick = real(-1.f, 1.f);
        const auto t = in1::condition_turn(state, {real(0.f, 18.f), k % 3 ? 0.f : real(0.f, 1.f), stick * 0.8f, stick}, s);
        for (const float f : {t.turn, t.target, t.stick, t.quickness, t.direction, t.holding}) hash(f);
    }
    same(hash, 0x4ef877ec114f3382ull, "steering");

    in1::TurnHandOver over;
    in1::Turning t;
    t.turn = t.target = 0.6f;
    check(over.update(t, false, false)[0] == -0.6f, "the lean is the angle");
    const float before = over.update(t, false, false)[0];
    t.turn = t.target = -0.6f; // now fakie: the other side
    const float step = over.update(t, true, false)[0] - before;
    check(std::fabs(step - 0.015f) < 1e-6f, "after a switch to fakie the lean creeps over");
    for (int k = 0; k < 40; ++k) over.update(t, true, false);
    check(over.update(t, true, false)[0] == 0.6f, "and is there after 40 ticks");
}

void rails() {
    const auto edge = [](V a, V b) {
        grind::Primitive p;
        p.start = a;
        p.end = b;
        return p;
    };
    const std::vector<grind::Primitive> edges{edge({0, 1, 0, 0}, {0, 1, 4, 0}), edge({0.3f, 1, 0, 0}, {0.3f, 1, 4, 0}), edge({2, 1, 0, 0}, {2, 1, 4, 0})};
    check(s1::trajectory_box_filter({0, 1, 2}, edges, {-1, 0, 0, 0}) == std::vector<std::size_t>{0, 2}, "of two edges 0.3 m apart the nearer one counts");
    check(s1::trajectory_box_filter({0, 1, 2}, edges, {1, 0, 0, 0}) == std::vector<std::size_t>{1, 2}, "seen from the other side the other");

    const auto candidate = [](float distance, float along) {
        grind::GrindTrajectoryCandidate c;
        c.distance = distance;
        c.direction = {0, 0, 1, 0};
        c.approach = {std::sqrt(1.f - along * along), 0, along, 0};
        return c;
    };
    const auto best = s1::best_grind({candidate(0.1f, 0.2f), candidate(0.4f, 0.9f), candidate(0.9f, 1.f)}, 0.5f);
    check(best && best->distance == 0.4f, "within reach the rail he rides along most");
    const auto far = s1::best_grind({candidate(0.9f, 1.f), candidate(0.7f, 0.f)}, 0.5f);
    check(far && far->distance == 0.7f && !s1::best_grind({}, 0.5f), "else the nearest");
}
} // namespace

// The rows of Skate 1's table in which it is not Skate 3's: 6 in each of the four groups for slides, none elsewhere.
void flicks() {
    namespace in = skate3::anim::input;
    int changed = 0;
    for (std::size_t g = 0; g < 7; ++g) {
        const auto group = static_cast<in::GestureGroup>(g);
        const auto rows = in::gesture_mapping_table(group);
        const auto find = [&](std::string_view name) -> const in::GestureMappingRow* { for (const auto& r : rows) if (r.gesture == name) return &r; return nullptr; };
        for (const auto& row : rows) {
            const auto* own = find(in::skate1::trick_row(group, row.gesture));
            if (!own) { check(false, "a flick's row exists"); continue; }
            changed += own->normal != row.normal;
        }
    }
    check(changed == 24, "24 flicks give another trick");
    check(in::skate1::trick_row(in::GestureGroup::Tail90, "360Flip") == "VarialKickflip", "360 flip out of a tail slide");
    check(in::skate1::trick_row(in::GestureGroup::Tail90, "90_360Flip") == "90_360Flip", "the slide's own flick stays whole");
    check(in::skate1::trick_row(in::GestureGroup::Square, "360Flip") == "360Flip", "360 flip on the ground");
    int files = 0;
    const auto input = in::skate1::load_gestures([&](std::string_view) { ++files; return std::string("global_tolerance_dist 0.4\npattern A\ncoord 0 0\ncoord 0 1\n"); }, {10, 10});
    check(files == 5 && input.recognizers().size() == 5, "five flick files");
}

int main() {
    pumping();
    air();
    ground();
    fall();
    turning();
    rails();
    flicks();
    std::printf(failures ? "skate 1: %d failures\n" : "skate 1: ok\n", failures);
    return failures ? 1 : 0;
}
