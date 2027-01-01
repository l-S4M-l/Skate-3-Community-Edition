// SPDX-License-Identifier: GPL-3.0-only
// board_wheel_spin.hpp: the axes found from a board's bounds, a roll of d turns each wheel by d / r about its axle, the bottom of the
// wheel goes backwards (it stays on the ground), a teleport turns nothing, a truck leans with its two wheels and nothing else, and
// anything that is not a board is left as it was. The trucks from the wheels' places: the same matrices as the player's own board
// gets from the same wheels (render::board_skin_poses).
#include "board_wheel_spin.hpp"
#include "skate3/render/visual_map.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL %s\n", what); ++failures; }
}
bool near(float a, float b, float eps = 1e-4f) { return std::abs(a - b) < eps; }
using board_wheel_spin::Mat4;
using board_wheel_spin::Vec3;
Vec3 transform_point(const Mat4& m, const Vec3& p) {
    return {m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12], m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13],
            m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14]};
}
// A board along Z, up Y: wheels of radius 0.026 at x = +-0.1, z = +-0.3, y = 0.026; trucks above; the deck at y = 0.1.
std::vector<std::array<float, 6>> board_bounds() {
    std::vector<std::array<float, 6>> b;
    const float r = .026f, w = .016f;
    for (const float z : {.3f, -.3f})
        for (const float x : {.1f, -.1f}) b.push_back({x - w, 0.f, z - r, x + w, 2 * r, z + r});
    b.push_back({-.1f, .05f, .28f, .1f, .07f, .32f});
    b.push_back({-.1f, .05f, -.32f, .1f, .07f, -.28f});
    b.push_back({-.12f, .09f, -.4f, .12f, .11f, .4f});
    return b;
}
} // namespace

int main() {
    const auto rig = board_wheel_spin::make(board_bounds());
    check(rig.valid, "a board's rig");
    check(near(rig.forward[2], 1.f), "the length is Z");
    check(near(std::abs(rig.axle[0]), 1.f), "the axle is X");
    check(near(rig.radius, .026f), "the wheel radius");

    const Mat4 identity{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    const std::array<Mat4, 2> level{identity, identity}; // trucks as built
    board_wheel_spin::State state;
    auto first = board_wheel_spin::palette(rig, identity, level, state, 7);
    check(first.size() == 7 && first[0] == identity && first[6] == identity, "the first frame: nothing turned yet");

    // roll forward 2 mm along the length (+Z)
    Mat4 moved = identity;
    moved[14] = .002f;
    auto rolled = board_wheel_spin::palette(rig, moved, level, state, 7);
    check(near(state.angle, .002f / .026f), "a roll of d turns d / r");
    check(rolled[6] == moved && rolled[4] == moved, "the deck and the trucks ride the board");
    const Vec3 bottom{.1f, 0.f, .3f}; // the bottom of wheel 0 in model space
    const Vec3 c = rig.centre[0];
    // relative to its own centre (both through the same board matrix) the bottom point has gone backwards: it stays on the ground
    const Vec3 p = transform_point(rolled[0], bottom), centre_now = transform_point(rolled[6], c);
    check(p[2] - centre_now[2] < -.0015f, "the bottom of the wheel turns backwards on a forward roll");
    const float ground_shift = p[2] - bottom[2];
    check(std::abs(ground_shift) < 1e-4f, "the wheel's contact point hardly moves (rolling, not sliding)");

    // a respawn far away turns nothing
    const float before = state.angle;
    Mat4 far = moved;
    far[12] = 50.f;
    board_wheel_spin::palette(rig, far, level, state, 7);
    check(near(state.angle, before), "a teleport turns nothing");

    // the front truck leaned a little about the board's length: its wheels go with it, the back ones and the deck do not
    const Mat4 front_lean = board_wheel_spin::turn_about({0.f, .06f, .3f}, {0.f, 0.f, 1.f}, .25f);
    board_wheel_spin::State leaned_state;
    const auto leaned = board_wheel_spin::palette(rig, moved, {front_lean, identity}, leaned_state, 7);
    check(leaned[4] == board_wheel_spin::multiply(moved, front_lean) && leaned[0] == leaned[4] && leaned[1] == leaned[4], "the front truck leans with its wheels");
    check(leaned[5] == moved && leaned[2] == moved && leaned[3] == moved && leaned[6] == moved, "the back truck and the deck stay");

    // a skinned board: its joints by name (any case), the wheels' poses at their own slots
    std::array<std::size_t, 4> wheels{};
    std::array<std::size_t, 2> trucks{};
    std::size_t deck_slot = 0;
    const std::vector<std::string> names{"Skateboard_Root", "Truck_Front", "Truck_Back", "Right_WheelFront", "Left_WheelFront",
                                         "Right_WheelBack", "Left_WheelBack"};
    check(board_wheel_spin::slots_of(names, wheels, trucks, deck_slot) && wheels[0] == 3 && wheels[3] == 6 && trucks[0] == 1 && trucks[1] == 2 && deck_slot == 0, "the joints by name");
    std::vector<std::array<float, 6>> skinned(7);
    const auto rigid = board_bounds();
    skinned[0] = rigid[6]; skinned[1] = rigid[4]; skinned[2] = rigid[5];
    for (std::size_t w = 0; w < 4; ++w) skinned[3 + w] = rigid[w];
    const auto skinned_rig = board_wheel_spin::make(skinned, wheels, trucks, deck_slot);
    check(skinned_rig.valid && near(skinned_rig.radius, .026f), "a skinned board's rig");
    board_wheel_spin::State skinned_state;
    board_wheel_spin::palette(skinned_rig, identity, level, skinned_state, 7);
    auto skinned_rolled = board_wheel_spin::palette(skinned_rig, moved, level, skinned_state, 7);
    check(skinned_rolled[0] == moved && !(skinned_rolled[3] == moved), "the deck rides, the wheel at slot 3 turns");
    std::vector<std::string> body_names{"body0", "body1", "body2", "body3", "body4", "body5", "body6"};
    check(board_wheel_spin::slots_of(body_names, wheels, trucks, deck_slot) && wheels[0] == 0 && trucks[0] == 4 && deck_slot == 6, "a rigid board's bodies");
    check(!board_wheel_spin::slots_of({"Hips", "Spine"}, wheels, trucks, deck_slot), "not a board");

    // the trucks: the stock board's bones (S3SKTR09's seven bind frames) and TU3's settings
    skate3::assets::SkaterModel::BoardRig bones;
    constexpr float s22 = .374606593f, c22 = .927183855f;
    const auto frame = [](Vec3 x, Vec3 y, Vec3 z, Vec3 t) { return Mat4{x[0], x[1], x[2], 0, y[0], y[1], y[2], 0, z[0], z[1], z[2], 0, t[0], t[1], t[2], 1}; };
    for (std::size_t w = 0; w < 4; ++w) {
        const float end = w < 2 ? 1.f : -1.f;
        bones.bind[w] = frame({1, 0, 0}, {0, -end * s22, -c22}, {0, c22, -end * s22}, {w % 2 ? .0975f : -.0975f, -.0563f, end * .243f});
    }
    bones.bind[4] = frame({0, -s22, -c22}, {-1, 0, 0}, {0, c22, -s22}, {0, -.0279f, .2592f});
    bones.bind[5] = frame({0, -s22, c22}, {1, 0, 0}, {0, c22, s22}, {0, -.0279f, -.2592f});
    bones.bind[6] = identity;
    bones.settings = {.9f, .25f, .1f, .01f};
    const std::vector<std::string> seven{"right_wheelfront", "left_wheelfront", "right_wheelback", "left_wheelback", "truck_front", "truck_back", "skateboard_root"};
    std::vector<std::array<float, 6>> stock;
    for (std::size_t w = 0; w < 4; ++w) {
        const auto& at = bones.bind[w];
        stock.push_back({at[12] - .016f, at[13] - .0319f, at[14] - .0319f, at[12] + .016f, at[13] + .0319f, at[14] + .0319f});
    }
    stock.push_back({-.1f, -.06f, .22f, .1f, -.02f, .28f});
    stock.push_back({-.1f, -.06f, -.28f, .1f, -.02f, -.22f});
    stock.push_back({-.1f, -.01f, -.4f, .1f, .02f, .4f});
    auto steered = board_wheel_spin::make(stock);
    check(steered.valid && !steered.steers, "without the bones the trucks ride the deck");
    // the engine's truck frames (board_records.cpp truck_bases, the back one first), only their X axes are read: the hinges
    const float s34 = .559192903f, c34 = .829037573f;
    const std::array<Mat4, 2> engine{frame({0, s34, -c34}, {0, c34, s34}, {1, 0, 0}, {}), frame({0, s34, c34}, {0, c34, -s34}, {-1, 0, 0}, {})};
    board_wheel_spin::set_trucks(steered, seven, bones.bind, bones.settings, engine);
    check(steered.steers && steered.truck[0] == 4 && steered.truck[1] == 5, "the stock board's trucks");
    auto old_rigid = board_wheel_spin::make(stock);
    board_wheel_spin::set_trucks(old_rigid, body_names, bones.bind, bones.settings, engine);
    check(old_rigid.steers && old_rigid.truck[0] == 4, "a rigid board's trucks are bodies 4 and 5");
    // the player's own board: four wheel bodies that roll as one are drawn rolling as one (the back truck's body faces the other way)
    {
        const auto rolled = [&](float angle) {
            std::array<Mat4, 7> bodies;
            bodies.fill(identity);
            bodies[4] = engine[1]; // (the engine's frames have the back one first)
            bodies[5] = engine[0];
            for (std::size_t w = 0; w < 4; ++w) {
                bodies[w] = board_wheel_spin::turn_about({0, 0, 0}, {1, 0, 0}, angle);
                const auto& at = bones.bind[w < 2 ? w : 5 - w];
                for (std::size_t r = 0; r < 3; ++r) bodies[w][12 + r] = at[12 + r];
            }
            return skate3::render::board_skin_poses(bones, bodies, engine, 0.f, {0.f, 0.f});
        };
        const float turn = .3f;
        const auto from = rolled(.2f), to = rolled(.2f + turn);
        for (std::size_t w = 0; w < 4; ++w) {
            const auto& hub = bones.bind[w];
            const Vec3 rim{hub[12], hub[13] + .03f, hub[14]};
            const Vec3 a = transform_point(from[w], rim), b = transform_point(to[w], rim), centre = transform_point(from[w], {hub[12], hub[13], hub[14]});
            const float ay = a[1] - centre[1], az = a[2] - centre[2], by = b[1] - centre[1], bz = b[2] - centre[2];
            check(near(std::atan2(ay * bz - az * by, ay * by + az * bz), turn, 1e-3f), w < 2 ? "a front wheel is drawn turning as its body does" : "a back wheel is drawn turning as its body does");
        }
    }
    // decks: level; and turned, leaned and away from the origin
    const float ty = .7f, tz = -.2f;
    const Mat4 lean{std::cos(tz), std::sin(tz), 0, 0, -std::sin(tz), std::cos(tz), 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    const Mat4 away{std::cos(ty), 0, -std::sin(ty), 0, 0, 1, 0, 0, std::sin(ty), 0, std::cos(ty), 0, 170.f, 64.f, -199.f, 1};
    for (const Mat4& deck : {identity, board_wheel_spin::multiply(away, lean)})
        for (const float turn : {0.f, .05f, -.05f, .2f, -.2f, .6f}) { // (.6: past the retail limit)
            std::array<Mat4, 7> bodies;
            bodies.fill(deck);
            board_wheel_spin::State carve;
            for (std::size_t end = 0; end < 2; ++end) {
                // each truck turned about its own hinge, the two ends opposite ways across the deck as a carve has them
                const Vec3 hinge = end ? Vec3{0, -s34, c34} : Vec3{0, -s34, -c34};
                const Mat4 truck = board_wheel_spin::multiply(deck, board_wheel_spin::turn_about(steered.pivot[end], hinge, turn));
                for (std::size_t k = 0; k < 2; ++k) {
                    // the wheel bodies: the physics keeps a rear axle's two the other way round (board_skin_poses' axle 3 - 2)
                    const auto& at = bones.bind[2 * end + (end ? 1 - k : k)];
                    const Vec3 hub = transform_point(truck, {at[12], at[13], at[14]});
                    for (std::size_t r = 0; r < 3; ++r) bodies[2 * end + k][12 + r] = hub[r];
                }
                const Vec3 a{bodies[2 * end][12], bodies[2 * end][13], bodies[2 * end][14]}, b{bodies[2 * end + 1][12], bodies[2 * end + 1][13], bodies[2 * end + 1][14]};
                const auto tilt = board_wheel_spin::truck_tilt(steered, end, deck, a, b);
                check(tilt && near(*tilt, std::clamp(.9f * turn, -.25f, .25f), 2e-3f), "the tilt TU3 draws for the wheels' line");
                const auto swapped = board_wheel_spin::truck_tilt(steered, end, deck, b, a);
                check(tilt && swapped && near(*tilt, *swapped, 1e-6f), "either order of the two wheels");
                // the record's rounding along the hinge is no turn; a contact point off the bottom of its wheel (it rolls over an
                // edge: the point goes forward by most of a radius) is not a reading of the truck at all
                Vec3 rounded = a, edge = a;
                for (std::size_t r = 0; r < 3; ++r) for (std::size_t axis = 0; axis < 3; ++axis) rounded[r] += .004f * deck[4 * axis + r] * hinge[axis];
                for (std::size_t r = 0; r < 3; ++r) edge[r] += .02f * deck[8 + r];
                const auto same = board_wheel_spin::truck_tilt(steered, end, deck, rounded, b);
                check(tilt && same && near(*tilt, *same, 1e-3f), "rounding along the hinge turns nothing");
                check(!board_wheel_spin::truck_tilt(steered, end, deck, edge, b), "a wheel on an edge: not known");
                carve.tilt[end] = tilt.value_or(9.f);
            }
            const auto own = skate3::render::board_skin_poses(bones, bodies, engine, 0.f, {0.f, 0.f});
            const auto theirs = board_wheel_spin::palette(steered, deck, board_wheel_spin::tilted_trucks(steered, carve), carve, 7);
            check(theirs[6] == deck, "the deck is where it was");
            for (const std::size_t part : {std::size_t(4), std::size_t(5)})
                for (std::size_t k = 0; k < 16; ++k) check(near(own[part][k], theirs[part][k], 2e-3f), "a truck as the player's own board draws it");
            for (std::size_t w = 0; w < 4; ++w) { // each wheel's centre is where its truck carries it, on the player's own board too
                const Vec3 at = transform_point(theirs[w], steered.centre[w]), carried = transform_point(theirs[4 + w / 2], steered.centre[w]), drawn = transform_point(own[w], steered.centre[w]);
                for (std::size_t r = 0; r < 3; ++r) check(near(at[r], carried[r]) && near(at[r], drawn[r], 2e-3f), "the wheels stay on their truck");
            }
            // and with the truck turned they still roll about their own axle
            Mat4 on = deck;
            for (std::size_t r = 0; r < 3; ++r) on[12 + r] += .01f * deck[8 + r];
            const auto rolling = board_wheel_spin::palette(steered, on, board_wheel_spin::tilted_trucks(steered, carve), carve, 7);
            check(near(carve.angle, .01f / steered.radius, 1e-3f), "a turned truck's wheels roll as far");
            const Vec3 spun = transform_point(rolling[0], steered.centre[0]), hub_truck = transform_point(rolling[4], steered.centre[0]);
            for (std::size_t r = 0; r < 3; ++r) check(near(spun[r], hub_truck[r]), "about their own axle");
            for (std::size_t r = 0; r < 3; ++r) on[12 + r] -= .01f * deck[8 + r]; // back again: riding fakie turns them back
            board_wheel_spin::palette(steered, on, board_wheel_spin::tilted_trucks(steered, carve), carve, 7);
            check(near(carve.angle, 0.f, 1e-3f), "backwards turns them back");
        }
    check(!board_wheel_spin::truck_tilt(steered, 0, identity, {1.f, 2.f, 3.f}, {1.f, 2.f, 3.f}), "a wheel not known: no tilt");
    // the wheels of a deck that has turned on since (a watched player's pose is newer than its record): measured against their own deck
    const float late = .06f;
    const Mat4 newer{std::cos(late), 0, -std::sin(late), 0, 0, 1, 0, 0, std::sin(late), 0, std::cos(late), 0, 0, 0, 0, 1};
    const Vec3 right{bones.bind[0][12], bones.bind[0][13], bones.bind[0][14]}, left{bones.bind[1][12], bones.bind[1][13], bones.bind[1][14]};
    for (const float end_first : {1.f, -1.f}) { // (the Rust port's nose may be the other end)
        const Mat4 then = board_wheel_spin::deck_of_record(newer, {0, 1, 0}, {0, 0, end_first});
        const auto straight = board_wheel_spin::truck_tilt(steered, 0, then, right, left);
        check(straight && near(*straight, 0.f, 1e-4f), "straight trucks stay straight while the deck turns on");
    }
    check(board_wheel_spin::deck_of_record(newer, {0, 1, 0}, {1, 0, 0}) == newer && board_wheel_spin::deck_of_record(newer, {0, 0, 0}, {0, 0, 1}) == newer,
          "a record of no such deck: the deck drawn");
    // two boards at once, one of them a single piece (no wheel or truck bones): it stays whole, the other's parts still move
    auto piece = stock;
    for (std::size_t k = 0; k < 6; ++k) piece[k] = {1e30f, 1e30f, 1e30f, -1e30f, -1e30f, -1e30f};
    auto single = board_wheel_spin::make(piece);
    board_wheel_spin::set_trucks(single, seven, bones.bind, bones.settings, engine);
    board_wheel_spin::State single_state;
    single_state.tilt = {.1f, .1f};
    check(!single.valid && !single.steers && board_wheel_spin::palette(single, moved, board_wheel_spin::tilted_trucks(single, single_state), single_state, 7)[4] == moved, "a one-piece board rides its one matrix");

    // not a board: the matrix for every slot
    board_wheel_spin::State other;
    auto none = board_wheel_spin::palette(board_wheel_spin::make({}), moved, level, other, 3);
    check(none.size() == 3 && none[0] == moved, "no rig: the board's matrix everywhere");

    if (failures) return EXIT_FAILURE;
    std::printf("board_wheel_spin: all checks passed\n");
    return EXIT_SUCCESS;
}
