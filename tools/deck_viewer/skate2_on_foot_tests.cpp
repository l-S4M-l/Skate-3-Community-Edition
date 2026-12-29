// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 / 2 physics ==== Skate 2 off the board from the player's own files: its graphs, clips and numbers with the walk that steers
// them (skate2_offboard_owner.hpp), without the game. Skips without the files.
// Usage: skate3_skate2_on_foot_tests ASSET_ROOT GAME_DATA_DIR [print]
#include "../../viewer/examples/dmo_physics.hpp"
#include "set_graphs.hpp"
#include "skate2_offboard_owner.hpp"
#include "skate3/anim/input/controller.hpp"
#include "skate3/assets/game_data.hpp"
#include "skate3/deck_lab.hpp"
#include "skate3/physics_data.hpp"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <string>
#include <utility>

using namespace skate3;
using namespace skate3::anim;
using namespace skate3::viewer::reference;

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (ok) return;
    ++failures;
    std::printf("FAIL %s\n", what);
}
// The ground: level, and from `ledge` on (along z) `drop` lower.
float ledge = 1e9f, drop = 0.f;
float ground(float z) { return z < ledge ? 0.f : -drop; }
// Skate 2's skater with its own graphs, clips and walk: he rolls, gets off, runs, stops, gets back on and falls off a ledge. The physics
// round them is this loop: a root without the drives, and the states as the graphs ask for them.
struct OnFoot {
    SkaterAnimation skater;
    const StockGraphs& graphs;
    skate2_offboard::Owner owner;
    SkeletonRootFrames roots;
    foot_ik::FootIkState ik;
    std::array<std::size_t, 4> bones{}; // ankle and toe, left and right
    std::size_t hips{};
    std::uint32_t state = 100;
    float in_state{}, toggle{};
    bool jump{}; // the button
    bool board{}; // the button that throws the board and calls it back
    int thrown{}, called{}; // ticks the clips have asked for that
    std::optional<std::array<float, 2>> object; // an object in his hands, and how it goes: across, ahead (m/s)
    std::array<float, 2> stick{}; // the left one: right, up
    bool steps{}; // B
    input::StickFrame camera{}; // behind()
    input::WalkTurn turning;
    V4 middle{}, velocity{};
    bool stands{}, walks{}, held = true;
    float rolling{}; // the board's speed under him
    OnFoot(const std::shared_ptr<const StockAnimation>& source, const StockGraphs& g, const StockCollections& data)
        : skater(source, g, data, motion::load_motion_settings(data, source->metadata()), ""), graphs(g),
          owner(skate2_offboard::Settings::load(data.own()), level()) {
        const auto bone = [&](std::string_view name) {
            const auto& names = source->frames().bone_names;
            const auto at = std::ranges::find(names, name);
            if (at == names.end()) throw std::runtime_error("no bone " + std::string(name));
            return static_cast<std::size_t>(at - names.begin());
        };
        bones = {bone("LEFTFOOT"), bone("LEFTTOEBASE"), bone("RIGHTFOOT"), bone("RIGHTTOEBASE")};
        hips = bone("HIPS");
        roots.animation_to_world = roots.world_to_animation = kIdentity;
        skater.evaluate_initial_pose();
        skater.motion.walker = &owner;
        skater.action.walker = &owner;
    }
    input::StickFrame frame() const { // his own: left, up, ahead
        input::StickFrame out;
        for (std::size_t i = 0; i < 3; ++i) for (std::size_t k = 0; k < 3; ++k) out[i][k] = roots.animation_to_world[i][k] * (i != 1 && skater.state.mirrored() ? -1.f : 1.f);
        return out;
    }
    void behind() { camera = frame(); } // the camera, from now on
    static skate2_offboard::World level() {
        using namespace viewer::reference;
        skate2_offboard::World w;
        w.fall = w.steps.path = [](const trajectory::Trajectory& path, float) {
            trajectory::QueryResult hit = trajectory::QueryResult::miss();
            for (float t = 0.f; t <= path.duration; t += 0.001f) {
                const V4 at = path.position_at(t);
                if (at[1] > ground(at[2])) continue;
                hit.contact_position = {at[0], ground(at[2]), at[2], 0.f};
                hit.contact_normal = {0.f, 1.f, 0.f, 0.f};
                hit.contact_time = t;
                hit.contact_frame = static_cast<std::int32_t>(t * 60.f);
                break;
            }
            return hit;
        };
        w.steps.triangles = [](const V4& low, const V4& high) {
            std::vector<skate2_walk::GroundTriangle> out;
            const auto level = [&](float y, float z0, float z1) {
                if (low[1] > y || high[1] < y || z0 >= z1) return;
                const float x0 = low[0] - 1.f, x1 = high[0] + 1.f;
                out.push_back({{V4{x0, y, z0}, V4{x0, y, z1}, V4{x1, y, z0}}, 7});
                out.push_back({{V4{x1, y, z0}, V4{x0, y, z1}, V4{x1, y, z1}}, 7});
            };
            level(0.f, low[2] - 1.f, std::min(high[2] + 1.f, ledge));
            level(-drop, std::max(low[2] - 1.f, ledge), high[2] + 1.f);
            return out;
        };
        w.steps.edges = [](const V4&, const V4&) { return std::vector<std::array<V4, 2>>{}; };
        w.room.line = [](const V4&, const V4&, float) { return std::optional<V4>{}; };
        w.room.path = [](const V4&, const V4&, float) { return std::optional<V4>({0.f, 1.f, 0.f, 0.f}); };
        w.line = [](const V4& from, const V4& to, float) { // only what comes from above meets this ground
            std::optional<trajectory::SurfaceHit> hit;
            if (from[1] > ground(from[2]) && to[1] < ground(to[2])) hit = trajectory::SurfaceHit{{to[0], ground(to[2]), to[2], 0.f}, {0.f, 1.f, 0.f, 0.f}};
            return hit;
        };
        return w;
    }
    std::string motion_state() const {
        std::string path;
        for (auto at = skater.motion_controller.frame.current; at; at = graphs.motion.binding.states[*at].parent) path = graphs.motion.binding.states[*at].name + "." + path;
        return path;
    }
    std::string action_state() const {
        std::string path;
        for (auto at = skater.action_controller.frame.current; at; at = graphs.action.binding.states[*at].parent) path = graphs.action.binding.states[*at].name + "." + path;
        return path;
    }
    void tick() {
        using namespace viewer::reference;
        const bool off = state >= 500;
        auto& m = skater.motion;
        const std::uint32_t shown = state == 503 ? 502 : state; // 503 calls itself 502 (its GetType)
        owner.place.tick();
        owner.seen.root = roots.animation_to_world;
        owner.seen.velocity = velocity;
        owner.seen.empty_hands = false;
        owner.seen.may_walk = state != 500 || owner.standing.may_walk;
        m.score_packet = {};
        m.manual_exit = false;
        m.deck_yaw_pitch = std::array<float, 2>{};
        m.offboard_cadence_phase = 0.f;
        m.offboard_locomotion_state = 0u;
        m.ground_slope_type = 0u;
        m.biped_ground_thin = false;
        skater.action.dropping_in = false;
        m.toggle_board_physical.emplace();
        m.toggle_board_physical->holding_board = held;
        m.runout_physical.emplace();
        m.wipeout_physical.emplace();
        m.landing_physical.emplace();
        m.prelanding_physical.emplace();
        m.prelanding_physical->com_velocity_y = velocity[1];
        m.prelanding_physical->offboard_319 = owner.state == 502 && owner.air.path.known;
        m.prelanding_physical->offboard_time_32 = owner.state == 502 ? owner.air.now.time_to_land : 0.f;
        m.air_leg_physical.emplace();
        m.air_leg_physical->com_velocity = velocity;
        m.air_leg_physical->system_up = {0.f, 1.f, 0.f, 0.f};
        skater.action.physical_conditions.emplace();
        skater.action.physical_conditions->state = shown;
        m.gameplay_conditions.emplace();
        m.gameplay_conditions->state = shown;
        m.gameplay_conditions->wheel_contact = !off;
        m.gameplay_conditions->time_to_skitch = 1000.f;
        m.gameplay_conditions->skate2_walking = state == 504;
        m.gameplay_conditions->grabbing_object = object.has_value();
        if (object) m.gameplay_conditions->moving_object_record = {.movement_z = (*object)[1], .movement_x = (*object)[0], .force_z = 400.f * (*object)[1], .force_x = 400.f * (*object)[0]};
        m.gameplay_conditions->offboard_time_to_land = owner.state == 502 ? owner.air.now.time_to_land : owner.state == 503 ? owner.jump.left : 0.f;
        skater.action.gameplay_conditions = m.gameplay_conditions;
        m.native_physical.emplace();
        m.bump_acceleration = std::array<float, 4>{};
        m.gesture_physical.emplace();
        m.shove_physical.emplace();
        m.grind_physical.emplace();
        m.grind_conditions.emplace();
        m.riding_conditions.emplace();
        m.riding_conditions->com_velocity = velocity;
        const std::uint32_t category = shown == 502 && !(state == 503 ? owner.jump.landed : owner.air.stands_after()) ? 7u : off ? 6u : 1u;
        AnimationPhysical physical{};
        physical.conditions.speeds.emplace();
        physical.conditions.speeds->speed = physical.conditions.speeds->forward_speed = length(velocity);
        physical.conditions.physical_state.emplace();
        physical.conditions.physical_state->category = category;
        physical.body_tilt.filtered_category = category;
        physical.fakie.category = category;
        physical.fakie.grind_state = state;
        physical.conditions.time_since_last_input = 0.f;
        physical.conditions.mirrored = skater.state.mirrored();
        physical.conditions.riding_fakie = skater.state.fakie();
        physical.conditions.push_brake = motion::PushBrakeInputs{.ground_axis_y = 1.f, .maximum_ground_angle_degrees = 45.f};
        physical.board_present = held;
        physical.physical_28_byte75 = off;
        input::IntentMap intents;
        if (toggle != 0.f) {
            intents.insert("NewToggleOffBoardState", 1.f);
            intents.insert("ToggleOffBoardState", 1.f);
        }
        if (std::exchange(jump, false)) intents.insert("OB_Jump", 1.f);
        if (std::exchange(board, false)) for (const char* const name : {"OB_ThrowBoard", "OB_RetrieveBoard"}) intents.insert(name, 1.f);
        const auto his = frame();
        const auto way = off && !object ? input::skate2_walk_stick(stick, camera, his) : stick;
        intents.insert("OB_ObjectMvZ", way[1]);
        intents.insert("OB_ObjectMvX", way[0]);
        std::array<std::uint32_t, 26> words{};
        words[7] = std::bit_cast<std::uint32_t>(way[0]);
        words[8] = std::bit_cast<std::uint32_t>(way[1]);
        words[21] = std::bit_cast<std::uint32_t>(steps ? 1.f : 0.f);
        for (const auto& i : input::produce_walk(input::DerivedControllerInput(words), {state == 500, state == 504, {his[2][0], his[2][1], his[2][2], 0.f}}, turning)) intents.insert(i.name, i.value);
        AdditionalResetFields reset{};
        skater.advance(graphs, 1.f / 60.f, intents, physical, reset);
        toggle = 0.f;

        const auto frame = [&](std::size_t bone) { return skater.hierarchy.at(bone); };
        Frame root = frame(0);
        owner.hand_over(root);
        stands = walks = false;
        bool falls = false, mounts = false, jumps = false, runs_out = false, winds_up = false;
        float turn = 0.f, sideways = 0.f, ahead = 0.f;
        bool steered = false;
        for (const auto& a : skater.attributes.entries()) {
            if (a.kind != 0) continue;
            const float value = std::bit_cast<float>(a.payload[0].value_or(0u));
            if (a.name == encode_name("OB_Traj")) stands = true;
            if (a.name == encode_name("OB_Com")) walks = true;
            if (a.name == encode_name("OB_Air")) falls = true;
            if (a.name == encode_name("OB_Mounting")) mounts = true;
            if (a.name == encode_name("OB_StandingJump")) jumps = true;
            if (a.name == encode_name("RunoutDismount")) runs_out = true;
            if (a.name == encode_name("OB_ThrowBoard")) held = false, ++thrown;
            if (a.name == encode_name("OB_RetrieveBoard")) held = true, ++called;
            if (a.name == encode_name("JumpAboutToTakeOff")) winds_up = true;
            if (a.name == encode_name("OB_JumpX")) sideways = -value;
            if (a.name == encode_name("OB_JumpZ")) ahead = value;
            if (a.name == encode_name("OB_Turn")) turn = -value;
            if (a.name == encode_name("OBL_SteerMagnitude")) steered = value > 0.2f;
        }
        const Frame before = roots.animation_to_world;
        const V4 com = frame(hips)[3];
        const auto run = [&] {
            skate2_offboard::Tick t{roots, ik};
            for (std::size_t i = 0; i < 4; ++i) t.bones[i] = frame(bones[i]);
            for (std::size_t i = 0; i < 2; ++i) {
                const V4 toe = compose_affine(roots.animation_to_world, t.bones[2 * i + 1])[3];
                const float y = ground(toe[2]);
                t.lines[i] = {{toe[0], y, toe[2], 0.f}, {0.f, 1.f, 0.f, 0.f}, 0, toe[1] > y - 0.33f && toe[1] < y + 1.5f};
            }
            t.trajectory = root;
            t.effective = roots.animation_to_world;
            if (skater.state.mirrored()) for (const std::size_t axis : {std::size_t{0}, std::size_t{2}}) for (float& v : t.effective[axis]) v = -v;
            t.velocity = velocity;
            t.middle = com;
            t.body = middle;
            t.up = roots.animation_to_world[1][1];
            t.turn = turn;
            t.time = in_state;
            t.mirrored = skater.state.mirrored();
            t.steered = steered;
            t.mounting = mounts;
            t.hips_up = compose_affine(roots.animation_to_world, frame(hips))[1];
            t.dt = 1.f / 60.f;
            t.jumps = jumps;
            t.runs_out = runs_out;
            t.winds_up = winds_up;
            t.sideways = sideways;
            t.ahead = ahead;
            return t;
        };
        skate2_ground::Wishes w;
        w.stands = stands;
        w.walks = walks;
        w.air = falls;
        w.jumps = owner.place.ready() && (falls || jumps);
        w.holds_board = w.may_mount = held;
        w.grabs = object.has_value();
        w.lost = owner.body.lost;
        const std::uint32_t next = off || stands || walks || falls ? skate2_ground::next_state(state, w) : 100u;
        if (next != state) {
            in_state = 0.f;
            if (next >= 500) owner.enter(next, state, run());
            else owner.leave();
            state = next;
        }
        if (state >= 500) owner.update(run());
        if (state == 502) offboard::skeleton_landing_on_board::update_root(roots, owner.air.body, com, owner.air.turn, std::nullopt, skater.state.mirrored(), !owner.air.falls);
        if (state == 503) offboard::skeleton_landing_on_board::update_root(roots, owner.jump.body, com, 0.f, std::nullopt, skater.state.mirrored(), true);
        if (state < 500) {
            roots.animation_to_world[3] = madd(roots.animation_to_world[2], rolling * (skater.state.mirrored() ? -1.f : 1.f) / 60.f, roots.animation_to_world[3]);
            roots.world_to_animation = inverse_rigid(roots.animation_to_world);
        }
        in_state += 1.f / 60.f;
        const Frame& now = roots.animation_to_world;
        middle = transform_point(now, com);
        for (std::size_t i = 0; i < 3; ++i) velocity[i] = (now[3][i] - before[3][i]) * 60.f;
        for (std::size_t i = 0; i < 2; ++i) owner.seen.toes[1 - i] = compose_affine(now, frame(bones[2 * i + 1]))[3];
    }
};
void on_foot(const std::shared_ptr<const StockAnimation>& source, const StockGraphs& graphs, const StockCollections& data, bool print, bool mirrored) {
    OnFoot s(source, graphs, data);
    ledge = 1e9f;
    drop = 0.f;
    if (mirrored) { // his root looks backwards while he goes ahead
        s.skater.set_natural_stance(s.skater.state.publication.natural_stance == 0 ? 1u : 0u);
        for (Frame* f : {&s.roots.animation_to_world, &s.roots.world_to_animation}) (*f)[0][0] = (*f)[2][2] = -1.f;
    }
    const auto ahead = [&] { return s.skater.state.mirrored() ? -1.f : 1.f; };
    std::string last;
    const auto run = [&](int ticks) {
        for (int i = 0; i < ticks; ++i) {
            s.tick();
            const std::string now = std::to_string(s.state) + " " + s.motion_state() + " | " + s.action_state() + " | " + s.skater.motion.animation.current_name().value_or("-");
            const auto& at = s.roots.animation_to_world;
            if (print && (now != last || i % 30 == 0))
                std::printf("%4d %s at %.2f %.2f %.2f facing %.2f %.2f speed %.2f\n", i, now.c_str(), at[3][0], at[3][1], at[3][2], ahead() * at[2][0], ahead() * at[2][2], s.velocity[2]);
            last = now;
        }
    };
    // His left is +x where he faces +z.
    const auto facing = [&] { return std::atan2(-ahead() * s.roots.animation_to_world[2][0], ahead() * s.roots.animation_to_world[2][2]) * 57.29578f; };
    const auto pace = [&] { return length(skate2_ground::flat(s.velocity)); };
    s.behind();
    run(20);
    check(s.state == 100 && s.skater.state.mirrored() == mirrored, "he rolls");
    s.toggle = 1.f;
    run(120);
    check(s.state == 500 && s.skater.motion.animation.current_name() == "2:OFB_IDLE_0_CYC", "he gets off and stands");
    const V4 stood = s.roots.animation_to_world[3];
    run(120);
    check(length(sub(s.roots.animation_to_world[3], stood)) < 0.1f, "without sliding away");
    s.stick = {0.f, 1.f};
    run(180);
    check(s.state == 504 && pace() > 2.5f && pace() < 5.f, "he runs");
    check(std::fabs(facing()) < 2.f, "straight ahead");
    s.stick = {0.86f, 0.5f};
    run(40);
    const float right = facing();
    check(s.state == 504 && right > 10.f, "the stick to the right turns him right");
    s.stick = {-0.86f, 0.5f};
    run(80);
    check(s.state == 504 && facing() < right - 10.f, "to the left left");
    s.stick = {};
    run(120);
    check(s.state == 500 && pace() < 0.2f, "he stops");
    const auto off_by = [&](float way) { return std::fabs(std::remainder(facing() - way, 360.f)); };
    s.behind();
    const float before = facing();
    s.stick = {1.f, 0.f};
    run(6);
    s.stick = {};
    run(60);
    check(s.state == 500 && off_by(before + 90.f) < 8.f, "a tap to the right of the camera turns him there on the spot");
    s.stick = {0.f, 1.f};
    run(4);
    s.stick = {};
    run(60);
    check(s.state == 500 && off_by(before) < 8.f, "one ahead back again");
    // B held: eight steps round him, facing the same way all the time.
    s.behind();
    s.steps = true;
    for (int i = 0; i < 8; ++i) {
        const float way = 45.f * static_cast<float>(i) * 0.0174532925f, faced = facing();
        const Frame from = s.roots.animation_to_world;
        s.stick = {std::sin(way), std::cos(way)}; // a step plays to its end before the next one
        const std::string clip = "2:OFB_STEP_BRD_" + std::to_string(45 * (mirrored ? (8 - i) % 8 : i));
        int plays = 0;
        for (int n = 0; n < 60; ++n) {
            run(1);
            plays += s.skater.motion.animation.current_name() == clip;
        }
        const V4 gone = skate2_ground::flat(sub(s.roots.animation_to_world[3], from[3]));
        const float aside = -(gone[0] * s.camera[0][0] + gone[2] * s.camera[0][2]), forward = gone[0] * s.camera[2][0] + gone[2] * s.camera[2][2];
        const float off = std::fabs(std::remainder(std::atan2(aside, forward) - way, 6.2831853f)) * 57.29578f;
        if (print) std::printf("step %d: %s for %d of 60 ticks, %.2f m, %.1f degrees off the stick, turned %.1f\n", 45 * i, clip.c_str(), plays, length(gone), off, off_by(faced));
        check(s.state == 500 && plays > 40, "with B held he steps where the stick points");
        check(length(gone) > 0.3f && off < 20.f, "and gets there");
        check(off_by(faced) < 5.f, "without turning");
        s.stick = {};
        run(60);
    }
    s.stick = {};
    run(60);
    check(s.skater.motion.animation.current_name() == "2:OFB_IDLE_0_CYC", "and stands again when he lets go");
    s.steps = false;
    s.toggle = 1.f;
    run(120);
    check(s.state == 100 && s.motion_state().find("OnBoard.") != std::string::npos, "he gets back on");
    s.rolling = 6.f;
    run(30);
    s.toggle = 1.f;
    s.behind();
    s.stick = {0.f, 1.f};
    run(1);
    check(s.motion_state().find("RunDismount") != std::string::npos, "off a rolling board he jumps into a run");
    run(60);
    check(s.state == 504 && pace() > 3.f && ahead() * (s.velocity[0] * s.roots.animation_to_world[2][0] + s.velocity[2] * s.roots.animation_to_world[2][2]) > 2.f, "and runs on, the way he came");
    s.toggle = 1.f;
    run(150);
    check(s.state == 100 && s.motion_state().find("OnBoard.") != std::string::npos, "and back onto it out of the run");
    s.rolling = 6.f;
    s.stick = {};
    run(30);
    ledge = s.roots.animation_to_world[3][2] + 1.5f;
    drop = 2.f;
    s.toggle = 1.f;
    run(35);
    check(s.state == 502 && s.owner.air.now.lands && !s.owner.air.falls, "off the board over a ledge he is in the air and knows where he lands");
    float longest = 0.f;
    for (int i = 0; i < 45; ++i) {
        if (s.state == 502)
            if (const auto leg = s.skater.motion.animation.last_attribute(encode_name("disttocog"))) longest = std::max(longest, std::bit_cast<float>(leg->payload[0].value_or(0u)));
        run(1);
    }
    check(longest > 0.9f, "he stretches a leg for the ground");
    check((s.state == 504 || s.state == 500) && s.roots.animation_to_world[3][1] < -1.7f, "lands below it on his feet");
    run(120);
    check(s.state == 500 && std::fabs(s.roots.animation_to_world[3][1] + drop) < 0.05f, "and stands there");
    const auto jumps = [&](std::array<float, 2> stick) {
        const V4 from = s.roots.animation_to_world[3];
        s.stick = stick;
        s.jump = true;
        float top = 0.f;
        bool flies = false;
        for (int i = 0; i < 100; ++i) {
            run(1);
            flies |= s.state == 503;
            top = std::max(top, s.roots.animation_to_world[3][1] - from[1]);
        }
        check(flies && top > 0.3f, "he jumps on the spot");
        check(s.state == 500 && std::fabs(s.roots.animation_to_world[3][1] - from[1]) < 0.05f, "and stands again");
        return length(skate2_ground::flat(sub(s.roots.animation_to_world[3], from)));
    };
    const float far_away = jumps({});
    check(far_away > 0.4f && far_away < 1.2f, "a little ahead");
    // Y in the jump makes it a jump on to the board (Descent's JumpingIntoMount).
    s.jump = true;
    run(16);
    s.toggle = 1.f;
    bool into_mount = false;
    for (int i = 0; i < 60; ++i) {
        run(1);
        into_mount |= s.motion_state().find("StandingJump.JumpingIntoMount") != std::string::npos;
    }
    run(60);
    check(into_mount && s.state == 100, "Y in a jump on the spot puts him on the board in the air");
    s.toggle = 1.f;
    run(120);
    check(s.state == 500, "and he gets off again");
    s.board = true;
    run(60);
    check(s.thrown > 0 && !s.held && s.called == 0, "he throws the board");
    check(s.state == 500, "and goes on standing");
    s.board = true;
    run(90);
    check(s.called > 0 && s.held, "and calls it back into his hand");
    check(!s.skater.motion.animation.channels.has("RetrieveBoard"), "with the arm down again");
    s.object = {0.f, 0.f};
    s.stick = {};
    run(30);
    check(s.state == 501 && s.motion_state().find("MovingObject.") != std::string::npos, "he takes hold of an object");
    check(!s.owner.feet.falls && std::fabs(s.owner.feet.height) < 0.05f, "with the ground under him");
    s.object = {0.f, 1.5f};
    run(90);
    check(s.motion_state().find("MVOBJ_PUSH") != std::string::npos && s.skater.motion.animation.current_name().value_or("").starts_with("2:MVOBJ_PUSH"), "pushes it");
    s.object = {0.f, -1.5f};
    run(120);
    check(s.motion_state().find("MVOBJ_PULL") != std::string::npos, "pulls it");
    s.object.reset();
    run(60);
    check(s.state == 500 && s.motion_state().find("MovingObject.") == std::string::npos, "and lets go");
    ledge = s.roots.animation_to_world[3][2] + 4.f;
    for (V4* at : {&s.roots.animation_to_world[3], &s.middle}) (*at)[1] += drop;
    s.roots.world_to_animation = inverse_rigid(s.roots.animation_to_world);
    drop = 1.5f;
    s.behind();
    s.stick = {0.f, 1.f};
    bool leaps = false;
    for (int i = 0; i < 240; ++i) {
        run(1);
        leaps |= s.owner.steers > 0.f;
        check(s.state == 500 || s.state == 504, "a run off a ledge is the walk's own");
    }
    check(leaps && s.state == 504 && s.roots.animation_to_world[3][1] < -1.2f && pace() > 2.f, "it leaps, looks for a deck under it and runs on below");
}
// An object weighs and grips as in Skate 2 where Skate 2 has it; one that only Skate 3 has keeps Skate 3's numbers.
void objects_of_the_set(const assets::AttribDatabase& skate2, const assets::AttribDatabase& skate3) {
    const auto is = [&](const char* name, const assets::AttribDatabase* older, float mass, float rest, float sliding, std::uint32_t group) {
        assets::DropperObject o;
        o.characteristics_key = assets::attrib_hash64(name);
        o.hull.push_back({4u, {{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, {}}}, {.5f, .5f, .5f}, 0.f, true, false});
        const auto s = dmo_physics::make_shape(o, dmo_physics::numbers_of(o, older, &skate3));
        return s && s->mass == mass && dmo_physics::fw(s->material.static_friction) == rest && dmo_physics::fw(s->material.dynamic_friction) == sliding && s->group == group;
    };
    check(is("industrialbin", nullptr, 20.f, .6f, .4f, 12u), "a bin on Skate 3's set: 20 kg");
    check(is("industrialbin", &skate2, 5.f, .8f, .6f, 14u), "the bin on Skate 2's: 5 kg, and one of the light objects");
    check(is("wedgeramp_medium", &skate2, 200.f, .75f, .7f, 12u), "a ramp on Skate 2's is heavier and slides less");
    check(is("domino", nullptr, 300.f, .8f, .6f, 12u) && is("domino", &skate2, 300.f, .8f, .6f, 12u), "an object that only Skate 3 has is the same on both");
}
// A box standing across two triangles of a floor: Skate 3 keeps four of its contacts, Skate 2 every one.
void objects_on_the_ground(const std::filesystem::path& board_profile) {
    dmo_physics::configure(research::read_deck_profile(board_profile), nullptr);
    CollisionAsset floor;
    for (const float side : {1.f, -1.f}) {
        Triangle t;
        t.points = {Vec3{-2.f * side, 0.f, -2.f * side}, Vec3{-2.f * side, 0.f, 2.f * side}, Vec3{2.f * side, 0.f, -2.f * side}};
        floor.triangles.push_back(t);
    }
    const CollisionWorld world(std::move(floor));
    assets::DropperObject o;
    o.hull.push_back({4u, {{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, {}}}, {.5f, .5f, .5f}, 0.f, true, false});
    dmo_physics::add(1, "box", {{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, {0.f, .499f, 0.f}}}, dmo_physics::make_shape(o, nullptr).value());
    const auto contacts = [&](bool thinned) {
        dmo_physics::settings.thins_ground_contacts = thinned;
        return dmo_physics::generate(world, 0u, 1u, nullptr).pool.size();
    };
    const auto every = contacts(false), four = contacts(true);
    check(four == 4 && every > 4, "Skate 2 keeps every ground contact of an object, Skate 3 four of a face");
    dmo_physics::bodies.clear();
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const std::filesystem::path root = argv[1], db = std::filesystem::path(argv[2]) / "big" / "db.big";
    if (!std::filesystem::exists(root / "private/stock/data/state/MotionGraph_OnBoard.stategraph") || !std::filesystem::exists(db) || !assets::find_skate2_data()) {
        std::printf("skate2 on foot skipped: no stock graphs, db.big or Skate 2 copy\n");
        return 0;
    }
    try {
        const auto graphs = viewer::load_set_graphs(PhysicsSet::skate2, root);
        const auto numbers = physics_data::load(PhysicsSet::skate2, db);
        const auto source = std::make_shared<const StockAnimation>(root);
        viewer::add_set_clips(PhysicsSet::skate2, *source);
        const StockCollections data(numbers.values, PhysicsSet::skate2, numbers.own);
        for (const bool mirrored : {false, true}) on_foot(source, graphs, data, argc > 3, mirrored);
        objects_of_the_set(*numbers.own, assets::load_attrib_database(db));
        objects_on_the_ground(root.parent_path() / "board-v4.s3deck");
    } catch (const std::exception& e) {
        std::printf("FAIL %s\n", e.what());
        return 1;
    }
    std::printf(failures ? "skate2 on foot: %d failures\n" : "skate2 on foot: ok\n", failures);
    return failures ? 1 : 0;
}
