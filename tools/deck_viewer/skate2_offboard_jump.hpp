#pragma once
// Skate 2's jump on the spot off the board (state 503). While the clip winds up, standing looks for a place to come down, the way the
// stick points or straight ahead; from the take-off on the body flies there in one arc. Skate 3 has no such state.
// Skate 2: what standing asks for 82B67B30, the look 82B9C770, the place 82B9CC78 (counted down in 82BBC4A0); enter 82B74040, the arc
// 82B740F8, update 82B744A0, after the physics 82B74810, fill 82B748A0.
#include "skate2_offboard_air.hpp"

#include <limits>

namespace skate3::viewer::reference::skate2_jump {

using trajectory::LineQuery;
using Hit = std::optional<trajectory::SurfaceHit>;
struct Settings { // both against how much higher the place is than the ground he leaves
    PointGraph<8> body_height; // of the body over the place
    PointGraph<4> height;      // of the jump
};

class Landing {
public:
    V4 place{};
    bool blind{}; // there is no ground
    bool ready() const { return fresh_ > 0; }
    // `sideways`, `ahead`: OB_JumpX and OB_JumpZ.
    void ask(const Frame& effective, float sideways, float ahead, const LineQuery& line) { // 82B67B30
        const V4 wish = sub(scale(effective[2], ahead), scale(effective[0], sideways));
        const float far_away = length(wish);
        if (far_away > 0.1f) look(effective[3], normalize(wish), std::max(far_away, 0.75f), line);
        else look(effective[3], effective[2], 0.75f, line);
    }
    void look(const V4& ground, const V4& way, float distance, const LineQuery& line) { // 82B9C770
        const auto up = [](const V4& v, float height) { return add(v, {0.f, height, 0.f, 0.f}); };
        const V4 reach = scale(way, 2.f);
        const auto ahead = [&](const V4& from) { return line(from, add(from, reach), kRadius); };
        const V4 low = up(ground, 0.835f), high = up(ground, 1.165f);
        fresh_ = 0;
        ground_ = ground;
        way_ = way;
        distance_ = distance;
        ledges_ = {ahead(low), ahead(up(low, -0.33f))};
        walls_ = {ahead(high), line(up(high, 0.33f), up(add(high, reach), 0.33f), kRadius)};
        const V4 under = up(add(ground, reach), -kRadius);
        edge_ = line(sub(under, reach), under, kRadius);
        const V4 top = up(madd(way, distance, high), 1.165f), bottom = up(top, -6.f), back = scale(way, -0.33f);
        floors_ = {line(top, bottom, kRadius), line(add(top, back), add(bottom, back), kRadius)};
        looks_ = true;
    }
    // At the start of a tick: what was looked for in the last one is known now.
    void tick() {
        fresh_ = std::max(fresh_ - 1, 0);
        if (looks_) choose();
    }

private:
    static constexpr float kRadius = 0.165f;
    struct Span { // where along the way he may come down
        float low{}, high{};
        void avoid(float from, float to) {
            if (low > from && low < to) low = to;
            if (high > from && high < to) high = from;
        }
        float nearest(float wish) const { return std::min(std::max(low, wish), high); }
    };
    struct Floor { bool found{}, steep{}; float height{}; };
    Floor floor(const Hit& hit) const {
        if (!hit) return {};
        if (!(hit->normal[1] > 0.71f)) return {true, true, 0.f};
        return {true, false, hit->position[1] - ground_[1]};
    }
    void choose() { // 82B9CC78
        const auto along = [&](const Hit& hit) { return dot3(way_, sub(hit->position, ground_)); };
        const Floor first = floor(floors_[0]), second = floor(floors_[1]);
        const float nearer = distance_ - 0.33f;
        Span front{distance_ - kRadius, distance_ + kRadius}, back{nearer - kRadius, nearer + kRadius};
        for (const Hit& ledge : ledges_)
            if (ledge)
                for (Span* span : {&front, &back}) span->avoid(along(ledge) - 0.3f, along(ledge) + 0.1f);
        if (walls_[0] || walls_[1]) {
            float wall = std::numeric_limits<float>::max();
            for (const Hit& hit : walls_)
                if (hit) wall = std::min(wall, along(hit) - 0.3f);
            for (Span* span : {&front, &back}) span->high = std::min(span->high, wall - 0.3f);
        }
        if (edge_) {
            const float edge = along(edge_);
            if (first.height < -0.1f) front.avoid(edge - 0.1f, edge + 0.3f);
            if (second.height < -0.1f) back.avoid(edge - 0.1f, edge + 0.3f);
        }
        const bool far_one = front.low < front.high && !first.steep;
        const bool near_one = back.low < back.high && !second.steep && (!far_one || (!first.found && second.found));
        const float distance = near_one ? back.nearest(nearer) : far_one ? front.nearest(distance_) : 0.f;
        blind = near_one ? !second.found : far_one && !first.found;
        place = add(madd(way_, distance, ground_), {0.f, near_one ? second.height : far_one ? first.height : 0.f, 0.f, 0.f});
        looks_ = false;
        fresh_ = 30;
    }
    V4 ground_{}, way_{};
    float distance_{};
    std::array<Hit, 2> ledges_, walls_, floors_; // floors: at the distance asked for and 0.33 m nearer
    Hit edge_;
    bool looks_{};
    int fresh_{}; // ticks the place is good for
};

struct Input {
    Frame effective = kIdentity; // the root before this tick
    V4 velocity{};               // of his body
    V4 deck{};                   // where the board is
    float sideways{}, ahead{};   // OB_JumpX, OB_JumpZ
    float height{};              // the feet's over the ground, negative in it
};
struct Jump {
    trajectory::Trajectory arc;
    float whole{}, time{}, left{}; // seconds
    float body_height{};           // over the place when he lands
    float steers{};                // how hard the deck may steer him on to it, 0: he does not look for it
    bool blind{}, landed{};
    V4 body{};                     // where the middle of his body goes this tick

    // `from`: the middle of his body, as the clip has it.
    void enter(const Settings& s, const Landing& found, const V4& ground, const V4& from) {
        *this = Jump{};
        blind = found.blind;
        const float higher = found.place[1] - ground[1];
        body_height = s.body_height.evaluate(higher);
        const V4 to = add(found.place, {0.f, body_height, 0.f, 0.f});
        const float up = skate2_air::ops::square_root(s.height.evaluate(higher) * 19.6f);
        const float over = std::fma(up, up, (to[1] - from[1]) * -19.6f);
        whole = left = std::max(-0.10204081f * (-up - skate2_air::ops::square_root(std::max(over, 0.f))), 0.f);
        const V4 gravity = offboard::landing_deck::GRAVITY;
        arc = {from, sub(scale(sub(to, from), 1.f / whole), scale(scale(gravity, 0.5f), whole)), gravity, -1.f};
    }
    void update(const Input& in) {
        time += skate2_air::kStep;
        left = whole - time;
        if (in.height < 0.f && in.velocity[1] < 0.f) left = 0.f;
        landed = !(left > 0.f);
        body = arc.position_at(time);
        // He looks for the deck unless the stick and his way both lead away from it.
        const V4 wish = sub(scale(in.effective[2], in.ahead), scale(in.effective[0], in.sideways));
        const V4 board = normalize_safe(sub(in.deck, in.effective[3]), {});
        const V4 way = normalize_safe({arc.velocity[0], 0.f, arc.velocity[2], 0.f}, {});
        const bool looks = bits(0x37800000u) > dot3(wish, wish) || dot3(board, wish) >= 0.f || dot3(board, way) >= 0.f;
        steers = !looks ? 0.f : time < 0.06f ? 1.75f : 0.5f;
    }
    V4 velocity() const { return arc.velocity_at(time); }
    bool misses(bool mounting) const { return blind && left < 0.08f && !mounting; } // reason 26
};

} // namespace skate3::viewer::reference::skate2_jump
