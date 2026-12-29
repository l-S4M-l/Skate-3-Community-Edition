// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 / 2 physics ==== Skate 2 on foot: the walk (skate2_offboard_walk.hpp) on made-up ground with made-up clips, the feet,
// standing and which state is next (skate2_offboard_feet / _ground / _owner.hpp). The numbers themselves were checked against the game's own code (research/SKATE2_PHYSICS.md, section 7).
#include "../../viewer/examples/dmo_physics.hpp"
#include "offboard_owner.hpp"

#include <algorithm>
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
    skate2_offboard::Owner owner{[] { skate2_offboard::Settings s; s.fastest = 11.f; return s; }(),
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
    check(std::fabs(std::fabs(std::atan2(high.root()[2][0], high.root()[2][2])) - 500.f * 0.0174532925f / 60.f) < 1e-4f, "he turns on the spot at the game's rate");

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
    w = {};
    w.on_deck = true;
    check(next_state(504, w) == 505 && next_state(502, w) == 505, "over the deck he lands on it");
    w = {};
    check(next_state(505, w) == 505 && next_state(502, w) == 300, "and waits for it");
    w.air = w.landed = true;
    check(next_state(505, w) == 100, "on it he rides");
    w.landed = false;
    check(next_state(505, w) == 502 && next_state(502, w) == 502, "a clip in the air falls");
}
// Off a ledge two metres up, his body a metre over his feet.
void falling() {
    skate2_air::Settings s;
    s.jump_height = 0.7f;
    s.turn = 0.16f;
    s.turn_change = 0.02f;
    s.ease.x = {0.f, 0.05f, 0.1f, 0.15f, 0.2f, 0.25f, 0.3f, 0.35f};
    s.ease.y = {0.f, 0.25f, 0.5f, 0.75f, 1.f, 1.f, 1.f, 1.f};
    int looks = 0;
    const auto fall = [&](skate2_air::Launch start, bool ground, int ticks) {
        skate2_air::Air air;
        air.enter(s, start, [&](const trajectory::Trajectory& path, float) {
            ++looks;
            trajectory::QueryResult hit = trajectory::QueryResult::miss();
            if (ground) for (hit.contact_frame = 0; path.position_at(static_cast<float>(hit.contact_frame) / 60.f)[1] > -1.f;) ++hit.contact_frame;
            if (ground) hit.contact_time = static_cast<float>(hit.contact_frame) / 60.f;
            return hit;
        });
        V4 at = start.position, speed = start.velocity;
        for (int i = 0; i < ticks && !air.falls && !air.landed; ++i) {
            air.update(s, {at, speed, start.forward, 1.f, at[1] + 1.f, static_cast<float>(i) / 60.f, 1.f / 60.f, false, false});
            speed = air.now.velocity;
            at = air.body;
        }
        return air;
    };
    const skate2_air::Launch off{{0.f, 1.f, 0.f, 0.f}, {0.f, 0.f, 3.f, 0.f}, offboard::landing_deck::GRAVITY, {0.f, 0.f, 1.f, 0.f}, {0.f, 1.f, 0.f, 0.f}, false, false};
    const auto lands = fall(off, true, 200);
    check(looks == 1 && lands.landed && !lands.falls && lands.stands_after(), "he looks for the ground once and lands on his feet");
    check(lands.frame > 36 && lands.frame < 42 && std::fabs(lands.now.landing_velocity[1] + 6.26f) < 0.2f, "after 0.64 seconds, at 6.3 m/s");
    check(fall(off, false, 200).falls && fall(off, false, 200).frame == 8, "over nothing he falls after a tenth of a second");
    auto aside = off;
    aside.forward = {1.f, 0.f, 0.f, 0.f};
    check(fall(aside, true, 200).falls, "landing side on he falls");
    auto jump = off;
    jump.jumps = true;
    const auto up = fall(jump, true, 23);
    check(up.body[1] > 1.6f && up.body[1] < 1.72f && std::fabs(up.body[2] - 0.5f) < 0.03f, "a standing jump is 0.7 high, half way to a metre ahead at the top");
    auto deck = kIdentity;
    check(skate2_air::board_in_place(kIdentity, deck, false), "he gets on a board that is where the clip has it");
    deck[3][0] = 0.25f;
    check(!skate2_air::board_in_place(kIdentity, deck, false) && skate2_air::board_in_place(kIdentity, deck, true), "a quarter of a metre off only in the air");
    deck = {V4{0.f, 0.f, -1.f, 0.f}, V4{0.f, 1.f, 0.f, 0.f}, V4{1.f, 0.f, 0.f, 0.f}, V4{}};
    check(!skate2_air::board_in_place(kIdentity, deck, true), "across his feet never");
}
// The deck a metre and a half under him, still.
void jumping() {
    // A ball against ground whose height depends on z alone, sampled: from above, along it, or out of it from below.
    const auto line_in = [](Ground ground) {
        return [ground](const V4& from, const V4& to, float radius) {
            skate2_jump::Hit hit;
            const bool below = from[1] < ground(from[2]);
            for (int i = 0; i <= 4000 && !hit; ++i) {
                const V4 at = madd(sub(to, from), static_cast<float>(i) / 4000.f, from);
                for (const float side : {-radius, 0.f, radius}) {
                    const float y = ground(at[2] + side);
                    if (below ? side == 0.f && y < at[1] : y > at[1] - radius) hit = trajectory::SurfaceHit{{at[0], y, at[2] + side, 0.f}, {0.f, 1.f, 0.f, 0.f}};
                    if (hit) break;
                }
            }
            return hit;
        };
    };
    const auto look = [&](const Ground& ground, float ahead = 0.f) {
        skate2_jump::Landing place;
        place.ask(kIdentity, 0.f, ahead, line_in(ground));
        check(!place.ready(), "where he comes down is known in the next tick");
        place.tick();
        check(place.ready(), "and good from then on");
        return place;
    };
    const auto at = [](const skate2_jump::Landing& p, float z, float y) { return std::fabs(p.place[2] - z) < 0.01f && std::fabs(p.place[1] - y) < 0.01f; };
    const auto level = look([](float) { return 0.f; });
    check(at(level, 0.75f, 0.f) && !level.blind, "without the stick he jumps 0.75 ahead");
    check(at(look([](float) { return 0.f; }, -1.f), -1.f, 0.f), "with it as far as it says");
    check(at(look([](float z) { return z > 0.5f ? 0.4f : 0.f; }), 0.75f, 0.4f), "up on to a step");
    check(at(look([](float z) { return z > 0.6f ? 3.f : 0.f; }), 0.f, 0.f), "straight up in front of a wall");
    const auto edge = look([](float z) { return z > 0.5f ? -20.f : 0.f; });
    check(at(edge, 0.42f, 0.f) && !edge.blind, "at a drop too deep he stays on this side");
    const auto nothing = look([](float z) { return std::fabs(z) < 0.2f ? 0.f : -20.f; });
    check(nothing.blind, "with no ground at all it is a leap of faith");
    auto old = level;
    for (int i = 0; i < 30; ++i) old.tick();
    check(!old.ready(), "half a second later the place is forgotten");

    skate2_jump::Settings s;
    s.body_height.x = {0.f, 0.1f, 0.2f, 0.3f, 0.4f, 0.6f, 0.8f, 1.f};
    s.body_height.y.fill(0.9f);
    s.height.x = {-1.f, 0.f, 0.65f, 1.f};
    s.height.y = {0.28f, 0.57f, 0.74f, 0.87f};
    const V4 body{0.f, 1.f, 0.f, 0.f};
    skate2_jump::Jump jump;
    jump.enter(s, level, {}, body);
    float top = 0.f;
    skate2_jump::Input in;
    in.height = 0.1f;
    in.deck = {0.f, 0.f, 1.f, 0.f};
    for (int i = 0; i < 200 && !jump.landed; ++i) {
        jump.update(in);
        top = std::max(top, jump.body[1]);
        check(jump.steers == (i < 3 ? 1.75f : 0.5f), "a deck ahead steers him, most at the start");
    }
    check(jump.landed && std::fabs(top - 1.57f) < 0.005f && length(sub(jump.body, {0.f, 0.9f, 0.75f, 0.f})) < 0.08f, "one arc up and down on to the place");
    check(!jump.misses(false), "and stands");
    jump.enter(s, nothing, {}, body);
    in.deck = {0.f, 0.f, -1.f, 0.f};
    in.ahead = 1.f;
    jump.update(in);
    check(jump.steers == 0.f, "a deck the other way does not");
    while (!(jump.left < 0.08f)) jump.update(in);
    check(jump.misses(false) && !jump.misses(true), "a leap of faith ends in a fall, unless he gets on the board");
}
void on_to_the_deck() {
    namespace deck = offboard::landing_deck;
    deck::Settings s;
    s.deck_min_uprightness = 0.7f;
    s.approximate_com_height = 0.95f;
    deck::AssistInput in{};
    in.processed.up_544 = in.processed.board_up_80 = {0.f, 1.f, 0.f, 0.f};
    in.position = {0.f, 2.f, 0.f, 0.f};
    in.maximum_velocity_change = 1.f;
    deck::Manager m;
    m.skate2 = true;
    check(m.assist(in, s).has_value() && m.fill().can_land_316 == false, "until the way is looked at it is not free");
    m.query_submitted();
    m.sync(std::nullopt, {}, [](const deck::Manager&) { return V4{}; });
    check(m.fill().can_land_316, "nothing in the way, he may land");
    check(!m.update(in.processed, s).query && m.update(in.processed, s).can_land, "and does not look again");
}
// A bar two metres long, a metre up at z, facing him at the origin; `id` its own, `x` its middle.
offboard::grab_scene::RecordInput bar_input(std::uint32_t id, float x, float z, bool faces_him = true, float rise = 0.f) {
    auto shape = std::make_shared<offboard::grab_scene::Geometry>();
    shape->id = 1;
    shape->points = {{-1.f, 0.f, 0.f, 0.f}, {1.f, rise, 0.f, 0.f}};
    shape->approach_vectors = {{0.f, 0.f, faces_him ? -1.f : 1.f, 0.f}};
    offboard::grab_scene::RecordInput in;
    in.descriptor = {2, id};
    in.geometry = shape;
    in.frame = kIdentity;
    in.frame[3] = {x, 1.f, z, 1.f};
    return in;
}
offboard::grab_scene::Record bar(std::uint32_t id, float x, float z, bool faces_him = true, float rise = 0.f) {
    return offboard::grab_scene::Record::from_geometry(bar_input(id, x, z, faces_him, rise));
}
// His body on foot is always "partial" (82997D28); only a drive weakened by a contact counts against the 0.4 seconds (8238C29C).
void keeping_hold() {
    namespace obo = viewer::offboard_owner;
    namespace wpo = viewer::wipeout_owner;
    auto owner = std::make_unique<obo::Owner>(offboard::settings::Settings{}, offboard::ground_lifecycle::CollisionSettings{}, offboard::ground_geometry::State{},
                                              offboard::board_manager::Owner{}, offboard::board_manager::runtime::LiveState{});
    owner->skate2 = std::make_unique<skate2_offboard::Owner>(skate2_offboard::Settings{}, skate2_offboard::World{});
    auto& b = owner->settings.board;
    b.extent_0 = b.extent_16 = {1.f, 0.5f, 0.5f, 0.f};
    b.offset_32 = {0.f, 1.f, 0.f, 0.f};
    b.margin_444 = 0.25f;
    b.angle_436 = b.angle_440 = 50.f;
    b.angle_452 = b.angle_456 = 80.f;
    const auto edge = bar_input(8, 0.f, 0.6f);
    offboard::grab_scene::Object object;
    object.frame = edge.frame;
    object.splines.push_back({edge.descriptor, edge.geometry});
    owner->grab_registry.objects.objects.push_back(object);
    wpo::Owner body{wpo::StockSettings{}};
    body.partial_ragdoll = obo::driven_policy(3).partial_ragdoll;
    check(body.partial_ragdoll, "on foot his body is half a ragdoll by its mode");
    obo::Processed p{};
    p.effective_192 = kIdentity;
    p.flags_2476 = 0x400000u;
    offboard_pushing::Tuning t;
    t.skeleton_distance = 0.7f;
    offboard_pushing::State s{t};
    const V4 hips{0.f, 1.f, 0.f, 0.f}, left{0.3f, 1.f, 0.6f, 0.f}, right{-0.3f, 1.f, 0.6f, 0.f};
    s.reach_base = hips;
    s.grip_offset = 1.f;
    const auto holds = [&](int ticks) {
        bool held = true;
        for (int i = 0; i < ticks; ++i) held = held && obo::skate2_hold(*owner, p, s, left, right, hips, {2, 8}, &body, false).holds;
        return held;
    };
    check(holds(120), "he keeps hold for as long as he likes");
    body.feedback.flags.recovering = true;
    check(holds(20) && !holds(10), "something that runs into him makes him let go after 0.4 seconds");
}
// The start of a demo at a teleport wipes the last walk, not what makes him walk as in Skate 2.
void starting_afresh() {
    namespace obo = viewer::offboard_owner;
    obo::Owner owner(offboard::settings::Settings{}, offboard::ground_lifecycle::CollisionSettings{}, offboard::ground_geometry::State{}, offboard::board_manager::Owner{},
                     offboard::board_manager::runtime::LiveState{});
    skate2_offboard::Settings settings;
    settings.fastest = 11.f;
    owner.skate2 = std::make_unique<skate2_offboard::Owner>(settings, skate2_offboard::World{});
    const auto* walker = owner.skate2.get();
    owner.landing.manager.skate2 = true;
    owner.skate2->state = owner.skate2->left = 504;
    owner.skate2->walk.on = owner.skate2->fast = true;
    owner.start_clean();
    check(owner.landing.manager.skate2 && owner.skate2.get() == walker && walker->settings.fastest == 11.f, "a fresh start keeps the set's own rules");
    check(walker->state == 0 && walker->left == 0 && !walker->walk.on && !walker->fast, "and nothing of the last walk");
}
// 82990280, 829959A8: how far the step threw his capsule off counts while he stands, also in his first tick on foot, when no impulse is told yet.
void pushed_on_his_first_tick() {
    namespace obo = viewer::offboard_owner;
    namespace wpo = viewer::wipeout_owner;
    const obo::Owner owner(offboard::settings::Settings{}, offboard::ground_lifecycle::CollisionSettings{}, offboard::ground_geometry::State{}, offboard::board_manager::Owner{},
                           offboard::board_manager::runtime::LiveState{});
    wpo::Owner body{wpo::StockSettings{}};
    body.collision_pose_error = {0.f, 0.1573f, 0.f, 0.f};
    SkeletonRootFrames roots;
    foot_ik::FootIk feet;
    obo::Context c;
    c.wipeout = &body;
    c.roots = &roots;
    c.foot_ik = &feet;
    check(!body.feedback.flags.has_impulse && obo::skate2_tick(owner, c).push[1] == 0.1573f, "the push counts without an impulse");
}
// 82B6D560: in the air the clips hear that the landing is found, in a jump on the spot they do not (82B748A0 leaves it).
void tells_of_the_landing() {
    namespace obo = viewer::offboard_owner;
    obo::Owner owner(offboard::settings::Settings{}, offboard::ground_lifecycle::CollisionSettings{}, offboard::ground_geometry::State{}, offboard::board_manager::Owner{},
                     offboard::board_manager::runtime::LiveState{});
    owner.skate2 = std::make_unique<skate2_offboard::Owner>(skate2_offboard::Settings{}, skate2_offboard::World{});
    const auto told = [&](std::uint32_t state, bool known) {
        owner.skate2->state = state;
        owner.skate2->air.path.known = known;
        viewer::graph_skater::OffboardPublication out;
        obo::publish_skate2_air(owner, out);
        return out.flag_319;
    };
    check(!told(502, false) && told(502, true), "he gets ready to land as soon as the way down is known");
    check(!told(503, true), "but not in a jump on the spot");
}
// 82B69E04..69EC4: what he moves must not be driven by his legs, only the capsule round his middle and his hands' force meet it.
void legs_off_the_object() {
    const auto policy = viewer::offboard_owner::skate2_policy(3);
    const auto off = viewer::offboard_owner::untouched_while_pushing(true);
    bool legs = false, middle = true;
    for (std::size_t part = 0; part < 26; ++part) {
        const bool touches = (*policy.enabled)[part] && std::find(off.begin(), off.end(), part) == off.end();
        if (policy.groups[part] == 17) legs = legs || touches;
        if (part == 0) middle = touches;
    }
    check(!legs, "his legs do not touch the object he moves");
    check(middle, "the capsule round his middle still does");
}
void taking_hold() {
    namespace gs = offboard::grab_scene;
    const V4 hips{0.f, 1.f, 0.f, 0.f};
    offboard::ground_sync::BoardSettings b{};
    b.extent_0 = b.extent_16 = {1.f, 0.5f, 0.5f, 0.f};
    b.offset_32 = {0.f, 1.f, 0.f, 0.f};
    b.margin_444 = 0.25f;
    b.angle_436 = b.angle_440 = 50.f;
    b.angle_452 = b.angle_456 = 80.f;
    const auto box = offboard::ground_sync::board_bounds(kIdentity, b.offset_32, b.extent_0);
    const auto may = [&](const gs::Record& edge) { return gs::skate2_can_grab(edge, hips, box, skate2_object::limits(b)); };
    check(may(bar(1, 0.f, 0.6f)), "a level bar in front of his hands can be held");
    check(!may(bar(1, 0.f, 0.6f, false)), "not from its back");
    // The game means 50 degrees, but its angle of the centimetre it looks at is nothing until that is nearly upright (67 degrees).
    check(may(bar(1, 0.f, 0.6f, true, 3.f)) && !may(bar(1, 0.f, 0.6f, true, 6.f)), "not one that is nearly upright");
    check(!may(bar(1, 0.f, 1.6f)), "and not one out of the box");
    const auto turned = offboard::ground_sync::board_bounds({V4{0.f, 0.f, -1.f, 0.f}, kUp, V4{1.f, 0.f, 0.f, 0.f}, kIdentity[3]}, b.offset_32, {1.f, 0.5f, 1.f, 0.f});
    check(gs::skate2_can_grab(bar(1, 0.f, 0.6f), {0.5f, 1.f, 0.f, 0.f}, turned, skate2_object::limits(b)), "standing along it he can still take it");

    offboard::ground_entry::State ground;
    offboard::grab_runtime::Owner found;
    offboard::grab::Input in{};
    in.position = hips;
    in.frame = kIdentity;
    in.flags_2476 = 0x400000u;
    found.validated = {bar(7, 0.f, 0.9f), bar(8, 0.f, 0.6f)};
    found.flags_12836 = 0x40u;
    offboard::grab::skate2_sync(ground, found, b, in, false);
    check(ground.flags_144_to_150[0] && ground.counter_156 == 8 && found.requests[0], "of two edges the nearer is taken at once");
    check(found.queries.size() == 1 && found.queries[0].skate2, "and the search goes on");
    in.timer_2852 = 0.05f;
    offboard::grab::skate2_sync(ground, found, b, in, false);
    check(!ground.flags_144_to_150[0] && found.queries.size() == 1, "just after letting go he waits");
    in.timer_2852 = 0.f;
    in.flags_2476 = 0;
    found.flags_12836 = 0x40u;
    offboard::grab::skate2_sync(ground, found, b, in, true);
    check(!ground.flags_144_to_150[0], "without the button nothing is taken");

    skate2_object::Mover mover;
    mover.told = 0.5f;
    check(mover.wait(0.125f) == 0.375f, "the wait begins when he lets go");
    check(mover.wait(0.125f) == 0.25f && mover.wait(0.125f) == 0.125f && mover.wait(0.125f) == 0.f && mover.wait(0.125f) == 0.f, "and runs out by itself");

    offboard_pushing::Tuning t;
    t.skeleton_distance = 0.7f;
    offboard_pushing::State s{t};
    s.reach_base = hips;
    s.grip_offset = 1.f;
    check(skate2_object::still_in_reach(s, bar(8, 0.f, 0.6f), box, b), "he keeps the place he holds");
    s.grip_offset = 0.f;
    check(!skate2_object::still_in_reach(s, bar(8, 0.9f, 0.6f, true, 0.f), offboard::ground_sync::board_bounds(kIdentity, b.offset_32, {0.05f, 0.5f, 0.5f, 0.f}), b), "until it is out of the box");
    found.validated = {bar(8, 0.f, 0.6f), bar(9, 0.f, 0.7f)};
    found.flags_12836 = 0x40u;
    const auto next = skate2_object::other_edge(s, found, {2, 8}, box, b);
    check(next && next->id == 9, "then the hands go to the next edge");
    found.flags_12836 = 0;
    check(!skate2_object::other_edge(s, found, {2, 8}, box, b), "if the search has one");

    offboard_pushing::Spline edge;
    edge.points = {{-1.f, 1.f, 0.7f, 0.f}, {1.f, 1.f, 0.7f, 0.f}};
    edge.p1 = edge.points[0], edge.p2 = edge.points[1], edge.length = 2.f;
    s.grab_object = true;
    s.target_push_normal = {0.f, 0.f, -1.f, 0.f};
    skate2_object::Settings own;
    own.hands_speed = 1.f;
    skate2_object::take(s, own, edge, hips, 40.f, 5.f, {0.2f, 1.f, 0.4f, 0.f}, {-0.2f, 1.f, 0.4f, 0.f}, {1.f, 0.f, 0.f, 0.f});
    check(s.grab_object && s.object_mass == 40.f && std::fabs(s.approximate_skeleton_position[2]) < 1e-6f, "an arm's length from the new edge");
}
void moving_an_object() {
    offboard_pushing::Tuning t;
    const auto flat = [](float v) { offboard_pushing::Graph g; for (std::size_t i = 0; i < 8; ++i) g.x[i] = 0.1f * i, g.y[i] = v; return g; };
    t.rotation_from_push = flat(0.f);
    t.rotation_speed = flat(1.f);
    t.forward_limit = 3.f, t.backward_limit = 2.f, t.sideways_limit = 2.5f;
    t.maximum_torque = 20000.f, t.maximum_force = 4000.f, t.normal_tolerance = 0.1f, t.height_scale = 0.3f;
    t.velocity_pid = {4000.f, 0.f, 200.f, 0.1f};
    t.angular_pid = {10000.f, 0.f, 4000.f, 0.1f};
    skate2_object::Settings own;
    own.straighten = -100000.f;
    own.let_up = flat(0.f);
    for (std::size_t i = 0; i < 8; ++i) own.let_up.y[i] = 1.f - own.let_up.x[i] / 0.7f;
    const auto fresh = [&] {
        offboard_pushing::State s{t};
        s.object_mass = 40.f;
        s.force_mass_scale = s.torque_scale = s.max_rot_speed = 1.f;
        s.current_hands = {V4{-1.f, 0.f, 0.f, 0.f}, kUp, V4{0.f, 0.f, 1.f, 0.f}, V4{0.f, 1.f, 0.f, 1.f}};
        s.target_push_normal = s.last_push_normal = {0.f, 0.f, -1.f, 0.f};
        s.target_x_direction = {1.f, 0.f, 0.f, 0.f};
        s.spline_dir = {1.f, 0.f, 0.f, 0.f};
        return s;
    };
    offboard_pushing::Spline edge;
    edge.body_position = {0.f, 0.5f, 0.6f, 0.f};
    auto s = fresh();
    auto f = skate2_object::move(s, own, edge, {1.f, 0.f, 0.f}, 0.f);
    check(std::fabs(f.force[2] - 160.f) < 0.01f && f.force[1] == 0.f, "pushing grows by 4 m/s2 a tick, away from him");
    check(std::fabs(f.position[1] + 0.15f) < 1e-6f, "at a place under the middle of the object");
    auto slanted = fresh();
    slanted.current_hands[2] = normalize(V4{0.05f, 0.f, 1.f, 0.f});
    slanted.last_push_normal = scale(slanted.current_hands[2], -1.f);
    f = skate2_object::move(slanted, own, edge, {1.f, 0.f, 0.f}, 0.f);
    check(std::fabs(f.torque[1]) > 4000.f && slanted.target_push_normal[0] == 0.f, "a little out of line, it is turned back straight");
    auto still = fresh();
    for (int i = 0; i < 60; ++i) f = skate2_object::move(still, own, edge, {}, 0.f);
    edge.velocity = {0.f, 0.f, 1.f, 0.f};
    still.applied_force = {};
    f = skate2_object::move(still, own, edge, {}, 0.f);
    check(still.time_without_forces > 0.9f && std::fabs(f.force[2]) < 1e-3f, "left alone he stops pushing back after a while");

    dmo_physics::Body body;
    body.key = 1;
    body.shape.mass = 40.f;
    body.shape.inverse_inertia = {0.5f, 0.25f, 0.5f};
    for (const std::size_t axis : {16u, 21u, 26u}) body.body[axis] = std::bit_cast<std::uint32_t>(1.f);
    dmo_physics::bodies = {body};
    dmo_physics::settings.ready = true;
    const auto word = [](std::size_t i) { return bits(dmo_physics::bodies[0].body[i]); };
    check(dmo_physics::push_at(1, {0.f, 0.f, 80.f}, {0.f, -0.1f, 0.f}, {0.f, 4.f, 0.f}, 0.f), "the push finds the object");
    check(std::fabs(word(38) - 2.f) < 1e-6f, "a heavy object speeds up less");
    check(std::fabs(word(40) + 4.f) < 1e-6f && std::fabs(word(41) - 1.f) < 1e-6f, "pushed low it tips, and the turn turns it");
    dmo_physics::push_at(1, {}, {}, {0.f, 400.f, 0.f}, 10.f);
    check(std::fabs(word(40) * word(40) + word(41) * word(41) - 100.f) < 1e-3f, "never faster than its own limit");
    dmo_physics::bodies.clear();
}
// The board in his hand, with the board itself left out: what the controller asks of it.
struct Asked {
    std::optional<offboard::board_possession::lifecycle::Alignment> side;
    std::vector<V4> turns;
    std::optional<V4> pushed, speed;
    void enable_animation_soft() {}
    void enable_animation_angular_only() {}
    void disable_animation() {}
    void disable_linear_drive() {}
    void standard_board() {}
    void released_board() {}
    void collision_volumes(bool) {}
    void clear_alignment() { side.reset(); }
    void alignment(const offboard::board_possession::lifecycle::Alignment& a) { side = a; }
    void position(const V4&) {}
    void hook_frame(const Frame&) {}
    void target_position_velocity(const V4&) {}
    void velocity(const V4& v) { speed = v; }
    void torque(const V4& v) { turns.push_back(v); }
    void force(const V4& v) { pushed = v; }
};
void board_in_hand() {
    namespace bp = offboard::board_possession;
    bp::lifecycle::Settings s;
    s.skate2 = skate2_board::Settings{120.f, -0.5f};
    s.hide_distance = 30.f;
    s.throw_velocity.x = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f};
    s.throw_velocity.y.fill(2.f);
    s.retrieval_time = s.retrieval_weight = s.throw_velocity;
    s.throw_pitch = 30.f;
    s.throw_yaw_scalar = s.throw_pitch_scalar = s.throw_roll_scalar = 1.f;
    s.throw_target_pitch = 20.f;
    offboard::player_lifecycle::SkateboardControllerFields held;
    held.system_on_452 = true;
    held.state_448 = 1;
    bp::lifecycle::Observation seen;
    auto& p = seen.processed;
    p.player_frame_192 = p.board_frame_64 = seen.attachment_frame_0 = kIdentity;
    p.hide_direction_464 = {0.f, 1.f, 0.f, 0.f};
    p.position_592 = {1.f, 0.5f, 0.f, 0.f};
    seen.physical_hand_positions = {V4{0.f, 0.4f, 0.f, 0.f}, V4{0.f, 0.4f, 0.f, 0.f}};
    const auto tick = [&](std::uint32_t flags_2476, std::uint32_t flags_2480, bool hit) {
        bp::State state;
        state.selected_hand_424 = 0;
        Asked asked;
        auto now = held;
        p.flags_2476 = flags_2476;
        p.flags_2480 = flags_2480;
        seen.board_collision_flags_872 = hit ? 0x0400'0000u : 0u;
        state.update(now, seen, s, asked);
        return std::pair{now, asked};
    };
    {
        const auto [now, asked] = tick(0, 0, false);
        check(now.state_448 == 1 && asked.side && asked.side->first_1008 == asked.side->second_1024 && !asked.side->flag_1044, "the board in his hand is guarded on one side");
        check(std::fabs(asked.side->first_1008[0] - 0.70710678f) < 1e-6f && std::fabs(asked.side->first_1008[1] - 0.70710678f) < 1e-6f, "halfway between his hand and, level, his body");
        check(std::fabs(asked.side->factor_1040 - 0.5f) < 1e-6f, "as wide as the game's number says");
    }
    check(tick(0, 0, true).first.state_448 == 2 && tick(0x2000u, 0, false).first.state_448 == 2, "a knock or the button takes it out of his hand");
    check(tick(0x2000u, 0x8'0000u, true).first.state_448 == 1, "neither does while he gets on");
    p.velocity_608 = {0.f, 0.f, 3.f, 0.f};
    p.direction_400 = {1.f, 0.f, 2.f, 0.f};
    p.board_mass = 2.f;
    {
        const auto [now, asked] = tick(0x3000u, 0, false);
        const float angle = 30.f * 0.017453292f, along = 3.f / std::atan(angle) * 2.f * 60.f;
        check(now.state_448 == 2 && now.word_444 == 0 && !asked.speed, "a throw is no set speed and no turns over the next ticks");
        check(asked.pushed && std::fabs((*asked.pushed)[0] + 60.f) < 1e-3f && std::fabs((*asked.pushed)[1] - std::sin(angle) * along) < 0.02f && std::fabs((*asked.pushed)[2] - std::cos(angle) * along) < 0.02f,
              "but one push ahead and up, with a share of its way across");
        check(asked.turns.size() == 3 && std::fabs(asked.turns[1][0] + std::sin(20.f * 0.017453292f)) < 1e-6f && std::fabs(asked.turns[0][1]) < 1e-6f, "and three turns once, here the nose up");
    }
    held.state_448 = 4;
    seen.hand_contacts = {true, true};
    check(tick(0, 0, false).first.state_448 == 4, "coming back it minds nothing his hand touches");
    s.skate2.reset();
    check(tick(0, 0, false).first.state_448 == 2, "in Skate 3 it does");
    held.state_448 = 1;
    check(tick(0x3000u, 0, false).first.word_444 == 7, "and a throw there turns the board for eight ticks");
}
} // namespace

int main() {
    board_in_hand();
    taking_hold();
    keeping_hold();
    starting_afresh();
    pushed_on_his_first_tick();
    tells_of_the_landing();
    legs_off_the_object();
    moving_an_object();
    standing();
    next_states();
    falling();
    jumping();
    on_to_the_deck();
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
