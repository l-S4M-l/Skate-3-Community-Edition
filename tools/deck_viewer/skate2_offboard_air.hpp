#pragma once
// Skate 2 in the air off the board (state 502): off a ledge, off the board, the run-out. When he leaves the ground one path is looked
// for ahead of him; until its landing is known he falls along the plain one, then he eases over to it and turns to land facing ahead.
// Skate 3 reworked it (offboard_air.hpp biped_air: several paths, a body with its own cadence).
// Skate 2: enter 82B6C9D0 (start 82B6CB38, twist 82B6CA30), update 82B6CE38 (turn 82B6D1B0), after the physics 82B6D420; the path
// 82B90868 / 82B90668 / 82B909D8 and what is read from it 82B90E10; getting on the board 823948F8.
#include "skate2_offboard_feet.hpp"

#include <functional>

namespace skate3::viewer::reference::skate2_air {

using trajectory::Trajectory;
namespace ops = offboard::landing_deck::trajectory_ops;
inline constexpr V4 kUp{0.f, 1.f, 0.f, 0.f};
inline constexpr float kStep = 1.f / 60.f, kDegree = 0.017453292f;

struct Settings {
    float jump_height{};
    std::int32_t start{};             // ticks along the path where the search begins
    V4 offset{};                      // of the search from the body
    float radius{};
    float turn{}, turn_change{};      // the most a tick, and the most it changes in one
    PointGraph<8> ease;               // the found path's share over the seconds since it is known
};
using Search = std::function<trajectory::QueryResult(const Trajectory& path, float radius)>; // both errors 0.25 (82BE7798)

struct Reading { // 48..136
    V4 position{}, velocity{}, landing_velocity{};
    float time_to_land{};
    bool lands{};
};
class Path {
public:
    bool known{}; // 5337
    void launch(const Settings& s, const V4& position, const V4& velocity, const V4& gravity, const Search& search) {
        *this = Path{};
        plain_ = {position, velocity, gravity, 2.f};
        V4 offset = s.offset;
        for (float& v : offset) v -= s.radius;
        found_ = {add(position, offset), velocity, gravity, 2.f};
        ops::shift(found_, s.start);
        const auto hit = search(found_, s.radius);
        lands_ = hit.valid();
        if (lands_) landing_velocity_ = madd(found_.acceleration, static_cast<float>(hit.contact_frame) * kStep, found_.velocity);
        ops::shift(found_, -s.start);
        found_.position = sub(found_.position, offset);
    }
    // `height`: the feet's over the ground.
    Reading read(const Settings& s, std::int32_t frame, float height, float dt) {
        Reading out;
        const float time = static_cast<float>(frame) * kStep;
        known = frame > 1; // the search answers in the tick after the launch
        out.position = plain_.position_at(time);
        if (known) {
            ease_ += dt;
            const float share = s.ease.evaluate(ease_);
            out.position = madd(out.position, 1.f - share, scale(found_.position_at(time), share));
            out.velocity = madd(found_.acceleration, time, found_.velocity);
            out.lands = lands_;
            out.landing_velocity = landing_velocity_;
        } else out.velocity = madd(plain_.acceleration, time, plain_.velocity);
        if (height > 0.f) {
            V4 ground = out.position;
            ground[1] -= height;
            out.time_to_land = ops::greatest_plane_time({out.position, out.velocity, offboard::landing_deck::GRAVITY, -1.f}, ground, kUp).value_or(0.f);
        }
        return out;
    }

private:
    Trajectory plain_{}, found_{};
    V4 landing_velocity_{};
    bool lands_{};
    float ease_{}; // seconds
};

struct Launch {
    V4 position{}, velocity{}; // of the body
    V4 gravity = offboard::landing_deck::GRAVITY; // the world's
    V4 forward{}, hips_up{};   // of the root before this tick; of the hips in the world
    bool jumps{};              // OB_StandingJump
    bool runs_out{};           // RunoutDismount, neither out of the air nor off the deck
};
struct Input {
    V4 position{}, velocity{};
    V4 forward{};
    float up{};                // of the root before this tick
    float height{};            // the feet's over the ground, negative in it
    float time{}, dt{};        // since the state began
    bool mounting{}, reverting{}; // OB_Mounting; the clip turns him round itself (AirDismounting)
};
struct Air {
    Path path;
    Reading now;
    float rate{}, turn{};  // radians this tick: kept, and with the twist he left the board with undone
    float twist{}, off{};  // that twist; how far his heading is from the way he flies
    std::int32_t frame{};
    bool landed{}, falls{};
    V4 body{};             // where the middle of his body goes this tick

    void enter(const Settings& s, const Launch& in, const Search& search) {
        *this = Air{};
        V4 velocity = in.velocity;
        if (in.jumps) {
            const float gravity = offboard::landing_deck::GRAVITY[1], up = ops::square_root(gravity * -1.f * 2.f * s.jump_height);
            velocity = scale(in.forward, 1.f / (up * -2.f / gravity)); // a metre ahead
            velocity[1] = up;
        } else if (in.runs_out) velocity = {velocity[0] * 0.9f, std::max(velocity[1], 2.8f), velocity[2] * 0.9f, velocity[3]};
        path.launch(s, in.position, velocity, in.gravity, search);
        twist = heading(in.hips_up, in.forward, 0.f);
    }
    // How hard landing on the deck may steer him (82B9B238).
    float assist() const { return frame < 4 ? 1.f : 0.5f; }
    void update(const Settings& s, const Input& in) {
        ++frame;
        now = path.read(s, frame, in.height, in.dt);
        landed = in.height < 0.f && in.time > 0.1f;
        steer(s, in);
        falls = (std::fabs(off) > 120.f * kDegree && !in.reverting) || (landed && std::fabs(off) > 55.f * kDegree) ||
                (!in.mounting && !now.lands && in.time > 0.1f) || -10.f > in.velocity[1] || 0.9f > in.up;
        body = falls ? madd(scale(offboard::landing_deck::GRAVITY, 0.5f), kStep * kStep, madd(in.velocity, kStep, in.position)) : now.position;
        if (falls) turn = 0.f;
    }
    bool stands_after() const { return landed && std::fabs(off) < 10.f * kDegree; } // OffBoard +69

private:
    static float heading(const V4& way, const V4& forward, float more) {
        return wipeout::math::wrap_angle(wipeout::orientation::projected_angle(way, forward, kUp) + more);
    }
    void steer(const Settings& s, const Input& in) { // 82B6D1B0
        off = -heading(now.velocity, in.forward, in.time < 0.2f ? -(std::fma(-in.time, 5.f, 1.f) * twist) : 0.f);
        const float gentle = off * 0.2f;
        float wish = off / (std::max(now.time_to_land, kStep) * 0.5f * 59.999996f);
        if (std::fabs(gentle) < std::fabs(wish)) wish = gentle;
        wish = std::min(std::max(wish, -s.turn), s.turn);
        rate = std::min(std::max(wish, rate - s.turn_change), rate + s.turn_change);
        turn = in.time < 0.2f ? std::fma(-twist, 1.f / 12.f, rate) : rate;
    }
};

// 82B5B440: a running jump on to the board starts the air (200) at a speed of its own, unless that is far from his. `mount`: ahead, up.
inline V4 mount_velocity(const std::array<float, 2>& mount, const V4& velocity, const Frame& effective) {
    const V4 wish = madd(effective[1], mount[1], scale(effective[2], mount[0]));
    return length(sub(wish, velocity)) > 4.f ? velocity : wish;
}
// 823948F8: with the board in his hand he may only get on where the clip has the board under him.
inline bool board_in_place(const Frame& wanted, const Frame& deck, bool in_air) {
    const float reach = in_air ? 0.3f : 0.2f, most = (in_air ? 40.f : 25.f) * kDegree;
    const V4 off = sub(wanted[3], deck[3]);
    const auto angle = [&](std::size_t axis) { return native_acos(std::min(std::max(dot3(wanted[axis], deck[axis]), -1.f), 1.f)); };
    return !(dot3(off, off) > reach * reach) && !(angle(2) > most) && !(angle(0) > most);
}

} // namespace skate3::viewer::reference::skate2_air
