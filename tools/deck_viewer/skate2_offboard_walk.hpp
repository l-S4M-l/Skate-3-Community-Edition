#pragma once
// How Skate 2 walks: its run clips say where the body goes between two footsteps, the step search finds the ground for
// the next two, and the way of the body is bent onto those. Skate 3 walks its controller and lets the clip follow.
// Skate 2, SkaterAnim: planning 82A96E28, the second step 823A0400, the found steps 82A952F0, the body 8234BE40, on and
// off 82A94A90, pushed off a wall 82A98338 and 82A985D0, turned to a step 82A98528, what a step is 82A94EE8.
// Locomotion::Trajectory: 82A9A050..82A9B5C0, 82A930B8. Read with Wispp's Skate 2 port (actor_animation_locomotion_*);
// the numbers are those of the player's copy, the turn (82A9B224..B374) and the hard braking (82A9A0EC) those of the game's last update, 1.02.
#include "skate2_offboard_steps.hpp"
#include "skate3/anim/playback_tree.hpp"

namespace skate3::viewer::reference::skate2_walk {

enum Action : int { kNone = -1, kRun = 0, kJump = 1, kAutoJump = 3, kLand = 4, kLandOneFoot = 5, kLandOut = 6, kStairsDown = 7, kStairsUp = 8,
                    kInclineDown = 9, kInclineUp = 10, kDismount = 12, kLanding = 13, kLandingOut = 14, kRunoutFront = 15, kRunoutBack = 16 };

inline constexpr float kWalkFrame = 1.f / 60.f, kDegree = 0.0174532925f;
inline constexpr V4 kFall{0.f, -9.81f, 0.f, 0.f}, kHalfFall{0.f, -4.905f, 0.f, 0.f};

inline float square_root(float v) { return v == 0.f ? 0.f : v * inverse_length_squared(v, 2); }
inline float limited(float v, float low, float high) {
    const float lower = fsel(low - v, low, v);
    return fsel(high - lower, lower, high);
}
inline float plane_angle(const V4& a, const V4& b, const V4& up) { // 823A10F8, then half a turn either way
    if (!(dot3(a, a) * dot3(b, b) > 0x1p-16f)) return 0.f;
    return wrap_fraction(signed_angle(sub(a, scale(up, dot3(up, a))), sub(b, scale(up, dot3(up, b))), up));
}
inline Frame yawed(const Frame& f, float angle) { // f * a turn about its own up
    const auto [sine, cosine] = sin_cos(angle);
    return {madd(f[2], -sine, scale(f[0], cosine)), f[1], madd(f[2], cosine, scale(f[0], sine)), f[3]};
}

// ---- the way from foot to foot (Locomotion::Trajectory) ----
struct Phase { // 0: foot down until the body is over it, 1: until it leaves, 2: in the air
    V4 from{};  // the body, seen from the foot
    V4 speed{}, way{}, end_speed{};
    float time{};
    int action = kNone;
};
struct Foot {
    std::array<Phase, 3> phases{};
    GroundPoint at{};
    V4 stride{0.f, 0.f, 1.f, 0.f};
    bool ready{}, stride_ready{};
};
struct FootPath {
    std::array<Foot, 4> planned{}, real{}; // by the clips; on the ground that was found
    int planned_foot{}, real_foot{}, phase = -1;
    float time{};
    bool first = true;

    // Before the first phase the game reads the unused bytes in front of the foot; they are 0 in fresh memory.
    int action() const { return phase < 0 ? 0 : real[real_foot].phases[phase].action; }
    bool set_phase(int foot, int next) {
        if (foot == planned_foot && next == phase) return false;
        if (phase != -1) planned[planned_foot].phases[phase].action = real[real_foot].phases[phase].action = kNone;
        if (foot != planned_foot) {
            planned[planned_foot].ready = false;
            real_foot = (real_foot + 1) % 4;
            planned_foot = foot;
        }
        phase = next;
        return true;
    }
    // From the first phase `starting` that is at least `after` phases ahead, for `count` phases.
    void set_action(int action, int starting, int after, int count) {
        bool open = false;
        for (int n = phase, ahead = 0, foot = 0; count && foot < 4; ++ahead) {
            open |= n == starting && ahead >= after;
            if (open) {
                planned[(planned_foot + foot) % 4].phases[n].action = real[(real_foot + foot) % 4].phases[n].action = action;
                --count;
            }
            if (++n == 3) { n = 0; ++foot; }
        }
    }
    void place(int foot, const V4& position) {
        if (first) {
            planned[foot].at = {position, kUp, 0};
            planned[foot].ready = true;
        } else planned[foot].at = real[real_foot].at;
    }
    // One attribute of the run clips; world: where the clips' axes point.
    void take(const anim::AnimationAttribute& a, bool mirrored, bool changed, const Frame& world) {
        static const auto length = anim::encode_name("SequenceStateLength"), raw = anim::encode_name("SequenceStateRawTime"),
                          from = anim::encode_name("DCOMFOOT"), speed = anim::encode_name("SCOMSTART"), way = anim::encode_name("DCOMSTARTEND"),
                          end = anim::encode_name("SCOMEND");
        const int n = a.sequence_id % 3;
        Phase& p = planned[(a.sequence_id / 3 + mirrored) % 4].phases[n];
        const auto value = [&](int i) { return bits(a.payload[i].value_or(0)); };
        if (a.kind != 1) {
            if (a.name == length) p.time = value(0);
            else if (changed && a.name == raw) time = std::fmin(value(0), 0.02f);
            return;
        }
        const V4 v = in_basis(world[0], world[1], world[2], {value(0), value(1), value(2), 0.f});
        if (a.name == from) { if (changed || n != 2) p.from = v; }
        else if (a.name == speed) p.speed = v;
        else if (a.name == way) p.way = v;
        else if (a.name == end) p.end_speed = v;
    }
    void plan_ahead() { // 82A9B5C0: where the clips put the next two feet
        for (int i = 0; i < 2; ++i) {
            const Foot& foot = planned[(planned_foot + i) % 4];
            Foot& next = planned[(planned_foot + i + 1) % 4];
            const Phase& air = foot.phases[2];
            const V4 body = madd(scale(kHalfFall, air.time), air.time, madd(air.speed, air.time, air.from));
            next.at.position = add(sub(body, next.phases[0].from), foot.at.position);
            next.ready = true;
        }
        Foot &next = planned[(planned_foot + 1) % 4], &after = planned[(planned_foot + 2) % 4];
        next.stride = sub(next.at.position, planned[planned_foot].at.position);
        after.stride = sub(after.at.position, next.at.position);
        if (!first) return;
        planned[planned_foot].stride = real[real_foot].stride = {0.f, 0.f, 1.f, 0.f};
        real[(real_foot + 3) % 4] = planned[(planned_foot + 3) % 4];
        real[(real_foot + 3) % 4].ready = false;
    }
    void step_from(int foot, StepInput& step) const { // 82A9A690
        const Foot& f = planned[foot % 4];
        step.foot = f.at.position;
        step.body = {0.f, 0.5f, 0.f, 0.f};
        step.reach = sub(sub(planned[(foot + 1) % 4].at.position, step.foot), step.body);
        const float over = (f.phases[phase].action == kJump ? 1.2f : step.reach[1]) - step.body[1];
        step.height = fsel(over, over + 0.1f, 0.1f);
        step.end_speed = f.phases[2].end_speed;
        step.timed = false;
        step.search = true;
    }
    void land_on(const GroundPoint& next, const GroundPoint& after) { // 82A9B3C0
        const int r = real_foot, r1 = (r + 1) % 4, r2 = (r + 2) % 4, p = planned_foot, p1 = (p + 1) % 4;
        real[r].at = planned[p].at;
        real[r1].at = next;
        real[r2].at = after;
        air(r1, p1, next.position, after.position);
        air(r, p, real[r].at.position, next.position);
        over_foot(r1, p1);
        leave_foot(r1, p1);
        over_foot(r, p);
        leave_foot(r, p);
        real[r1].stride = sub(next.position, real[r].at.position);
        real[r2].stride = sub(after.position, next.position);
        real[r1].stride_ready = real[r2].stride_ready = real[r2].ready = true;
        first = false;
    }
    V4 body(bool in_world) { // 82A9A410
        const Phase& p = real[real_foot].phases[phase];
        time = limited(time, 0.f, p.time);
        V4 at{};
        if (phase == 2) at = madd(scale(kHalfFall, time), time, madd(p.speed, time, p.from));
        else { // 82A9A050: a curve through time as well, so that its speed is the clips' at both ends
            const float t = p.time > 0.f ? time / p.time : time, rest = 1.f - t, span = p.time * 0.33f;
            const auto lane = [&](float speed, float way, float end_speed) {
                const float early = ((speed * span) * (rest * rest)) * t * 3.f;
                return std::fma(way * t, t * t, std::fma(((way - end_speed * span) * rest) * (t * t), 3.f, early));
            };
            const float when = lane(1.f, p.time, 1.f);
            for (int i = 0; i < 3; ++i) at[i] = lane(p.speed[i], p.way[i], p.end_speed[i]);
            if (when != 0.f) at = scale(scale(at, time), reciprocal2(when));
            at = add(at, p.from);
        }
        return in_world ? add(at, real[real_foot].at.position) : at;
    }
    float time_left() const { // until the next foot
        float left = real[real_foot].phases[phase].time - time;
        for (int n = phase + 1; n < 3; ++n) left += real[real_foot].phases[n].time;
        return left;
    }
    float clip_speed() const { // 82A9A388
        return first ? 1.f : limited(planned[planned_foot].phases[phase].time / real[real_foot].phases[phase].time, 0.001f, 1000.f);
    }
    // 82A99010 the foot has just come down, 82A98F20 it is in a flight longer than `longest`, 82A93418 the body is on its way down.
    bool foot_down(int foot, bool mirrored) const { return phase == 0 && !(time >= 0.1f) && (planned_foot + mirrored) % 2 == foot; }
    bool in_long_air(int foot, bool mirrored, float longest) const {
        return phase == 2 && real[real_foot].phases[2].time > longest && (planned_foot + mirrored) % 2 == foot;
    }
    bool past_top() const { // the game looks up the number of the found foot among the clips' feet
        const Phase& air = planned[real_foot].phases[2];
        return air.speed[1] * (-1.f / kFall[1]) < air.time;
    }

private:
    static float flat_length(const V4& v) { return square_root(dot3(flat(v), flat(v))); }
    void air(int r, int p, const V4& start, const V4& end) { // 82A9A7D0
        Phase& air = real[r].phases[2];
        const Foot &foot = planned[p], &next = planned[(p + 1) % 4];
        V4 to = add(next.phases[0].from, end);
        air.from = add(add(foot.phases[1].from, foot.phases[1].way), start);
        air.end_speed = next.phases[0].speed;
        const V4 way = sub(to, air.from);
        const V4 meant = sub(add(next.phases[0].from, next.at.position), add(foot.phases[2].from, foot.at.position));
        const V4 speed = scale(add(foot.phases[2].speed, foot.phases[1].end_speed), 0.5f);
        const V4 along = turned(speed, -plane_angle(way, meant, kUp));
        const float planned_time = foot.phases[2].time, rise = to[1] - air.from[1];
        float lasts;
        if (air.action == kJump) { // up to 1.7 m over the foot, then down
            const float top = start[1] + 1.7f, up = square_root(((top - air.from[1]) * kFall[1]) * -2.f), fall = top - to[1];
            lasts = -((1.f / kFall[1]) * up);
            if (fall > 0.f) lasts = square_root(((1.f / kFall[1]) * fall) * -2.f) + lasts;
        } else {
            constexpr float none = std::numeric_limits<float>::max();
            const auto over = [&](int i) { return std::fabs(along[i]) > 0.001f && along[i] * way[i] > 0.f ? way[i] / along[i] : none; };
            const float x = over(0), z = over(2);
            lasts = std::fabs(planned_time - z) < std::fabs(planned_time - x) ? z : x;
            if (lasts == none) lasts = planned_time;
            else if (lasts / planned_time < 0.75f) { // too short for the clip: what the fall needs, nearest to the clip's
                const float drop = rise * kFall[1], inverse = 1.f / kFall[1];
                float one, two;
                if (rise < 0.f) {
                    const float down = fsel(-speed[1], speed[1], 0.f), s = -square_root(std::fma(drop, 2.f, down * down));
                    one = (s - down) * inverse;
                    two = (-down - s) * inverse;
                } else {
                    const float up = fsel(-air.end_speed[1], 0.f, air.end_speed[1]), s = square_root(std::fma(up, up, -(drop * 2.f)));
                    one = (up - s) * inverse;
                    two = (-s - up) * inverse;
                }
                lasts = std::fabs(planned_time - one) < std::fabs(planned_time - two) ? one : two;
            }
        }
        lasts = fsel(lasts - kWalkFrame, lasts, kWalkFrame);
        air.speed = scale(sub(way, scale(scale(kHalfFall, lasts), lasts)), reciprocal2(lasts));
        air.end_speed = madd(kFall, lasts, air.speed);
        air.time = lasts;
        air.way = way;
        air.from = sub(air.from, start);
        real[r].ready = true;
    }
    void over_foot(int r, int p) { // 82A9B0F0
        Phase& out = real[r].phases[0];
        const Phase& in = planned[p].phases[0];
        const Foot& before = real[(r + 3) % 4];
        out.from = in.from;
        out.speed = in.speed;
        if (before.ready) {
            const Phase& air = before.phases[2];
            out.from = sub(add(add(air.from, air.way), before.at.position), real[r].at.position);
            const float share = (air.time / planned[(p + 3) % 4].phases[2].time) * 0.5f;
            out.speed = scale(madd(air.end_speed, share, scale(in.speed, 1.f - share)), 0.5f);
        }
        out.way = sub(scale(add(add(in.way, planned[p].phases[1].from), in.from), 0.5f), out.from);
        out.end_speed = in.end_speed;
        out.time = (flat_length(out.way) / flat_length(in.way)) * in.time;
    }
    void leave_foot(int r, int p) { // 82A9AED0
        Phase& out = real[r].phases[1];
        const Phase &in = planned[p].phases[1], &over = real[r].phases[0], &air = real[r].phases[2];
        out.from = add(over.from, over.way);
        out.speed = over.end_speed;
        out.way = sub(air.from, out.from);
        const float share = (air.time / planned[p].phases[2].time) * 0.5f;
        out.end_speed = scale(madd(air.speed, share, scale(in.end_speed, 1.f - share)), 0.5f);
        out.time = (flat_length(out.way) / flat_length(in.way)) * in.time;
    }
};

// ---- what a step is (82A94EE8) ----
struct StrideLook { float rise{}, length{}, next_rise{}, next_length{}, normal{}, next_normal{}, up_speed{}, speed{}; };
inline int step_action(int& memory, int phase, const StrideLook& s) {
    const float length = std::fabs(s.length), next_length = std::fabs(s.next_length);
    const float slope = phase == 0 ? (length > 0.0001f ? s.rise / length : 0.f) : (next_length > 0.0001f ? s.next_rise / next_length : 0.f);
    // The game hands the two normals over the other way round.
    const float normal = phase == 0 ? s.next_normal : s.normal;
    float angle = 4.5f, stairs = 0.15f, incline = 0.07f, jump = 0.7f;
    const int before = memory;
    if (before == kAutoJump) jump *= 0.85f;
    if (before == kLand || before == kLandOneFoot || before == kStairsDown || before == kInclineDown) jump *= 1.15f;
    if (before == kLand || before == kLandOneFoot || before == kStairsDown || before == kStairsUp) stairs *= 0.9f;
    if (before == kInclineDown || before == kInclineUp) { angle *= 0.85f; incline *= 0.85f; }
    const float tilt = sin_cos(angle * kDegree).first;
    const bool falling = s.up_speed < -4.5f, on_incline = length < 2.3f || phase != 0, on_stairs = length < 1.7f || phase != 0;
    const bool no_drop = s.next_rise > -jump || phase == 0, not_landing = before != kLand || phase != 0;
    if (falling && phase == 0) return memory = kLand;
    if (normal > tilt && slope > -0.3f && no_drop && slope < -incline && on_incline) return memory = kInclineDown;
    if (slope < -stairs && on_stairs && no_drop) return memory = kStairsDown;
    if (normal < -tilt && slope < 0.5f && slope > incline && on_incline && not_landing) return memory = kInclineUp;
    if (slope > stairs && on_stairs && (before != kJump || length > 1.2f) && not_landing) return memory = kStairsUp;
    if (falling) return memory = kLand;
    if (s.up_speed < -2.85f && (phase == 0 || before == kNone)) { memory = kNone; return kLandOneFoot; }
    if (!(s.next_rise > -jump)) return memory = kAutoJump;
    if (before == kLand) { memory = phase == 2 ? kNone : kLand; return kLandOut; }
    memory = kRun;
    return before == kNone || before == kJump ? kRun : before;
}

// ---- the walker ----
struct WalkTuning { // from the player's Skate 2 file
    float sprint_up{}, sprint_down{};
    float long_air{}; // seconds
    PointGraph<8> speed{}, turn{}, step_turn{}; // stick to speed; stick and angle to a step to degrees
};
struct WalkClips { std::optional<float> speed; std::vector<anim::SettableAttribute> attributes; }; // for the run sequence
struct WalkBody {
    bool moves{};                 // false: the clip has not moved yet, there is no body to follow
    V4 body{}, from_foot{};       // the middle of the body, in the world and from the foot
    bool on_step{};               // step, step_normal: the higher one of this footstep and the next
    V4 step{}, step_normal{};
    Frame turn = kIdentity;       // for the root of the pose
    bool lost{};                  // the body jumped, or fell too long: fall
    bool long_air{}, jumping{}, running_out{};
    std::array<bool, 2> down{};   // left, right
    std::array<V4, 2> foot{};
    std::array<std::uint32_t, 2> surface{};
};

struct Walk {
    FootPath path;
    // Set by the graph and the states.
    bool on{};              // 82A94A90
    bool mirrored{}, empty_hands{};
    bool ease = true;       // the speed changes in steps
    bool dismount{}, landing{}, on_both{}, runout_front{}, runout_back{}; // how the next steps start; on_both: land on two feet
    std::array<V4, 2> feet{}; // right, left

    float desired{}, speed{}, level{}, turn{}, off_time{}, time_to_foot{};
    bool holds = true; // false: the walk cannot go on. Ready from the start: constructor 82A93D44
    int foot_now = -1;

    bool usable() const { return holds && off_time > 0.5f; }
    bool wants_sprint() const { return level >= 0.5f; }
    bool dismounting() const { return dismount || path.action() == kDismount; }
    bool lands() const { return landing || path.action() == kLanding || path.action() == kLandingOut; }
    bool runs_out() const { return runout_front || runout_back || path.action() == kRunoutFront || path.action() == kRunoutBack; }
    bool moving() const { return on && ran_; }  // the clip on is the walk's and has moved
    bool wants_mount() const { return quick_; } // 82A933F8: onto the board in the air
    bool may_stop() const { return !(speed > 0.2f) && last_phase_ != 2; }

    void start(const Frame& world, const V4& velocity) {
        reset(true);
        foot_now = last_foot_ = -1;
        feet = {};
        applied_ = turned_ = kIdentity;
        path = {};
        world_ = world;
        speed = dot3(world[2], velocity) * (mirrored ? -1.f / 4.2f : 1.f / 4.2f);
    }
    void stop() {
        reset(false);
        off_time = 0.f;
        world_ = kIdentity;
        speed = 0.f;
        dismount = runout_front = runout_back = false;
    }
    void first_foot(int foot) { path.planned_foot = path.real_foot = foot; } // the sequence starts at StartSequenceID = foot * 3

    // One tick: take_steps, the graphs, plan and its search, move, the physics, plan_second and its search.
    // `push`: how far the body was moved out of a wall since the last tick; `pushed`: by something nearby.
    const StepInput& plan(float dt, std::span<const anim::AnimationAttribute> sequence, std::span<const anim::MotionGraphAttribute> wishes,
                          const V4& push, bool pushed, const WalkTuning& tuning) {
        static const auto kTurn = anim::encode_name("OB_TURN");
        const bool moved = push_back(push, pushed);
        const int start = read_wishes(wishes, tuning);
        turned_ = kIdentity;
        turn = 0.f;
        const int before = path.action();
        Frame axes = mirrored ? yawed(world_, bits(0x40490FDBu)) : world_;
        bool any = false, changed = false;
        for (const auto& a : sequence) {
            if (a.sequence_id == -1) continue;
            if (!any) {
                any = true;
                const int foot = (a.sequence_id / 3 + mirrored) % 4, phase = a.sequence_id % 3;
                changed = path.set_phase(foot, phase);
                stage_ = a.sequence_id;
                if (phase < 2 || before == 0) {
                    foot_now = foot;
                    float stick = 0.f;
                    for (const auto& w : wishes) if (w.name == kTurn) stick = w.value;
                    turn = tuning.turn.evaluate(unit(std::fabs(stick))) * kDegree * (stick > 0.f ? -1.f : 1.f) * dt * (desired <= 0.85f ? 3.2f : 2.4f);
                }
                if (moved) {
                    turn = turn_from_wall(axes[2], before == kJump || before == kAutoJump);
                    held_ = {};
                } else turn = step_turn_ + turn;
                if (turn != 0.f) {
                    axes = yawed(axes, turn);
                    turned_ = yawed(kIdentity, turn);
                    world_ = yawed(world_, turn);
                }
            }
            path.take(a, mirrored, changed, axes);
        }
        // No clip has said anything yet: the game reads in front of its tables here.
        path.phase = std::max(path.phase, 0);
        foot_now = std::max(foot_now, 0);
        if (foot_now != last_foot_) {
            path.place(foot_now, feet[foot_now & 1]);
            held_ = {};
        }
        if (moved && has_body_) {
            const V4 out = normalize_safe(push_, {});
            const float into = dot3(flat(sub(path.body(true), last_body_)), out);
            if (into < 0.f) {
                path_push_ = madd(out, -into, path_push_);
                world_[3] = add(world_[3], path_push_);
                V4& foot = path.planned[path.planned_foot].at.position;
                foot = add(foot, path_push_);
            } else path_push_ = {};
        } else path_push_ = {};

        if (jump_) path.set_action(kJump, 0, 1, 3);
        jump_ = false;
        if (mount_) quick_ = true;
        if (start == kLanding) {
            path.set_action(kLanding, 0, 0, 3);
            path.set_action(kLandingOut, 0, 3, 3);
        } else if (start != kNone) path.set_action(start, 0, 0, 6);
        if (ran_) last_foot_ = foot_now;
        path.plan_ahead();
        path.step_from(foot_now, steps_[0]);
        ask(0, before);
        return steps_[0];
    }
    // The step after the first one; none if that was not found.
    const StepInput* plan_second(const StepResult& first) {
        path.step_from(foot_now + 1, steps_[1]);
        if (first.valid) {
            steps_[1].foot = first.position;
            ask(1, path.action());
        }
        asked_[1] = add(add(steps_[1].foot, steps_[1].body), steps_[1].reach);
        return first.valid ? &steps_[1] : nullptr;
    }
    WalkClips take_steps(float dt, const StepResult& first, const StepResult& second, const WalkTuning& tuning) {
        time_to_foot = path.time_left();
        const GroundPoint next = hold(0, first, first.valid), after = hold(1, second, first.valid && second.valid);
        const int phase = path.phase, foot = path.real_foot, action = path.action();
        if (!(first.valid && second.valid)) {
            desired = fsel(-desired, desired, 0.f);
            if (misses_[0] > 3) {
                holds = jump_ = false;
                path.time += dt;
                return {};
            }
        }
        if (action != kJump && action != kAutoJump) { // the ground ahead ends: stop
            const float ahead = length(flat(sub(after.position, next.position))), here = length(flat(sub(next.position, path.real[foot].at.position)));
            if (ahead / here < 0.3f) desired = fsel(-desired, desired, 0.f);
        }
        const V4 origin = add(steps_[0].foot, steps_[0].body);
        const float to_next = plane_angle(sub(next.position, origin), steps_[0].reach, kUp);
        const float to_after = plane_angle(sub(after.position, origin), add(steps_[1].reach, steps_[0].reach), kUp);
        path.land_on(next, after);
        const auto step_turn = [&](float angle) { return tuning.step_turn.evaluate(std::fabs(angle)) * (angle > 0.f ? 1.f : -1.f); };
        step_turn_ = step_turn(to_next);
        if (!(std::fabs(step_turn_) > 0.f)) step_turn_ = step_turn(to_after);
        if (turn * step_turn_ < 0.f) step_turn_ = 0.f;
        WalkClips out{path.clip_speed(), {}};
        if (quick_) out.speed = fsel(*out.speed - 1.f, *out.speed, 1.f);
        path.time += dt;
        applied_ = turned_;
        describe(out.attributes, phase, foot, action);
        last_phase_ = phase;
        return out;
    }
    WalkBody move(const WalkTuning& tuning) {
        WalkBody out;
        out.jumping = path.action() == kJump;
        out.running_out = runs_out();
        if (ran_) follow(out);
        else {
            has_body_ = false;
            last_body_ = {};
        }
        off_time += kWalkFrame;
        ran_ = on;
        if (path.phase == 2) {
            const float air = path.real[path.real_foot].phases[2].time;
            out.long_air = air > tuning.long_air;
            out.lost |= path.time > 0.8f && air > 1.4f && !quick_;
        }
        return out;
    }

private:
    struct Held { GroundPoint last{}, older{}; bool has{}, has_older{}; };

    void follow(WalkBody& out) {
        V4& foot = path.real[path.real_foot].at.position;
        foot = add(foot, path_push_);
        out.moves = true;
        out.body = path.body(true);
        out.from_foot = path.body(false);
        const Foot &now = path.real[path.real_foot], &next = path.real[(path.real_foot + 1) % 4];
        out.on_step = now.ready;
        if (now.ready) {
            const GroundPoint& step = next.ready && next.at.position[1] > now.at.position[1] ? next.at : now.at;
            out.step = step.position;
            out.step_normal = step.normal;
        }
        out.turn = applied_;
        const V4 jumped = sub(out.body, last_body_);
        out.lost = has_body_ && !quick_ && !(dot3(jumped, jumped) < 0.7f * 0.7f);
        last_body_ = out.body;
        has_body_ = true;
        if (path.phase < 2) {
            const int side = foot_now & 1 ? 0 : 1;
            out.down[side] = true;
            out.foot[side] = now.at.position;
            out.surface[side] = now.at.surface;
        }
        if (!on) {
            dismount = runout_front = runout_back = false;
            path = {};
        }
    }
    void reset(bool enable) {
        desired = time_to_foot = push_time_ = step_turn_ = turn = level = 0.f;
        misses_ = {};
        held_ = {};
        sprint_ = mount_ = has_body_ = turned_away_ = false;
        on = enable;
        holds = true;
        path_push_ = last_body_ = push_ = push_normal_ = {};
    }
    bool push_back(V4 push, bool pushed) { // 82A98338
        if (!(push_time_ > 0.f) && !pushed) push = {};
        push_ = flat(madd(push, 0.9f, scale(push_, 1.f - 0.9f)));
        if (dot3(push_, push_) > 0.005f * 0.005f) {
            push_normal_ = normalize_safe(push_, {});
            push_time_ = 0.17f;
        } else path_push_ = {};
        if (!(push_time_ > 0.f)) return false;
        push_time_ -= kWalkFrame;
        path_push_ = clamp_length(push_, 0.03f);
        return true;
    }
    int read_wishes(std::span<const anim::MotionGraphAttribute> wishes, const WalkTuning& tuning) {
        static const auto kJumpName = anim::encode_name("OB_JUMP"), kMountName = anim::encode_name("OB_MOUNTING"), kSpeedName = anim::encode_name("Speed"),
                          kSprintName = anim::encode_name("OB_Sprint");
        int start = kNone;
        sprint_ = mount_ = false;
        for (const auto& w : wishes) {
            if (w.name == kJumpName) { jump_ = true; break; }
            if (w.name == kMountName) { mount_ = true; break; }
            if (w.name == kSpeedName) desired = w.value;
            else if (w.name == kSprintName) {
                if (!(limit_ > 0.95f)) limit_ += 0.05f;
                sprint_ = true;
            } else { // any other wish starts what is waiting, one at a time
                for (const auto& [waits, action] : {std::pair<bool*, int>{&dismount, kDismount}, {&landing, kLanding}, {&runout_front, kRunoutFront}, {&runout_back, kRunoutBack}})
                    if (start == kNone && *waits) { *waits = false; start = action; }
                if (start != kNone) break;
            }
        }
        level = unit(sprint_ ? tuning.sprint_up + level : level - tuning.sprint_down);
        if (sprint_) desired = 1.f;
        else if (!(limit_ < 0.85f)) limit_ -= 0.05f;
        if (turned_away_) holds = false;
        desired = tuning.speed.evaluate(limited(desired, -limit_, limit_));
        return start;
    }
    float turn_from_wall(const V4& heading, bool in_air) { // 82A985D0: along the wall, whichever way is nearer
        if (dot3(push_normal_, heading) > 0.f) return 0.f;
        const V4 side{-push_normal_[2], 0.f, push_normal_[0], 0.f};
        const V4 way = normalize_safe(dot3(side, heading) > dot3(minus(side), heading) ? side : minus(side), {});
        float angle = plane_angle(heading, way, kUp);
        if (std::fabs(angle) > (in_air ? 15.f : 60.f) * kDegree) {
            angle = 0.f;
            turned_away_ = true;
        }
        return limited(angle, -2.5f * kDegree, 2.5f * kDegree);
    }
    void ask(int i, int action) {
        StepInput& s = steps_[i];
        s.turn = turn;
        s.spread = std::fma(static_cast<float>(misses_[i] % 3) * (25.f * kDegree - 5.f * kDegree), 1.f / 3.f, 5.f * kDegree);
        s.sprinting = sprint_ && (action == kRun || action == kInclineDown || action == kInclineUp || action == kAutoJump || action == kJump);
        asked_[i] = add(add(s.foot, s.body), s.reach);
        s.highest = s.foot[1] + (path.action() == kJump ? 1.2f : 0.6f);
    }
    // The step to use: one that jumps between two places is held where it was.
    GroundPoint hold(int i, const StepResult& result, bool valid) {
        Held& h = held_[i];
        if (!valid) {
            ++misses_[i];
            return h.has ? h.last : GroundPoint{asked_[i], kUp, 0};
        }
        misses_[i] = 0;
        const GroundPoint found{result.position, result.normal, result.surface};
        if (!h.has) {
            h.has = true;
            return h.last = found;
        }
        const float moved = length(sub(found.position, h.last.position)), off = length(sub(found.position, asked_[i])),
                    last_off = length(sub(h.last.position, asked_[i]));
        const float back = h.has_older ? length(sub(h.older.position, found.position)) : std::numeric_limits<float>::max();
        h.older = h.last;
        h.has_older = true;
        const bool keep = (back < 0.3f && moved > back * (i == 0 ? 2.4f : 2.5f)) || (last_off < off && last_off < 0.3f && off < 0.3f)
            || (off > 0.3f && path.phase == 2);
        if (!keep) h.last = found;
        return h.last;
    }
    static StrideLook look(const Foot& foot, const Foot& next, const V4& velocity, V4& way) {
        way = normalize_safe(flat(foot.stride), {});
        const V4 next_way = normalize_safe(flat(next.stride), {});
        return {foot.stride[1], length(foot.stride), next.stride[1], length(next.stride), dot3(way, foot.at.normal), dot3(next_way, next.at.normal),
                velocity[1], dot3(way, velocity)};
    }
    // Tells each of the sequence's twelve clips what its step looks like.
    void describe(std::vector<anim::SettableAttribute>& out, int first_phase, int foot, int first_action) {
        int stage = stage_;
        const auto set = [&](const char* name, float value) { out.push_back({anim::encode_name(name), value, false, stage}); };
        auto& real = path.real;
        const Foot& previous = real[(foot + 3) % 4];
        int next = (foot + 1) % 4;
        V4 way{};
        StrideLook s = look(real[foot], real[next], previous.ready ? previous.phases[2].end_speed : real[foot].phases[0].speed, way), shown{};
        if (real[foot].stride_ready && first_action != kRun && first_action != kJump && first_action != kInclineDown)
            speed = std::fmin(dot3(real[foot].phases[first_phase].speed, way), speed);
        const bool was_quick = quick_, was_both = on_both;
        quick_ = on_both = false;
        float going = speed;
        int phase = first_phase, passed = first_phase == 0 ? -1 : 0, action = kNone, memory = kNone;
        for (int n = 0; n < 12; ++n) {
            if (passed < 2 && real[foot].ready && real[next].ready) {
                const int set_before = action = real[foot].phases[phase].action;
                const bool ahead = n > (first_phase == 2 ? 1 : 0);
                shown = s;
                if (ahead) {
                    strides(set, s);
                    set("YSpeed", s.up_speed);
                    set("ZSpeed", s.speed);
                    if (action == kJump) memory = kJump;
                    else {
                        action = step_action(memory, phase, s);
                        path.set_action(action, phase, n - 1, 1);
                    }
                    if (set_before >= kDismount && action != kAutoJump) path.set_action(action = set_before, phase, n - 1, 1);
                } else memory = action == kLandOut && phase != 2 ? kLand : kNone;
            } else strides(set, shown);
            if (phase != 2 && phase != last_phase_) {
                float wanted = desired;
                if (ease && (action == kRun || action == kInclineDown)) {
                    if (desired > speed) { if (!(desired - going < 0.2f)) wanted = going + 0.2f; }
                    else if (desired <= 0.f) wanted = going - 1.f;
                    else if (!(going - desired < 0.15f)) wanted = going - 0.15f;
                }
                going = unit(wanted);
                if (n == 0) speed = going;
            }
            set("NormalizedSpeed", going);
            if (action == kJump || action == kAutoJump) quick_ = was_quick;
            if (action == kLanding) on_both = was_both;
            if (action != kNone) set(name(action), 0.f);
            stage = (stage + 1) % 12;
            if (++phase == 1) ++passed;
            if (phase == 3) {
                const V4 velocity = real[foot].phases[2].end_speed;
                phase = 0;
                foot = next;
                next = (next + 1) % 4;
                s = look(real[foot], real[next], velocity, way);
            }
        }
    }
    static void strides(const auto& set, const StrideLook& s) {
        set("YPrevStride", s.rise);
        set("ZPrevStride", s.length);
        set("YNextStride", s.next_rise);
        set("ZNextStride", s.next_length);
        set("NextSlope", s.next_length > 0.001f ? s.next_rise / s.next_length : 0.f);
        set("PrevSlope", s.length > 0.001f ? s.rise / s.length : 0.f);
    }
    const char* name(int action) const {
        switch (action) {
        case kRun: return empty_hands ? "RunNB" : "Run";
        case kJump: return "Jump";
        case kAutoJump: return "AutoJump";
        case kLand: return "Land";
        case kLandOneFoot: return "Land1FT";
        case kLandOut: case kLandingOut: return "LandOut";
        case kStairsDown: return "StairsDN";
        case kStairsUp: return "StairsUP";
        case kInclineDown: return "InclineDN";
        case kInclineUp: return "InclineUP";
        case kDismount: return "Dismount";
        case kLanding: return on_both ? "Land" : "Land1FT";
        case kRunoutFront: return "RunoutFront";
        default: return "RunoutBack";
        }
    }

    Frame world_ = kIdentity, turned_ = kIdentity, applied_ = kIdentity;
    V4 push_{}, push_normal_{}, path_push_{}, last_body_{};
    float push_time_{}, step_turn_{}, limit_ = 0.8f;
    bool ran_{}; // on when the body last moved
    bool jump_{}, mount_{}, sprint_{}, quick_{}, has_body_{}, turned_away_{};
    int last_foot_ = -1, last_phase_ = -1, stage_{};
    std::array<int, 2> misses_{};
    std::array<StepInput, 2> steps_{};
    std::array<V4, 2> asked_{};
    std::array<Held, 2> held_{};
};

} // namespace skate3::viewer::reference::skate2_walk
