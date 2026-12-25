#pragma once
// Skate 2 off the board on the ground, put together: the walk with the animation it steers (motion::skate2_walk::Walker, the
// graphs' side), the feet, and the two states that carry the body, 500 standing and 504 walking. offboard_owner.hpp runs this
// in place of Skate 3's 500 when the Skate 2 set is on.
// Skate 2: the animation's three phases 82A9BE90 / 82A992F0, 500 enter 82B676C0, update 82B67860, 504 enter 82B687E0, update 82B68840,
// skeletons 82993210 / 82993420, falls 82BA7478 and 82B68428 / 82B68DA0. Order of the phases: Wispp's Skate 2 port (actor_animation_phase1).
#include "skate2_offboard_ground.hpp"
#include "skate2_offboard_walk.hpp"
#include "skate3/anim/motion/skate2_walk.hpp"
#include "skate3/anim/stock_collections.hpp"

namespace skate3::viewer::reference::skate2_offboard {

using anim::motion::skate2_walk::Ask;
using anim::motion::skate2_walk::How;

struct Settings {
    skate2_walk::WalkTuning walk;
    float turn_rate{}; // on the spot, degrees a second
    float fastest{};   // over it he does not stay on his feet

    static Settings load(const anim::StockCollections& skate2) {
        const auto curve = [&](const char* name) { return curve8(skate2, "physics_state_offboard", name); };
        Settings s;
        s.walk.sprint_up = skate2.real("anim_motion", "locomotion", "Hash_320F3450E99AB013");
        s.walk.sprint_down = skate2.real("anim_motion", "locomotion", "Hash_F2CDCA4243861327");
        s.walk.long_air = skate2.real("physics_state_offboard", "default", "Hash_971E130C27193D76");
        s.walk.speed = curve("Hash_9A266DA3B97D0018");
        s.walk.turn = curve("Hash_E8C68CDBC3A35230");
        s.walk.step_turn = curve("Hash_24E76E2CAF7A90F8");
        s.turn_rate = skate2.real("physics_state_offboard", "default", "Hash_9BF48A8551975CEF");
        s.fastest = skate2.real("physics_wipeout", "default", "Hash_F784AC3BA4422FFD");
        return s;
    }
};
struct World { skate2_walk::StepWorld steps; skate2_ground::RoomWorld room; };

// The skater the last tick left behind, for the graphs' side of this one.
struct Seen {
    Frame root = kIdentity;    // of the pose
    V4 velocity{};             // of the body
    std::array<V4, 2> toes{};  // right, left
    V4 push{};                 // out of a wall
    bool pushed{};             // the capsule round his middle touched something
    bool empty_hands{};
    bool may_walk = true;      // no only while state 500 has a wall ahead
};
// What the two states read this tick.
struct Tick {
    SkeletonRootFrames& roots;
    foot_ik::FootIkState& ik;
    std::array<skate2_feet::Line, 2> lines{};
    std::array<Frame, 4> bones{};   // ankle and toe, left and right, in the animation
    Frame trajectory = kIdentity;   // the clip's own movement
    Frame effective = kIdentity;    // the root before this tick, turned round while he is mirrored
    V4 velocity{}, push{};          // of the body; out of a wall
    V4 middle{}, body{};            // the body's middle in the animation and in the world
    float up{};                     // of the root
    float turn{}, time{};           // -OB_Turn; since the state began
    bool mirrored{}, mounting{}, steered{};
    std::array<bool, 2> hold{};     // FixLeftFoot, FixRightFoot
};

struct Owner final : anim::motion::skate2_walk::Walker {
    Settings settings;
    World world;
    Seen seen;
    skate2_walk::Walk walk;
    skate2_walk::WalkBody body; // this tick's
    skate2_feet::Feet feet;
    skate2_ground::Standing standing;
    bool fast{};                // 504 was entered too fast to stay on his feet
    std::uint32_t state{};      // 500 or 504, 0 in every other

    Owner(Settings s, World w) : settings(std::move(s)), world(std::move(w)) {}

    // ---- the graphs' side ----
    bool ask(Ask what, int foot) const override {
        const bool mirrored = walk.mirrored;
        switch (what) {
        case Ask::FootDown: return walk.path.foot_down(foot, mirrored);
        case Ask::Dismounting: return walk.dismounting();
        case Ask::Landing: return walk.lands();
        case Ask::RunningOut: return walk.runs_out();
        case Ask::QuitNotAllowed: return !walk.may_stop();
        case Ask::InJumpAir: return walk.path.in_long_air(foot, mirrored, settings.walk.long_air);
        case Ask::SprintMount: return walk.wants_sprint();
        case Ask::Valid: return seen.may_walk && walk.usable();
        case Ask::AirMountRequested: return walk.wants_mount();
        case Ask::PastApex: return walk.on && walk.path.past_top();
        default: throw std::logic_error("Skate 2's walk was asked what only the animation knows");
        }
    }
    bool how(How which) const override { return const_cast<Owner*>(this)->starts(which); }
    void set(How which, bool on) override { starts(which) = on; }
    void first_foot(int foot) override { walk.first_foot(foot); }
    void start(bool on_both_feet) override {
        walk.start(seen.root, seen.velocity);
        walk.on_both = on_both_feet;
    }
    void stop() override { walk.stop(); }
    // shortcut: both are 0 until Skate 2's own air (502) is in, which fills them
    float landing_speed() const override { return 0.f; }
    float body_height_on_landing() const override { return 0.f; }

    bool step(anim::MotionAnimation& animation, float dt) override {
        if (!walk.on) return false;
        // The game looks for the second step after the physics; nothing has moved since.
        if (const auto* after = walk.plan_second(found_[0])) skate2_walk::find_step(*after, tried_[1], found_[1], world.steps);
        const auto clips = walk.take_steps(dt, found_[0], found_[1], settings.walk);
        if (clips.speed) animation.set_speed(*clips.speed);
        for (const auto& a : clips.attributes) animation.set_attribute(a);
        return true;
    }
    bool stepped(anim::MotionAnimation& animation) override {
        if (!walk.on) return false;
        if (walk.moving()) return true;
        const auto set = [&](const char* name, float value, int sequence) { animation.set_attribute({anim::encode_name(name), value, false, sequence}); };
        set("ZPrevStride", 1.5f, -1); // a run on level ground until the first step is planned
        set("ZNextStride", 1.5f, -1);
        set("YSpeed", bits(0xBF851EB8u), 0);
        set("ZSpeed", bits(0x407EB852u), 0);
        return false;
    }
    void plan(anim::MotionAnimation& animation, float dt) override {
        if (!walk.on) return;
        walk.feet = seen.toes;
        walk.empty_hands = seen.empty_hands;
        const auto& first = walk.plan(dt, animation.tree_attributes(), animation.motion_attributes, seen.push, seen.pushed, settings.walk);
        skate2_walk::find_step(first, tried_[0], found_[0], world.steps);
    }

    // ---- the body's side ----
    // After the graphs, before anything reads the pose: where the walk has the body, and the pose's root turned with it.
    void hand_over(Frame& pose_root) {
        body = walk.move(settings.walk);
        if (body.moves) pose_root = compose_affine(pose_root, body.turn);
    }
    void enter(std::uint32_t next, std::uint32_t before, const Tick& t) {
        state = next;
        feet.enter(before, next, t.ik);
        if (next == 500) standing.enter(before, t.velocity, t.up, settings.fastest);
        else fast = length(skate2_ground::flat(t.velocity)) > settings.fastest;
    }
    void update(const Tick& t) {
        skate2_feet::Input in;
        in.lines = t.lines;
        in.root = t.roots.animation_to_world;
        in.inverse_root = t.roots.world_to_animation;
        for (std::size_t i = 0; i < 2; ++i)
            for (std::size_t k = 0; k < 2; ++k) {
                const Frame& bone = t.bones[2 * i + k];
                in.local[i][k] = bone[3];
                in.world[i][k] = compose_affine(in.root, bone)[3];
            }
        in.step = t.trajectory[3];
        in.mirrored = t.mirrored;
        in.hold = t.hold;
        in.mounting = t.mounting;
        if (state == 504) {
            in.walking = true;
            for (std::size_t i = 0; i < 2; ++i) in.down[i] = body.down[i] ? 1.f : 0.f;
            in.place = body.foot;
            feet.release = {};
            feet.pushed = feet.bad_ground = feet.hanging = 0;
        }
        feet.read(in);
        if (state == 500) feet.compare_lines();
        feet.place(in, t.effective[3], t.ik);
        if (state == 500) {
            feet.stand_off_bad_ground(in, t.effective[2]);
            skate2_ground::StandInput s;
            s.velocity = t.velocity;
            s.step = in.step;
            s.push = t.push;
            s.off_bad_ground = feet.push;
            s.height = feet.stand_height(in, t.effective);
            s.turn = t.turn;
            s.turn_rate = settings.turn_rate;
            s.time = t.time;
            s.mounting = t.mounting;
            s.steered = t.steered;
            s.ground = t.effective[3];
            s.ahead = t.effective[2];
            s.middle = t.middle;
            s.body = t.body;
            skate2_ground::stand_root(t.roots, t.trajectory, standing.update(s, world.room));
        } else if (body.moves) skate2_ground::walk_root(t.roots, t.trajectory, t.middle, body.body);
        else skate2_ground::stand_root(t.roots, t.trajectory, {0.f, 0.f, {}, skate2_ground::flat(t.velocity), fast, t.push, t.middle, t.body});
    }
    bool too_fast() const { return state == 500 ? standing.too_fast : fast; }
    std::array<bool, 2> feet_down() const { return state == 500 ? feet.down : body.down; }

private:
    bool& starts(How which) {
        switch (which) {
        case How::Dismounting: return walk.dismount;
        case How::Landing: return walk.landing;
        case How::RunoutFront: return walk.runout_front;
        default: return walk.runout_back;
        }
    }
    std::array<skate2_walk::StepCandidates, 2> tried_{};
    std::array<skate2_walk::StepResult, 2> found_{};
};

} // namespace skate3::viewer::reference::skate2_offboard
