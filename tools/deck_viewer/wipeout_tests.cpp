// Wipeout owner tests (wipeout.hpp, skeleton_feedback.hpp, wipeout_owner.hpp):
//   (no args)                       unit checks ported from skate-core player/wipeout/tests.rs
//   --stock DB.BIG PROFILE.s3skel   the stock settings load (StockCollections)
//   --board-in-hand DB BOARD PROFILE RIG PARENTS   a real body and a board on the Skate 2 set, off the board
//   --vs-rust TRACE DB PROFILE      the private Rust differential trace (wipeout_vs_rust.cpp)
#include "offboard_owner.hpp" // the way to the board (823A08A0)
#include "wipeout_owner.hpp"
#include "skate3/skater_profile.hpp"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <tuple>

int wipeout_vs_rust(const std::filesystem::path& trace, const std::filesystem::path& db, const std::filesystem::path& profile);

namespace {
namespace wo = skate3::viewer::reference::wipeout;
namespace wpo = skate3::viewer::wipeout_owner;
namespace rf = skate3::viewer::reference;
int failures = 0;
void check(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAILED: %s\n", what);
        ++failures;
    }
}
wo::Settings settings() {
    wo::Settings s;
    s.ground.max_squash = 0.6f; s.ground.max_squash_coffin = 0.3f; s.ground.max_displacement = 0.4f; s.ground.max_contact = 8.5f;
    s.ground.max_arm_contact = 30.f; s.ground.max_deck_error = 1.1f; s.ground.y_acceleration = 60.f; s.ground.balance_total = 5.f;
    s.ground.balance_min_speed = 0.5f; s.ground.balance_base = 0.06f; s.ground.vehicle_contact = 9.f; s.ground.skitch_contact = 9.f;
    s.air.xz_trick = 0.1f; s.air.y_trick = 0.6f; s.air.xz_acceleration = 3.1f; s.air.y_acceleration = 60.f; s.air.max_squash = 0.3f;
    s.air.max_displacement = 0.1f; s.air.max_contact = 3.5f; s.air.max_arm_contact = 20.f; s.air.max_landing_speed = 11.2f;
    s.air.max_stairs_speed = 5.f; s.air.max_grind_speed = 8.f;
    for (std::size_t i = 0; i < 8; ++i) { s.air.max_landing_angle.x[i] = 9.f + i; s.air.max_landing_angle.y[i] = 1.6f - 0.1f * i; }
    s.lean_contact_y = 0.5f;
    return s;
}
wo::Frame flat_frame() {
    wo::Frame f;
    f.timestep = wo::kDt;
    f.animation_up = {0.f, 1.f, 0.f, 0.f};
    f.deck = f.input_board = f.world_to_animation = skate3::viewer::reference::kIdentity;
    f.board_contact_normal = {0.f, 1.f, 0.f, 0.f};
    return f;
}

// tests.rs: the air landing uses the selected velocity and keeps the impact value.
void air_landing_into_stairs_requests_six_with_its_speed() {
    auto s = settings();
    wo::Mode mode{true, true, 7.1f, 1.f};
    auto f = flat_frame();
    f.board_contact = true;
    f.deck_velocity = {0.f, -5.3f, 4.f, 0.f};
    f.board_material_flags = 1u << 31; // stairs
    wo::Requests q;
    wo::check_air(q, s, mode, f, false);
    check(q.reasons[6] && q.values[6] == 5.3f, "stairs landing at 5.3 m/s requests reason 6 with the into speed");
    const wo::RequestInput ri{0u, 0u, 0u, 0u, 1.f, 200u};
    check(wo::requests_wipeout(q, ri) && !wo::requests_runout(q, ri), "a reason-6 request is a wipeout");
    q = {};
    f.board_material_flags = 0u;
    wo::check_air(q, s, mode, f, false);
    check(!q.reasons[6], "the same landing on flat ground stays under MaxSpeedIntoGround");
}
// requests.rs: one closing-velocity trigger with an upright skater is a runout, two triggers are not.
void a_single_closing_request_runs_out() {
    wo::Requests q;
    q.request(2, 0.f);
    const wo::RequestInput upright{0u, 0u, 0u, 0u, 0.99f, 100u};
    check(wo::requests_runout(q, upright) && !wo::requests_wipeout(q, upright), "a single reason-2 request is a runout");
    q.request(2, 0.f);
    check(!wo::requests_runout(q, upright) && wo::requests_wipeout(q, upright), "the counter counts triggers, not reasons");
    // S2 82334668 against 82DB9188: a boardslide that stalls on a rail asks with 10.
    wo::Requests stall;
    stall.request(10, 0.f);
    wo::RequestInput grinding{0u, 0u, 0u, 0u, 0.99f, 400u};
    check(wo::requests_runout(stall, grinding), "Skate 3 steps off a stalled boardslide");
    grinding.skate2 = true;
    check(!wo::requests_runout(stall, grinding) && wo::requests_wipeout(stall, grinding), "Skate 2 falls");
    grinding.flags_2484 = 1u << 12;
    check(!wo::requests_runout({}, grinding), "the get-off button does nothing in Skate 2's grind");
    grinding.skate2 = false;
    check(wo::requests_runout({}, grinding), "and steps off in Skate 3's");
    grinding.skate1 = true;
    check(!wo::requests_runout({}, grinding) && !wo::requests_runout(stall, grinding) && wo::requests_wipeout(stall, grinding), "Skate 1 knows no running it out");
}
// tests.rs: the cooldown has the native initial and teleport lifetimes; GroundAnimation checks run during it.
void cooldown_lifetimes_and_ground_animation_extra_checks() {
    wo::Requests q;
    q.initialize_player();
    check(std::bit_cast<std::uint32_t>(q.cooldown) == 0x3D23D70Au, "initial cooldown 0.04");
    q.teleport();
    check(std::bit_cast<std::uint32_t>(q.cooldown) == 0x3ECCCCCDu, "teleport cooldown 0.4");
    auto s = settings();
    wo::Mode mode{false, true, 7.1f, 1.f};
    auto f = flat_frame();
    f.regions_force[0] = 4.f; // over the air body contact, under the ground one
    wo::check_ground_animation(q, s, mode, f, 1.f);
    check(q.reasons[0] && q.mode == 1u, "GroundAnimation's air-contact check runs during the cooldown");
}
// skeleton_controller.rs: a repeated override request is ignored; driven effective 1..2 blocks.
void controller_gate() {
    wo::SkeletonController c;
    check(c.select_request(8) == 7u, "request 8 selects mode 7");
    check(c.select_request(11) == 10u, "request 11 selects mode 10");
    c.override_enabled = true;
    check(c.select_request(4) == 0u && c.select_request(4) == std::nullopt, "override: the same request is ignored");
}
// ragdoll/settings.rs limits: 0.01 floors on swing and twist.
void joint_limit_floors() {
    const auto l = wo::joint_limits(0.f, 0.5f, [](float x) { return skate3::viewer::reference::grind::math::native_cos(x); });
    check(l[0] == 0.01f && l[1] == 0.5f, "swing floored at 0.01");
}
// ==== skate 1 / 2 physics ==== S2 82BA8518 compares the speed along the ground with MinSpeedBeforeCaringAboutLandingWipeout (9)
// before it looks at the angle; S3 82D90D08 has no such test, so a sideways landing at walking speed is a bail there.
void skate_2_ignores_the_landing_angle_when_slow() {
    auto s = settings();
    const wo::Mode mode{true, true, 7.1f, 1.f};
    auto f = flat_frame();
    f.board_contact = true;
    f.landing_angle = 1.65f; // past the curve's highest limit, 1.6
    const auto bails = [&](float speed) {
        f.deck_velocity = {0.f, -1.f, speed, 0.f};
        wo::Requests q;
        wo::check_air(q, s, mode, f, false);
        return q.reasons[5];
    };
    check(bails(3.f) && bails(9.f), "Skate 3 looks at the landing angle at any speed");
    s.air.landing_angle_from = 9.f;
    check(!bails(3.f) && !bails(9.f) && bails(9.01f), "Skate 2 looks at it above 9 m/s only");
}

// S2 82B63188 / 82B62EF0 / 82B63280 / 829946B8: Skate 2's end of a fall and its root.
void skate_2_gets_up_by_the_clock_alone() {
    const wo::RecoverySettings times{3.5f, 2.5f, 20.f, 0.5f, 0.5f, 0.5f}; // physics_wipeout: the same numbers in Skate 2 and 3
    const auto ticks_to_teleport = [&](bool skate2) {
        wo::State s;
        if (skate2) wo::enter_skate2(s);
        for (int tick = 1; tick < 2000; ++tick) {
            s.time += wo::kDt;
            s.over = s.time > 0.5f; // lies still from the first moment it may
            if (skate2) wo::manage_recovery_skate2(s, 0u, 0u, 0u, wo::kDt, times);
            else {
                s.response_time += wo::kDt;
                wo::manage_recovery(s, 0u, 0u, 0u, wo::kDt, times);
            }
            if (s.request_teleport) return tick;
        }
        return 0;
    };
    const int skate2 = ticks_to_teleport(true);
    check(std::abs(skate2 - 240) <= 2, "3.5 s and the 0.5 s fade");
    check(ticks_to_teleport(false) == skate2 + 2, "Skate 3 counts two ticks more");

    wo::State s;
    wo::enter_skate2(s);
    s.time = 3.f;
    s.extra_weight_zero_time = 1.f; // Skate 3 then stops looking at the neck
    const wo::V still{}, moving{0.f, 0.f, 0.7f, 0.f};
    wo::recovery_post_physics(s, still, moving, true, times);
    check(s.over, "the neck is not looked at once the held pose is gone for half a second");
    s.extra_weight_zero_time = 0.f; // never counted in Skate 2's update
    wo::recovery_post_physics(s, still, moving, true, times);
    check(!s.over && s.slow, "a moving neck keeps the fall going");
    wo::recovery_post_physics(s, still, still, true, times);
    check(s.over, "a still body ends it");

    wo::F root = skate3::viewer::reference::kIdentity;
    root[0] = {0.f, 0.f, -1.f, 0.f};
    root[2] = {1.f, 0.f, 0.f, 0.f};
    const auto r = wo::update_roots_skate2(root, {1.f, 2.f, 3.f, 1.f});
    check(r.animation_to_world[0] == root[0] && r.animation_to_world[2] == root[2] && r.animation_to_world[3] == wo::V{1.f, 2.f, 3.f, 1.f},
          "the root keeps its turn and follows the centre of mass");
}

// Skeleton 496 / 500: the same body reads differently against a slope (Skate 3, 82D3F060) and against straight up (Skate 2, 823743B4).
void the_lean_depends_on_what_it_is_measured_against() {
    const wo::F hips = skate3::viewer::reference::kIdentity;
    const auto up = wo::hips_angles(hips, {0.f, 1.f, 0.f, 0.f}), slope = wo::hips_angles(hips, {0.6f, 0.8f, 0.f, 0.f});
    check(std::fabs(up[0] - 1.5707964f) < 1e-3f && std::fabs(slope[0] - 0.9272952f) < 1e-3f, "lean of an upright body: 90 degrees, 53 on a slope");
    check(std::fabs(std::fabs(up[1]) - 3.1415927f) < 1e-3f && std::fabs(std::fabs(slope[1]) - 3.1415927f) < 1e-3f, "no twist");
}

// board_input_output.rs: the travel angle is folded onto the velocity side.
void travel_angle_folds_the_forward_axis() {
    const wo::V up{0.f, 1.f, 0.f, 0.f};
    const float a = wo::travel_angle({0.f, 0.f, -1.f, 0.f}, {0.f, 0.f, 4.f, 0.f}, up, up);
    check(std::fabs(a) < 1e-6f, "a backwards deck along the velocity has no landing angle");
    const float b = wo::travel_angle({1.f, 0.f, 0.f, 0.f}, {0.f, 0.f, 4.f, 0.f}, up, up);
    check(std::fabs(std::fabs(b) - 1.5707964f) < 1e-3f, "a sideways deck lands at a right angle");
}

// 82D3B748..B768 -> 82BE75B0: three bails out of a stumble up a ledge, recorded in TU3 (research/BAILS.md section 9): the mass centre's
// velocity and the walking velocity going in, and its velocity one tick later (gravity 0.16 m/s included).
void a_bail_from_a_ledge_keeps_two_metres_a_second_upward() {
    const std::array<std::array<wo::V, 3>, 3> recorded{{{{{0.48f, 8.73f, -6.22f}, {1.03f, 0.f, -5.65f}, {0.87f, 1.97f, -5.90f}}},
                                                       {{{0.90f, 4.88f, -6.92f}, {2.01f, 0.18f, -6.55f}, {1.52f, 2.00f, -6.69f}}},
                                                       {{{0.47f, 7.64f, -6.77f}, {1.00f, 0.f, -6.29f}, {0.90f, 1.85f, -6.50f}}}}};
    for (const auto& [before, walking, after] : recorded) {
        wo::Skeleton body{};
        wo::body::set_velocity(body, before);
        wo::body::blend_velocity(body, walking);
        for (std::size_t k = 0; k < 3; ++k)
            check(std::fabs(body.linear_velocity[23][k] - (k == 1 ? 0.163f : 0.f) - after[k]) < 0.15f, "a bail out of a step up starts as TU3's");
    }
}

#if defined(SKATE3_HAS_SKATER_DRIVES)
// ==== bail physics ==== SetUpRagdoll 82BE6FA4..6FB8 / SetUpNormal 82BE7438..744C: the world inverse inertia rows (words 28..30,
// 32..34) and the inverse mass in body word 31, the copy every row builder reads; words 35 (state) and the rest untouched.
void ragdoll_inverse_mass_reaches_the_solver_word() {
    skate3::research::BodyWords body{};
    for (std::size_t c = 0; c < 3; ++c) body[16 + 4 * c + c] = std::bit_cast<std::uint32_t>(1.f); // identity basis columns 16 / 20 / 24
    body[35] = 4u;
    skate3::research::InertiaWords inertia{};
    inertia[0] = std::bit_cast<std::uint32_t>(2.f);
    inertia[1] = std::bit_cast<std::uint32_t>(3.f);
    inertia[2] = std::bit_cast<std::uint32_t>(5.f);
    inertia[4] = std::bit_cast<std::uint32_t>(0.320422f); // the stock ragdoll hips: 1 / 3.12088 kg
    wpo::refresh_world_inverse_inertia(body, inertia);
    check(body[31] == inertia[4], "the ragdoll inverse mass is splatted into body word 31");
    check(std::bit_cast<float>(body[28]) == 2.f && std::bit_cast<float>(body[29]) == 0.f && std::bit_cast<float>(body[30]) == 0.f,
          "the full world inverse-inertia row of an identity basis is (Ixx, 0, 0)");
    check(body[35] == 4u, "the body state word is untouched");
}
// ==== bail physics ==== the single-player SkeletonCullingTables (82BE82C0 / 82BE8728, decoded by emulating their bit stores):
// 6 and 68 colliding pairs, symmetric, never a part with itself.
void skeleton_culling_tables() {
    const auto count = [](const skate3::research::SkaterSelfCulling& t) {
        std::size_t clear = 0;
        bool symmetric = true, diagonal = true;
        for (std::size_t a = 0; a < 26; ++a)
            for (std::size_t b = 0; b < 26; ++b) {
                if (!t[a][b]) ++clear;
                symmetric = symmetric && t[a][b] == t[b][a];
                diagonal = diagonal && (a != b || t[a][b]);
            }
        return std::tuple{clear / 2, symmetric, diagonal};
    };
    const auto normal = skate3::research::skater_normal_culling(), ragdoll = skate3::research::skater_ragdoll_culling();
    const auto [n, ns, nd] = count(normal);
    const auto [r, rs, rd] = count(ragdoll);
    check(n == 6 && ns && nd, "the normal table lets 6 part pairs collide");
    check(r == 68 && rs && rd, "the ragdoll table lets 68 part pairs collide");
    check(!normal[4][23] && !normal[8][14] && normal[3][11], "normal: forearms against the hips and spine only");
    check(!ragdoll[1][11] && !ragdoll[3][22] && !ragdoll[18][20] && ragdoll[3][4] && ragdoll[23][22] && ragdoll[6][11],
          "ragdoll: head / spine, hand / leg, leg / leg collide; joint neighbours, HIPS and the shoulders do not");
}
#endif

int stock_settings(const std::filesystem::path& db, const std::filesystem::path& profile) {
    if (!std::filesystem::exists(db) || !std::filesystem::exists(profile)) {
        std::printf("SKIP: db.big or the skater profile absent\n");
        return 0;
    }
    const auto data = skate3::anim::StockCollections::load(db);
    const auto skater = skate3::research::SkaterProfile::read(profile);
    wpo::BoneInputs bones;
    for (std::size_t i = 0; i < 24; ++i) {
        bones.names[i] = skater.bones[i].name;
        bones.limit_words[i] = {skater.bones[i].words[21], skater.bones[i].words[20]};
    }
    const auto s = wpo::StockSettings::load(data, bones);
    std::printf("physics_wipeout: MaxSpeedIntoGround %g, MaxSpeedIntoStairs %g, AirXZAcceleration %g, GroundMaxAngularDeckError %g, "
                "TeleportMinTimeForAutoReset %g, WipeoutOverSpeed %g, TimeToRemoveDrives %g; profiles %g/%g/%g/%g/%g torque\n",
                s.requests.air.max_landing_speed, s.requests.air.max_stairs_speed, s.requests.air.xz_acceleration,
                s.requests.ground.max_deck_error, s.recovery.minimum_time, s.recovery.over_speed, s.weights.remove_drives_time,
                s.profiles[0].torque_velocity, s.profiles[1].torque_velocity, s.profiles[2].torque_velocity, s.profiles[3].torque_velocity,
                s.profiles[4].torque_velocity);
    bool finite = true;
    for (const auto& b : s.drives.bone) for (float v : b) finite = finite && std::isfinite(v);
    for (const auto& l : s.ragdoll_limits) for (float v : l) finite = finite && std::isfinite(v);
    check(finite, "stock drive coefficients and ragdoll limits are finite");
    check(s.requests.air.max_stairs_speed < s.requests.air.max_landing_speed, "stairs are stricter than flat ground");
    // ==== bail physics ==== SetUpRagdoll 82BE6E7C / 6E80 reads physics_wipeout bytes 356 / 357 (DoInverseMass / DoInverseInertia):
    // both set in the stock db.big, so the ragdoll masses replace the animated ones.
    check(s.inverse_mass && s.inverse_inertia, "stock DoInverseMass and DoInverseInertia are set");
    if (failures) return 1;
    std::printf("wipeout stock settings loaded\n");
    return 0;
}
#if defined(SKATE3_HAS_SKATER_DRIVES)
// ==== skate 1 / 2 physics ==== Skate 2's set, getting off with the board in the hand: the capsule round his middle leaves the deck for its place on foot, half a metre
// higher and behind. Real bodies, joints and drives. Only the capsule may count as his error, never the board (S2 829A02A4, 82990174).
int board_in_hand(char** argv) {
    namespace rs = skate3::research;
    for (int i = 2; i < 7; ++i)
        if (!std::filesystem::exists(argv[i])) return std::printf("SKIP: %s absent\n", argv[i]), 0;
    const auto profile = rs::SkaterProfile::read(argv[4]);
    wpo::BoneInputs bones;
    for (std::size_t i = 0; i < 24; ++i) {
        bones.names[i] = profile.bones[i].name;
        bones.limit_words[i] = {profile.bones[i].words[21], profile.bones[i].words[20]};
    }
    auto board = rs::read_deck_profile(argv[3]);
    board.skate2_solver = true;
    skate3::CollisionAsset nothing;
    nothing.name = "a floor far below";
    skate3::Triangle floor;
    floor.points = {skate3::Vec3{-100, -100, -100}, skate3::Vec3{0, -100, 100}, skate3::Vec3{100, -100, -100}};
    nothing.triangles = {floor};
    const skate3::CollisionWorld world(std::move(nothing));
    rs::DeckLab lab(board);
    lab.reset({0, 2, 0});
    const auto deck = [&] {
        rf::Frame f = rf::kIdentity;
        for (std::size_t k = 0; k < 3; ++k) f[3][k] = rf::bits(lab.body()[4 + k]);
        return f;
    };
    lab.attach_skater(rs::SkaterAssembly(profile, rs::SkaterRigPose::read(argv[5]), rs::SkaterJointTopology::read(argv[6], profile), wpo::words_of(deck()),
                                         board.simulation, rs::cull_all_skater_pairs()));
    auto& actor = *lab.skater();
    wpo::Owner owner(wpo::StockSettings::load(skate3::anim::StockCollections::load(argv[2]), bones));
    owner.s.skate2 = true;
    wpo::Processed p;
    p.timestep_2604 = 1.f / 60.f;
    float worst = 0.f, apart = 0.f;
    int riding = 0, on_foot = 0; // ticks with a foot against the board
    for (int tick = 0; tick < 60; ++tick) {
        const bool off = tick >= 20;
        if (tick == 40) { // on foot (82997D28: his legs are group 17), and he lets go of the board
            actor.assembly_group = 6;
            for (const unsigned part : {15u, 16u, 17u, 19u, 20u, 21u}) actor.part_group[part] = 17;
            lab.set_collision_group(7);
        }
        const auto root = deck();
        rf::Frame capsule = root;
        if (off) capsule[3] = rf::add(root[3], rf::V4{-0.05f, 0.57f, -0.34f, 0.f});
        const auto pose = actor.bind_world_pose(wpo::words_of(root));
        actor.update_animation(actor.mapped_bind_pose(), off, 0x3f800000u);
        actor.set_targets({pose[23], wpo::words_of(capsule), pose[23], pose[23]});
        owner.partial_ragdoll = off;
        lab.tick(world);
        wpo::ContactInputs in;
        in.lab = &lab;
        in.animation_to_world = root;
        wpo::observe_contacts(owner, actor, p, in);
        (tick < 40 ? riding : on_foot) += owner.foot_hit_board;
        if (!off || tick >= 40) continue;
        worst = std::max(worst, rf::length(owner.collision_pose_error));
        apart = std::max(apart, rf::length(rf::sub(deck()[3], capsule[3])));
    }
    std::printf("error %.4f m, board %.4f m from his middle\n", worst, apart);
    check(apart > 0.5f, "the board is half a metre from his middle");
    check(worst < 0.1f, "which is not his error");
    std::printf("feet on the board: riding %d ticks, on foot %d\n", riding, on_foot);
    check(riding == 0 && lab.collision_group() == 4 && on_foot > 0, "on foot his feet touch the board he let go of, riding they do not");
    // 823A08A0: which way the board is from him, for the graphs: as this tick found it, not where the step has put it since.
    namespace obo = skate3::viewer::offboard_owner;
    namespace ob = rf::offboard;
    obo::Owner feet(ob::settings::Settings{}, ob::ground_lifecycle::CollisionSettings{}, ob::ground_geometry::State{}, ob::board_manager::Owner{},
                    ob::board_manager::runtime::LiveState{});
    feet.skate2 = std::make_unique<rf::skate2_offboard::Owner>(rf::skate2_offboard::Settings{}, rf::skate2_offboard::World{});
    rf::SkeletonRootFrames roots;
    obo::Context c;
    c.lab = &lab;
    c.actor = &actor;
    c.roots = &roots;
    c.wipeout = &owner;
    c.p.effective_192 = c.p.toolkit_deck_64 = deck();
    c.p.toolkit_deck_64[3] = rf::add(c.p.toolkit_deck_64[3], rf::V4{1.f, 0.f, 1.f, 0.f});
    check(std::abs(obo::publish(feet, c, rf::PhysicalStateId::BipedAir).angle_36 - 0.7853982f) < 1e-4f, "he reaches for the board where the tick found it");
    // The checks straight after the engine step, and the board put back alone.
    const auto word = [](float x) { return std::bit_cast<std::uint32_t>(x); };
    auto& hips = actor.state.parts[23].body;
    hips[8] = hips[10] = 0u;
    hips[9] = word(70.f);
    check(!wpo::body_lost(owner.s, actor), "hips at 70 m/s go on");
    hips[9] = word(71.f);
    check(wpo::body_lost(owner.s, actor), "at 71 m/s he is put back");
    hips[9] = 0u;
    const auto spin = actor.state.parts[7].body[13];
    actor.state.parts[7].body[13] = word(std::numeric_limits<float>::quiet_NaN());
    check(wpo::body_lost(owner.s, actor), "and with no number in a spin");
    actor.state.parts[7].body[13] = spin;
    const auto before = actor.state.parts[7].body;
    lab.hook_enable_animation_soft();
    lab.set_angular_drag(6, 0.5f);
    lab.set_part_linear_velocity(6, {0.f, 30.f, 0.f});
    lab.reset_board({1.f, 2.f, 3.f});
    check(rf::bits(lab.body()[9]) == 0.f && std::abs(rf::bits(lab.body()[4]) - 1.f) < 0.2f && !lab.hook().held && lab.angular_drag(6) == 0.5f && actor.state.parts[7].body == before,
          "the board is put back at rest, the hook off; the drags and the skater stay");
    // His weights in a fall: Skate 3 hands the light ones to the solver at once, the older games only change the record.
    const auto& record = actor.state.parts[23].inertia;
    const auto riding_weight = hips[31], light = actor.definition.parts[23].inverse_mass_ragdoll;
    check(riding_weight == actor.definition.parts[23].inverse_mass_animated && light != riding_weight, "his hips ride with their riding weight");
    wpo::apply_ragdoll_properties(owner, actor);
    check(record[4] == light && hips[31] == riding_weight, "S2 8299AF70: a fall starts with his riding weights");
    lab.tick(world);
    check(hips[31] == riding_weight, "S2 8293DE40: and goes on with them");
    wpo::restore_normal(owner, actor);
    owner.s.skate2 = false;
    wpo::apply_ragdoll_properties(owner, actor);
    check(hips[31] == light, "82BE6FB4: Skate 3's falls are light from the first tick");
    wpo::restore_normal(owner, actor);
    check(hips[31] == riding_weight, "82BE7448: and over at once");
    if (failures) return 1;
    std::printf("board in hand: ok\n");
    return 0;
}
#endif
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc >= 4 && std::string(argv[1]) == "--stock") return stock_settings(argv[2], argv[3]);
#if defined(SKATE3_HAS_SKATER_DRIVES)
        if (argc >= 7 && std::string(argv[1]) == "--board-in-hand") return board_in_hand(argv);
#endif
        if (argc >= 3 && std::string(argv[1]) == "--vs-rust")
            return wipeout_vs_rust(argv[2], argc >= 4 ? argv[3] : "", argc >= 5 ? argv[4] : "");
        air_landing_into_stairs_requests_six_with_its_speed();
        a_single_closing_request_runs_out();
        cooldown_lifetimes_and_ground_animation_extra_checks();
        controller_gate();
        joint_limit_floors();
        travel_angle_folds_the_forward_axis();
        skate_2_ignores_the_landing_angle_when_slow();
        skate_2_gets_up_by_the_clock_alone();
        the_lean_depends_on_what_it_is_measured_against();
        a_bail_from_a_ledge_keeps_two_metres_a_second_upward();
        check(wpo::board_shot_up(4.9f, 25.1f) && !wpo::board_shot_up(5.f, 30.f) && !wpo::board_shot_up(0.f, 25.f), "a board is thrown up over 25 m/s in one tick, from under 5"); // S2 8297A020
#if defined(SKATE3_HAS_SKATER_DRIVES)
        ragdoll_inverse_mass_reaches_the_solver_word();
        skeleton_culling_tables();
#endif
    } catch (const std::exception& e) {
        std::fprintf(stderr, "ERROR: %s\n", e.what());
        return 1;
    }
    if (failures) {
        std::fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    std::printf("wipeout tests passed\n");
    return 0;
}
