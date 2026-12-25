// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 / 2 physics ==== Skate 2 on foot: the walk (skate2_offboard_walk.hpp) on made-up ground with made-up clips, the feet,
// standing and which state is next (skate2_offboard_feet / _ground / _owner.hpp). The numbers themselves were checked against the game's own code (research/SKATE2_PHYSICS.md, section 6).
#include "skate2_offboard_owner.hpp"

#include <cstdio>
#include <functional>
#include <string>

using namespace skate3;
using namespace skate3::viewer::reference;
using namespace skate3::viewer::reference::skate2_walk;

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (ok) return;
    ++failures;
    std::printf("FAIL %s\n", what);
}
using Ground = std::function<float(float z)>;
// Level ground at a height that depends on z alone.
StepWorld world_of(const Ground& ground) {
    StepWorld w;
    w.path = [ground](const Trajectory& path, float) {
        QueryResult hit = QueryResult::miss();
        for (float t = 0.f; t <= path.duration; t += 0.001f) {
            const V4 at = madd(scale(kHalfFall, t), t, madd(path.velocity, t, path.position));
            if (at[1] > ground(at[2])) continue;
            hit.contact_position = {at[0], ground(at[2]), at[2], 0.f};
            hit.contact_normal = kUp;
            hit.contact_time = t;
            break;
        }
        return hit;
    };
    w.triangles = [ground](const V4& low, const V4& high) {
        const float y = ground((low[2] + high[2]) * 0.5f), x0 = low[0] - 1.f, x1 = high[0] + 1.f, z0 = low[2] - 1.f, z1 = high[2] + 1.f;
        if (y < low[1] || y > high[1]) return std::vector<GroundTriangle>{};
        return std::vector<GroundTriangle>{{{V4{x0, y, z0}, V4{x0, y, z1}, V4{x1, y, z0}}, 7}, {{V4{x1, y, z0}, V4{x0, y, z1}, V4{x1, y, z1}}, 7}};
    };
    w.edges = [](const V4&, const V4&) { return std::vector<std::array<V4, 2>>{}; };
    return w;
}
// A run of 3 m/s: a tenth of a second on the foot, a tenth off it, a fifth in the air; the body 1 m up.
std::vector<anim::AnimationAttribute> clip(int stage) {
    std::vector<anim::AnimationAttribute> out;
    const auto add = [&](const char* name, int id, std::initializer_list<float> v) {
        anim::AnimationAttribute a{};
        a.name = anim::encode_name(name);
        a.kind = v.size() == 3 ? 1 : 0;
        a.sequence_id = id;
        std::size_t i = 0;
        for (const float x : v) a.payload[i++] = std::bit_cast<std::uint32_t>(x);
        out.push_back(a);
    };
    for (int n = 0; n < 12; ++n) {
        const int id = (stage + n) % 12, phase = id % 3;
        const float time = phase == 2 ? 0.2f : 0.1f, up = 4.905f * 0.2f;
        add("SequenceStateLength", id, {time});
        if (n == 0) add("SequenceStateRawTime", id, {0.f});
        add("DCOMFOOT", id, {0.f, 1.f, -0.3f + 0.3f * static_cast<float>(phase)});
        add("SCOMSTART", id, {0.f, phase == 0 ? -up : phase == 2 ? up : 0.f, 3.f});
        add("DCOMSTARTEND", id, {0.f, 0.f, 3.f * time});
        add("SCOMEND", id, {0.f, phase == 1 ? up : phase == 2 ? -up : 0.f, 3.f});
    }
    return out;
}
struct Seen { std::vector<V4> bodies; std::vector<std::pair<std::string, float>> steps; bool lost{}, held = true; };
Seen walk(const Ground& ground, int ticks) {
    WalkTuning tuning;
    for (std::size_t i = 0; i < 8; ++i) tuning.speed.x[i] = tuning.speed.y[i] = -1.f + 2.f * static_cast<float>(i) / 7.f;
    tuning.long_air = 1.f;
    const StepWorld world = world_of(ground);
    const std::vector<anim::MotionGraphAttribute> wishes{{anim::encode_name("Speed"), 1.f}};
    StepCandidates kept;
    StepResult first, second;
    Seen seen;
    Walk w;
    w.start(kIdentity, {0.f, 0.f, 3.f, 0.f});
    w.first_foot(0);
    w.feet = {V4{0.f, 0.f, 0.f, 0.f}, V4{0.f, 0.f, 0.f, 0.f}};
    int stage = 0;
    float time = 0.f, length = 0.1f;
    for (int tick = 0; tick < ticks; ++tick) {
        if (tick) {
            const auto clips = w.take_steps(kWalkFrame, first, second, tuning);
            seen.held &= clips.speed.has_value();
            if (clips.speed) time += kWalkFrame * *clips.speed;
            for (const char* name : {"StairsUP", "StairsDN", "AutoJump"})
                for (const auto& a : clips.attributes) if (a.name == anim::encode_name(name)) { seen.steps.push_back({name, w.path.body(true)[2]}); break; }
            if (time >= length) {
                time -= length;
                stage = (stage + 1) % 12;
                length = stage % 3 == 2 ? 0.2f : 0.1f;
            }
        }
        const StepInput& next = w.plan(kWalkFrame, clip(stage), wishes, {}, false, tuning);
        first = {};
        find_step(next, kept, first, world);
        const WalkBody body = w.move(tuning);
        seen.lost |= body.lost;
        if (tick) seen.bodies.push_back(body.body);
        second = {};
        if (const auto* after = w.plan_second(first)) find_step(*after, kept, second, world);
    }
    return seen;
}
bool said(const Seen& s, const char* name) {
    for (const auto& [n, z] : s.steps) if (n == name) return true;
    return false;
}
// He stands with his root `height` over level ground, a line under each foot, unless a foot has none.
struct Stand {
    SkeletonRootFrames roots;
    foot_ik::FootIkState ik;
    skate2_offboard::Owner owner{[] { skate2_offboard::Settings s; s.turn_rate = 135.f; s.fastest = 11.f; return s; }(),
                                 {world_of([](float) { return 0.f; }), {}}};
    std::array<bool, 2> ground{true, true};
    std::optional<V4> wall;
    V4 velocity{};
    float turn{}, time{};
    bool steered{};
    explicit Stand(float height) {
        roots.animation_to_world = kIdentity;
        roots.animation_to_world[3] = {0.f, height, 0.f, 0.f};
        roots.world_to_animation = inverse_rigid(roots.animation_to_world);
        owner.world.room = {[this](const V4&, const V4&, float) { return wall; }, [](const V4&, const V4&, float) { return std::optional<V4>(kUp); }};
    }
    skate2_offboard::Tick tick() {
        skate2_offboard::Tick t{roots, ik};
        for (std::size_t i = 0; i < 2; ++i) {
            const float x = i == 0 ? 0.1f : -0.1f;
            t.lines[i] = {{x, 0.f, 0.f, 0.f}, kUp, 0, ground[i]};
            t.bones[2 * i] = t.bones[2 * i + 1] = kIdentity;
            t.bones[2 * i][3] = {x, 0.05f, 0.f, 0.f};
            t.bones[2 * i + 1][3] = {x, 0.05f, 0.1f, 0.f};
        }
        t.effective = roots.animation_to_world;
        t.velocity = velocity;
        t.up = 1.f;
        t.turn = turn;
        t.time = time;
        t.steered = steered;
        return t;
    }
    void enter(std::uint32_t next, std::uint32_t before) { owner.enter(next, before, tick()); time = 1.f; }
    void run(int ticks) { for (int i = 0; i < ticks; ++i) owner.update(tick()); }
    const Frame& root() const { return roots.animation_to_world; }
};
void standing() {
    Stand high(0.1f);
    high.enter(500, 100);
    high.run(1);
    check(std::fabs(high.root()[3][1] - 0.08f) < 1e-5f, "standing, a fifth of the way down to the ground each tick");
    high.run(40);
    check(std::fabs(high.root()[3][1]) < 1e-3f && !high.owner.feet.falls, "until he is on it");
    check(high.owner.feet_down() == std::array<bool, 2>{true, true}, "with both feet down");
    high.turn = 1.f;
    high.run(1);
    check(std::fabs(std::fabs(std::atan2(high.root()[2][0], high.root()[2][2])) - 135.f * 0.0174532925f / 60.f) < 1e-4f, "he turns on the spot at the game's rate");

    Stand lost(0.f);
    lost.enter(500, 100);
    lost.ground = {false, false};
    lost.run(20);
    check(!lost.owner.feet.falls, "no ground under both feet for a third of a second");
    lost.run(1);
    check(lost.owner.feet.falls, "and he falls");

    Stand room(0.f);
    room.enter(500, 100);
    room.steered = true;
    room.run(2);
    check(room.owner.standing.may_walk, "with room ahead he may walk off");
    room.wall = normalize(V4{0.6f, 0.f, -0.6f, 0.f});
    room.run(2);
    check(!room.owner.standing.may_walk && room.owner.standing.along_wall != 0.f, "at a wall he turns along it");

    Stand fast(0.f);
    fast.velocity = {0.f, 0.f, 12.f, 0.f};
    fast.enter(500, 502);
    check(fast.owner.too_fast(), "too fast out of the air to stay on his feet");
    fast.enter(504, 500);
    check(fast.owner.too_fast(), "or to walk on");
    Stand slow(0.f);
    slow.enter(504, 500);
    slow.owner.body.moves = true;
    slow.owner.body.body = {1.f, 1.f, 2.f, 0.f};
    slow.run(1);
    check(!slow.owner.too_fast() && slow.root()[3] == V4{1.f, 1.f, 2.f, 0.f}, "walking, he is where the steps take his body");
}
void next_states() {
    using skate2_ground::next_state;
    skate2_ground::Wishes w;
    w.walks = true;
    check(next_state(500, w) == 504 && next_state(502, w) == 504 && next_state(504, w) == 504, "a walking clip walks");
    w.stands = true;
    check(next_state(504, w) == 500 && next_state(500, w) == 504, "both wishes change the state he is in");
    w = {};
    check(next_state(500, w) == 300 && next_state(504, w) == 300, "without a wish or a board he falls");
    w.holds_board = w.may_mount = true;
    check(next_state(500, w) == 200 && next_state(504, w) == 100, "with the board he gets on");
    w.lost = true;
    check(next_state(504, w) == 300, "a walk that lost its body falls");
    w.wipes_out = w.stands = true;
    check(next_state(500, w) == 300 && next_state(502, w) == 300, "a fall comes first");
}
} // namespace

int main() {
    standing();
    next_states();
    const Seen level = walk([](float) { return 0.f; }, 120);
    check(level.held && !level.lost, "on level ground the walk holds");
    check(level.steps.empty(), "level ground is a run");
    check(std::fabs(level.bodies.back()[2] - level.bodies.front()[2] - 3.f * 118.f / 60.f) < 0.4f, "at the speed of the clips");
    bool smooth = true, high = true;
    for (std::size_t i = 1; i < level.bodies.size(); ++i) {
        smooth &= std::fabs(level.bodies[i][2] - level.bodies[i - 1][2] - 0.05f) < 0.03f;
        high &= level.bodies[i][1] > 0.8f && level.bodies[i][1] < 1.2f;
    }
    check(smooth, "without a jerk from foot to foot");
    check(high, "about a metre over the ground");

    const Seen up = walk([](float z) { return z > 2.f ? 0.3f : 0.f; }, 120);
    check(said(up, "StairsUP") && !up.lost, "a step up is a stair");
    check(std::fabs(up.bodies.back()[1] - level.bodies.back()[1] - 0.3f) < 0.1f, "and lifts the body");
    const Seen down = walk([](float z) { return z > 2.f ? -1.f : 0.f; }, 120);
    check(said(down, "AutoJump") && !down.lost, "a drop of a metre is jumped");
    check(down.bodies.back()[1] < 0.3f, "and leads down");

    StepCandidates kept;
    StepResult hole;
    find_step({{0.f, 0.f, 0.f, 0.f}, {0.f, 1.f, 0.f, 0.f}, {0.f, -1.f, 1.f, 0.f}, {0.f, -1.f, 3.f, 0.f}, 0.1f, 0.1f, 0.f, 0.6f, false, true, false}, kept, hole,
              world_of([](float) { return -100.f; }));
    check(hole.valid && hole.position[1] < -20.f, "over a hole the step is the end of a two second fall");
    std::printf(failures ? "%d failed\n" : "skate2_offboard ok\n", failures);
    return failures != 0;
}
