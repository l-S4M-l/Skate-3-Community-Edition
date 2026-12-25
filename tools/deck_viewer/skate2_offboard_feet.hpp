#pragma once
// Skate 2's feet off the board (OffBoardFeetIK): where the standing, walking and jumping body puts each foot.
// Skate 3 reworked it (offboard_air.hpp biped_air::recovered::feet); what differs is listed in research/SKATE2_PHYSICS.md.
// Skate 2: enter 82B99208, reset 82B992B8, one line against the other 82B99588, read 82B99658, targets 82B99718 (82B9AA88,
// 82B9A900, 82B9A018, 82B9A1B0, 82B9A640), bad ground 82B99788, height 82B99E90 standing and 82B99CF0 in the air.
#include "offboard_air.hpp"

namespace skate3::viewer::reference::skate2_feet {

using Foot = std::size_t; // 0 left, 1 right
struct Line { V4 position{}, normal{}; std::uint32_t surface{}; bool valid{}; };
struct Input {
    std::array<Line, 2> lines{};
    std::array<std::array<V4, 2>, 2> local{}, world{}; // ankle and toe of each foot in the animation and in the world
    Frame root{}, inverse_root{};
    V4 step{};                        // the clip's own movement this tick
    bool mirrored{};
    std::array<bool, 2> hold{};       // FixLeftFoot, FixRightFoot
    bool mounting{};                  // OB_Mounting: no push off bad ground
    bool walking{};                   // the walk gives the feet
    std::array<float, 2> down{};      // walking: how far each foot is down, and where
    std::array<V4, 2> place{};
    bool in_air{};                    // state 502
};

struct Feet {
    enum Support : std::uint32_t { left, right, none, walk, air };
    std::array<V4, 2> out{};          // 0
    V4 lock{};                        // 32
    std::array<V4, 2> foot{};         // 48
    V4 push{};                        // 80: off bad ground
    V4 way{};                         // 96: the last way the clip moved
    V4 from{};                        // 112
    std::array<V4, 2> normal{V4{0.f, 1.f, 0.f, 0.f}, V4{0.f, 1.f, 0.f, 0.f}}; // 128
    std::array<Line, 2> line{};       // 160, 208
    float root_height{};              // 256
    float support_time{};             // 260
    std::array<float, 2> lift{};      // 264: a foot flat on a slope
    float height{};                   // 272
    std::array<float, 2> release{};   // 276
    std::uint32_t support = none;     // 284
    std::int32_t pushed{}, bad_ground{}, hanging{}; // 288, 292, 296
    std::array<bool, 2> low{}, down{}; // 300, 302
    bool follow{};                    // 304: state 501
    bool falls{};                     // 305
    bool moving{};                    // 306

    void enter(std::uint32_t before, std::uint32_t state, foot_ik::FootIkState& ik) { // 82B99208
        if (!(before >= 500 && before <= 502) && before != 504) {
            *this = Feet{};
            ik.enable_feet(false);
            for (auto& limb : ik.limbs) { limb.board_blend = limb.external_blend = 0.f; limb.mode = foot_ik::Mode::disabled; }
        }
        follow = state == 501;
    }
    void read(const Input& in) { // 82B99658
        line = in.lines;
        for (Foot i = 0; i < 2; ++i) foot[i] = in.world[i][0];
    }
    void compare_lines() { // 82B99588: a line much higher or lower than its foot, unless the other is too
        if (!line[0].valid || !line[1].valid) return;
        const std::array<float, 2> off{line[0].position[1] - foot[0][1], line[1].position[1] - foot[1][1]};
        if (!(std::fabs(off[0] - off[1]) > 0.3f)) return;
        for (Foot i = 0; i < 2; ++i)
            if (std::fabs(off[i]) > 0.3f) line[i].valid = false;
    }
    void place(const Input& in, const V4& effective_position, foot_ik::FootIkState& ik) { // 82B99718
        if (pushed == 0) from = effective_position;
        find_ground(in);
        choose_support(in);
        move_feet(in);
        write(in, ik);
    }
    void stand_off_bad_ground(const Input& in, const V4& forward) { // 82B99788
        std::array<bool, 2> bad{};
        bool both = true;
        if (line[0].valid || line[1].valid) {
            const std::array<float, 2> above{foot[0][1] - line[0].position[1], foot[1][1] - line[1].position[1]};
            const auto hangs = [&](Foot i) { return !line[i].valid || above[i] > 0.18f; };
            hanging = hangs(0) && hangs(1) ? hanging + 1 : 0;
            for (Foot i = 0; i < 2; ++i) bad[i] = !line[i].valid || above[i] > 1.f || 0.6f > line[i].normal[1];
            both = bad[0] && bad[1];
        }
        bad_ground = both ? bad_ground + 1 : 0;
        if (bad_ground > 20 || hanging > 40) falls = true;
        moving = false;
        if ((!bad[0] && !bad[1]) || in.mounting) { // without any ground under both feet too: `bad` stays false then
            pushed = 0;
            push = way = {};
            return;
        }
        const V4 moved = turned(in.root, in.step);
        if (dot3(moved, moved) > 0.0001f) {
            way = normalize(moved);
            moving = true;
            pushed = 0;
        }
        const V4 away = bad[0] == bad[1] ? scale(forward, -1.f) : bad[0] ? sub(foot[1], foot[0]) : sub(foot[0], foot[1]);
        const V4 off = normalize_safe(flat(away), {});
        const bool against = moving && 0.f > dot3(off, way);
        if (++pushed < 30) {
            push = scale(normalize_safe(flat(against ? off : sub(off, forward)), {}), 0.005f);
            if (against) push = sub(push, flat(moved));
        } else {
            push = {};
            pushed = 30;
        }
    }
    float stand_height(const Input& in, const Frame& effective) { // 82B99E90
        root_height = in.root[3][1];
        float ground = root_height;
        if (line[0].valid) ground = line[0].position[1] + slope_lift(0, effective);
        if (line[1].valid) ground = lower(line[1].position[1] + slope_lift(1, effective), ground);
        return root_height - ground;
    }
    float air_height(const Input& in, const Frame& effective) { // 82B99CF0
        root_height = in.root[3][1];
        float least = 10.f;
        for (Foot i = 0; i < 2; ++i)
            if (line[i].valid) {
                const float above = foot[i][1] - (line[i].position[1] + slope_lift(i, effective));
                least = least - above >= 0.f ? above : least;
            }
        return least;
    }

private:
    static V4 flat(V4 v) { v[1] = 0.f; return v; }
    static V4 turned(const Frame& m, const V4& v) { return madd(m[2], v[2], madd(m[1], v[1], scale(m[0], v[0]))); }
    static float lower(float ground, float before) { return before - ground >= 0.f ? ground : before; } // fsel
    static V4 upright(V4 n) { // 82B9A900: no steeper than 0.9 up
        if (!(0.9f > n[1])) return n;
        n[1] = 0.f;
        const float across = length(n);
        if (!(across > 0.f)) return n;
        n = scale(n, wipeout::math::reciprocal(across) * length(V4{std::sqrt(0.19f), 0.f, 0.f, 0.f}));
        n[1] = 0.9f;
        return n;
    }
    static V4 within(const V4& a, const V4& b, float reach) { // `a`, or as near to it as `reach` from `b` allows
        const V4 off = sub(a, b);
        const float distance = length(off);
        return distance > reach ? madd(off, reach / distance, b) : a;
    }
    float slope_lift(Foot i, const Frame& effective) {
        const V4 &side = effective[0], &n = line[i].normal;
        return lift[i] = dot3(normalize_safe(sub(n, scale(side, dot3(side, n))), {}), effective[2]) * 0.2f;
    }
    void find_ground(const Input& in) { // 82B9AA88
        for (Foot i = 0; i < 2; ++i) {
            normal[i] = upright(line[i].normal);
            low[i] = in.local[i][0][1] < 0.09f && in.local[i][1][1] < 0.09f;
            if (line[i].valid) {
                const float toe = dot3(normal[i], sub(in.world[i][1], line[i].position)), ankle = dot3(normal[i], sub(in.world[i][0], line[i].position));
                down[i] = (toe - ankle >= 0.f ? toe : ankle) < 0.09f;
            } else down[i] = low[i];
        }
        if (in.hold[in.mirrored]) down = {true, false};
        else if (in.hold[!in.mirrored]) down = {false, true};
    }
    void choose_support(const Input& in) { // 82B9A018
        support_time += bits(0x3c888889u);
        std::uint32_t now = none;
        if (in.walking) now = walk;
        else if (in.in_air) now = air;
        else if (follow && down[0] != down[1]) now = down[0] ? left : right;
        if (now == support) return;
        support = now;
        support_time = 0.f;
        lock = support < none ? in.world[support][0] : V4{};
    }
    void move_feet(const Input& in) { // 82B9A1B0
        if (support == walk) {
            for (Foot i = 0; i < 2; ++i)
                if (in.down[i] > 0.f) out[i] = in.place[i];
            return;
        }
        for (Foot i = 0; i < 2; ++i) {
            V4 to = foot[i];
            if (support == i) {
                const V4 off = flat(sub(lock, to));
                if (!(bits(0x3bd1b717u) > dot3(off, off))) {
                    const float y = lock[1];
                    lock = i == 0 ? within(flat(lock), flat(to), 0.08f) : within(lock, to, 0.08f); // the right one is held in height too
                    lock[1] = y;
                }
                out[i] = lock;
                continue;
            }
            if (line[i].valid) {
                const float y = to[1] - (lift[i] >= 0.f ? lift[i] : 0.f), ground = line[i].position[1], low_end = ground + 0.02f;
                float up = (y - root_height) + ground;
                up = up - (low_end + 0.08f) >= 0.f ? low_end + 0.08f : up;
                up = up - low_end >= 0.f ? up : low_end;
                up = y - up >= 0.f ? y : up;
                to[1] = up - y > 0.4f ? y : up;
            }
            float share = 1.f;
            if (release[i] > 0.f) {
                const float left_over = release[i] - bits(0x3c888889u);
                release[i] = left_over >= 0.f ? left_over : 0.f;
                share = std::fma(-release[i], 10.f, 1.f);
            }
            out[i] = madd(to, share, scale(out[i], 1.f - share));
        }
    }
    void write(const Input& in, foot_ik::FootIkState& ik) { // 82B9A640
        const auto world = [&](Foot i) {
            ik.external_targets[i].world_position = out[i];
            ik.limbs[i].external_target_set = true;
            ik.limbs[i].target_blend = 1.f;
        };
        for (Foot i = 0; i < 2; ++i) {
            if (support == walk) {
                if (in.down[i] > 0.f) world(i);
                continue;
            }
            if (support == i) {
                world(i);
                release[i] = 0.1f;
            } else {
                ik.external_targets[i].animation_position = transform_point(in.inverse_root, out[i]);
                ik.limbs[i].local_target_set = true;
                ik.limbs[i].target_blend = support == air ? 1.f : 0.4f;
            }
            if (down[i] && line[i].valid && line[i].normal[1] > 0.7f) offboard::biped_air::recovered::feet::set_normal(ik.external_targets[i], normal[i]);
        }
    }
};

} // namespace skate3::viewer::reference::skate2_feet
