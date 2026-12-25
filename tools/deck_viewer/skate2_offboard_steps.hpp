#pragma once
// Where a foot of Skate 2's walk comes down (StepSelector): the paths a foot could take, the best ground under the
// first one that lands on some, and the edges near it. Skate 3 has no step search.
// Skate 2: ground under a hit 8264B0C8..8264C398, one path 8264C468, its retries 8264C8E0, the search 8264CB78,
// ground against edges 82B587B8, the answer 82B58410. Read with Wispp's Skate 2 port (step_selector_geometry,
// walking_step_query / _selection / _results, walking_trajectory_distance); constants and rules are the game's code.
// The game searches for one step at a time, so its list of steps (chained inputs, flag 8) is not here.
#include "air_trajectory.hpp"
#include "skeleton_root.hpp"

#include <algorithm>
#include <limits>

namespace skate3::viewer::reference::skate2_walk {

using trajectory::QueryResult;
using trajectory::Trajectory;

struct StepInput {
    V4 foot{};          // 0: the foot the step starts from
    V4 body{};          // 16: from it to the body
    V4 reach{};         // 32: `timed`: the body's speed; else the way to the next foot
    V4 end_speed{};     // 48
    float height{};     // 64: `timed`: seconds in the air; else metres to the top of the path
    float spread{};     // 68: radians to look aside when nothing is ahead
    float turn{};       // 72
    float highest{};    // 76: no step above this
    bool timed{};       // flag 2
    bool search{};      // flag 4: look further when the first path finds no step
    bool sprinting{};   // flag 16
};
struct StepResult {
    V4 contact{};       // where the path ends
    V4 position{};
    V4 normal{};
    std::uint32_t surface{};
    bool valid{};
};
struct GroundTriangle { std::array<V4, 3> vertices{}; std::uint32_t surface{}; };
struct GroundPoint { V4 position{}, normal{}; std::uint32_t surface{}; };
struct StepWorld {
    std::function<QueryResult(const Trajectory&, float radius)> path;
    std::function<std::vector<GroundTriangle>(const V4& low, const V4& high)> triangles; // the first 64
    std::function<std::vector<std::array<V4, 2>>(const V4& low, const V4& high)> edges;  // the first 40
};
struct StepCandidate { Trajectory path{}; QueryResult hit = QueryResult::miss(); GroundPoint step{}; bool tried{}, valid{}; };

inline constexpr float kStepGravity = -9.81f, kStepRadius = 0.08f, kStepReach = 0.2f, kEdgeGap = 0.1f;
inline constexpr float kFlatEnough = 0.8f, kLongestFall = 2.f;

inline V4 flat(V4 v) { v[1] = 0.f; return v; }
inline V4 minus(const V4& v) { return {-v[0], -v[1], -v[2], 0.f}; }

// ---- the ground under a hit (8264B0C8 setup, 8264B438 answer) ----
class StepGround {
public:
    StepGround(const V4& hit, const V4& hit_normal, float highest) : hit_(hit), hit_normal_(hit_normal), highest_(highest) {
        points_.push_back({{hit, kUp, 0}, {}});
    }
    void add(const GroundTriangle& triangle) { // 8264B2C8
        const auto& v = triangle.vertices;
        const Face face{v, normalize(cross(sub(v[1], v[0]), sub(v[2], v[0]))), triangle.surface};
        if (good_.size() + bad_.size() >= 64) return;
        if (face.normal[1] >= kFlatEnough) good_.push_back(face);
        else if (face.normal[1] > -0.01f) bad_.push_back(face);
    }
    std::optional<GroundPoint> best() {
        if (good_.empty()) return {};
        for (const Face& face : bad_) move_away(face);
        drop_to_ground();
        if (hit_normal_[1] < 0.7f) { // 8264B720: nothing behind and under the wall that was hit
            const V4 out = flat(hit_normal_);
            std::erase_if(points_, [&](const Point& p) {
                return p.ground.position[1] < hit_[1] - 0.05f && dot3(out, flat(sub(p.ground.position, hit_))) < 0.f;
            });
        }
        for (const Face& face : bad_) // 8264B628
            std::erase_if(points_, [&](const Point& p) { return touches(p.ground.position, face, kStepRadius); });
        std::optional<GroundPoint> best;
        for (const Point& p : points_)
            if (p.ground.position[1] > (best ? best->position[1] : std::numeric_limits<float>::lowest()) && highest_ > p.ground.position[1]) best = p.ground;
        return best;
    }

private:
    struct Face { std::array<V4, 3> v; V4 normal; std::uint32_t surface; };
    struct Point { GroundPoint ground; V4 moved{}; };

    static bool inside(const V4& p, const std::array<V4, 3>& v) { // 8264C398, seen from above
        std::array<float, 3> side;
        for (int i = 0; i < 3; ++i) {
            const V4 &a = v[i], &b = v[(i + 1) % 3];
            side[i] = (b[2] - a[2]) * (p[0] - a[0]) - (b[0] - a[0]) * (p[2] - a[2]);
        }
        const auto [low, high] = std::minmax({side[0], side[1], side[2]});
        return low * high >= 0.f;
    }
    static float distance(V4 p, V4 a, V4 b) { // 8264C1C0: to an edge, seen from above
        p = flat(p); a = flat(a); b = flat(b);
        const V4 along = normalize_safe(sub(b, a), {}), from_a = sub(p, a);
        const V4 on = madd(along, dot3(from_a, along), a);
        if (dot3(sub(on, a), sub(on, b)) > 0.f) return length(dot3(sub(p, b), sub(p, b)) > dot3(from_a, from_a) ? from_a : sub(p, b));
        return length(sub(on, p));
    }
    static bool touches(const V4& p, const Face& face, float radius) { // 8264C0C8
        for (int i = 0; i < 3; ++i)
            if (!(distance(p, face.v[i], face.v[(i + 1) % 3]) > radius)) return true;
        return inside(p, face.v);
    }
    static std::optional<V4> edge_normal(const Face& face, int i) { // 8264BC10
        const V4 edge = flat(sub(face.v[(i + 1) % 3], face.v[i]));
        if (!(dot3(edge, edge) > 0.00001f)) return {};
        const V4 normal = normalize({-edge[2], 0.f, edge[0], 0.f});
        return dot3(normal, sub(face.v[i], face.v[(i + 2) % 3])) >= bits(0x37800000u) ? minus(normal) : normal;
    }
    std::optional<Point> beside(Point point, const Face& face, int edge, const V4& normal) const { // 8264BE38, 8264BFA0
        const V4 from = point.ground.position;
        float inside_by = dot3(sub(from, face.v[edge]), normal) - kStepRadius * 1.01f;
        if (0.3f > std::fabs(face.normal[1]) && dot3(face.normal, normal) > 0.f) inside_by -= kEdgeGap;
        if (0.f > inside_by) point.ground.position = sub(from, scale(normal, inside_by));
        const V4 off = sub(hit_, point.ground.position);
        constexpr float allowed = kStepReach - kStepRadius;
        if (!(allowed * allowed > dot3(off, off))) return {};
        const V4 moved = normalize_safe(sub(point.ground.position, from), {});
        if (!(dot3(moved, point.moved) >= -0.0001f)) return {};
        point.moved = moved;
        return point;
    }
    void move_away(const Face& face) { // 8264B540: a point too near a steep triangle becomes one beside each of its edges
        std::size_t at = 0;
        for (std::size_t left = points_.size(); left > 0; --left) {
            const Point point = points_[at];
            bool replaced = false;
            if (touches(point.ground.position, face, kStepRadius + kEdgeGap))
                for (int edge = 0; edge < 3; ++edge)
                    if (const auto normal = edge_normal(face, edge))
                        if (const auto moved = beside(point, face, edge, *normal)) {
                            if (points_.size() < 8) points_.insert(points_.begin() + static_cast<std::ptrdiff_t>(at++), *moved);
                            replaced = true;
                        }
            if (replaced) points_.erase(points_.begin() + static_cast<std::ptrdiff_t>(at));
            else ++at;
        }
    }
    void drop_to_ground() { // 8264B8A0, 8264BAE8
        std::erase_if(points_, [&](Point& p) {
            GroundPoint best{{0.f, -1000000.f, 0.f, 0.f}, kUp, 0};
            bool found = false;
            for (const Face& face : good_) {
                V4 on = p.ground.position;
                if (!inside(on, face.v)) continue;
                found = true;
                const V4 &n = face.normal, &v = face.v[0];
                if (std::fabs(n[1]) > bits(0x37800000u))
                    on[1] = v[1] - reciprocal2(n[1]) * std::fma(on[0] - v[0], n[0], (on[2] - v[2]) * n[2]);
                if (on[1] > best.position[1]) best = {on, n, face.surface};
            }
            if (found) p.ground = best;
            return !found;
        });
    }
    V4 hit_, hit_normal_;
    float highest_;
    std::vector<Face> good_, bad_;
    std::vector<Point> points_;
};

// ---- the paths (8264CB78) ----
// 8264C468: false is a path that hits nothing. A hit without a step keeps the step of an earlier hit.
inline bool try_path(const Trajectory& path, float highest, StepCandidate& out, bool& step_found, const StepWorld& world) {
    step_found = false;
    const QueryResult hit = world.path(path, 0.05f);
    if (!hit.valid()) return false;
    out.path = path;
    out.hit = hit;
    const V4 &p = hit.contact_position;
    const auto triangles = world.triangles({p[0] - kStepReach, p[1] - kStepReach, p[2] - kStepReach, 0.f}, {p[0] + kStepReach, p[1] + 1.f, p[2] + kStepReach, 0.f});
    StepGround ground(p, hit.contact_normal, highest);
    for (const GroundTriangle& t : triangles) ground.add(t);
    if (const auto step = ground.best()) {
        out.step = *step;
        out.valid = step_found = true;
    }
    return true;
}
// 8264C8E0: up to `count` paths, each ending `shorter` x its number nearer. Without a step the first hit is kept, with the last path.
inline bool try_paths(bool& step_found, int count, const V4& shorter, const V4& start, V4 end, float seconds, float highest, StepCandidate& out,
                      int number, const StepWorld& world) {
    step_found = false;
    out.tried = true;
    std::optional<QueryResult> first;
    for (int i = 0; i < count && !step_found; ++i) {
        const V4 fall{0.f, kStepGravity, 0.f, 0.f};
        const Trajectory path{start, sub(scale(sub(end, start), reciprocal2(seconds)), scale(scale(fall, 0.5f), seconds)), fall, seconds};
        if (try_path(path, highest, out, step_found, world) && !first) first = out.hit;
        end = madd(shorter, static_cast<float>(i + 1 + number), end);
    }
    if (!step_found && first) out.hit = *first;
    return first.has_value();
}
inline float seconds_over(const V4& start, const V4& end, float top) { // 8264C7C0: up to `top` over the start and down to the end
    const float rise = end[1] - start[1];
    if (rise > top) top = rise;
    const auto root = [](float v) { return v == 0.f ? 0.f : v * inverse_length_squared(v, 2); };
    const float down = (top - rise) * 19.62f;
    return (root(top * 19.62f) + root(down >= 0.f ? down : 0.f)) * bits(0x3DD0C43Du); // 1 / 9.81
}
inline V4 in_basis(const V4& x, const V4& y, const V4& z, const V4& v) { return madd(z, v[2], madd(y, v[1], scale(x, v[0]))); }
inline V4 turned(const V4& v, float angle) {
    const auto [sine, cosine] = sin_cos(angle);
    return in_basis({cosine, 0.f, -sine, 0.f}, kUp, {sine, 0.f, cosine, 0.f}, v);
}
// Straight ahead, down over an edge, shorter, and to both sides. A candidate that hits nothing keeps the path it had in the search before.
using StepCandidates = std::array<StepCandidate, 4>;
inline void search_steps(const StepInput& input, StepCandidates& out, const StepWorld& world) {
    for (StepCandidate& c : out) c = {.path = c.path};
    const V4 start = add(input.foot, input.body);
    const auto fallen = [](const V4& from, const V4& speed, float seconds) {
        return madd({0.f, kStepGravity, 0.f, 0.f}, (seconds * seconds) * 0.5f, madd(speed, seconds, from));
    };
    const V4 ahead = input.timed ? fallen(start, input.reach, input.height) : add(start, input.reach);
    const float seconds = input.timed ? input.height : seconds_over(start, ahead, input.height);
    bool found = false;
    const bool hit = try_paths(found, 1, {}, start, ahead, seconds, input.highest, out[0], 0, world);
    if (found || !input.search) return;
    bool below = false;
    if (!hit) {
        try_paths(below, 1, {}, ahead, fallen(ahead, input.end_speed, kLongestFall), kLongestFall, input.highest, out[1], 0, world);
    }
    const V4 along = normalize_safe(sub(ahead, input.foot), {}), side = normalize_safe(cross(kUp, along), {});
    const V4 shorter = in_basis(side, cross(along, side), along, {0.f, -0.1f, -0.035f, 0.f});
    const int count = input.sprinting ? 3 : 5;
    const V4 end = add(ahead, shorter);
    try_paths(found, count - 1, shorter, start, end, seconds, input.highest, out[0], 1, world);
    if (!found && !below) {
        const V4 way = turned(sub(sub(end, start), shorter), input.turn + input.spread);
        try_paths(found, count, shorter, start, add(start, way), seconds, input.highest, out[2], 0, world);
        if (!found) try_paths(found, count, shorter, start, add(start, turned(way, input.spread * -2.f)), seconds, input.highest, out[3], 0, world);
    } else if (found && below) {
        const V4 aim = sub(end, shorter), a = sub(out[1].step.position, aim), b = sub(out[0].step.position, aim);
        out[dot3(b, b) > dot3(a, a) ? 0 : 1].valid = false;
    }
}

// ---- the ground against the edges near it (82B587B8) ----
inline V4 nearest_on(const V4& p, const V4& a, const V4& b) { // 82332710
    V4 along = sub(b, a);
    const float whole = length(along);
    if (whole > bits(0x37800000u)) along = scale(along, reciprocal2(whole));
    return madd(along, std::max(std::min(dot3(along, sub(p, a)), whole), 0.f), a);
}
inline V4 crossing(const Trajectory& path, const V4& a, const V4& b) { // 82BE7FB8: where the path passes the edge, seen from above
    const V4 side = normalize_safe(cross(path.velocity, kUp), {});
    const float da = dot3(sub(a, path.position), side), db = dot3(sub(b, path.position), side);
    if (!(0.f > da * db)) return std::fabs(db) > std::fabs(da) ? a : b;
    const float inverse = reciprocal2(std::fabs(da) + std::fabs(db));
    return madd(scale(a, std::fabs(db)), inverse, scale(scale(b, std::fabs(da)), inverse));
}
inline std::optional<V4> landing_on(const Trajectory& path, float height, const V4& a, const V4& b) { // 82BE7E78: where it comes down to `height`
    const float fall = 0.5f * path.acceleration[1], speed = path.velocity[1];
    const float left = speed * speed - (4.f * fall) * (path.position[1] - height);
    if (0.f > left) return {};
    const float inverse = reciprocal2(2.f * fall), root = left * inverse_length_squared(left, 2);
    const float time = left > 0.f ? std::max(inverse * (-speed + root), inverse * (-speed - root)) : inverse * -speed;
    if (!(left > 0.f) && !(time > 0.f)) return {};
    return nearest_on(path.position_at(time), a, b);
}
// Takes the ground of the candidate, or an edge that climbs better. False: neither is there.
inline bool pick_step(const StepInput& input, const StepCandidate& candidate, StepResult& out, const StepWorld& world) {
    constexpr float lowest = std::numeric_limits<float>::lowest(), none = std::numeric_limits<float>::max();
    out.valid = false;
    const V4 goal = add(add(input.foot, input.body), input.reach), way = flat(sub(goal, input.foot));
    const float range = length(way) * 1.1f;
    const V4 ahead = normalize_safe(way, {});
    float wall_top = lowest, wall_distance = none; // what stands in the way
    if (candidate.hit.valid()) {
        wall_top = candidate.hit.contact_position[1];
        wall_distance = length(flat(sub(candidate.hit.contact_position, input.foot)));
    }
    float ground = lowest;
    if (candidate.valid) {
        out = {out.contact, candidate.step.position, candidate.step.normal, candidate.step.surface, true};
        ground = candidate.step.position[1] + 0.05f;
    }
    const float steep = ((input.height + input.body[1]) / range) * 0.5f;
    float best_slope = lowest, best_distance = lowest;
    bool best_is_strong = false, wall_moved = false;
    int best = -1;
    const auto edges = world.edges({goal[0] - 2.f, goal[1] - 2.f, goal[2] - 2.f, 0.f}, {goal[0] + 2.f, goal[1] + 2.f, goal[2] + 2.f, 0.f});
    std::vector<std::optional<V4>> spare(edges.size());
    const auto publish = [&](const V4& at, const std::array<V4, 2>& edge) {
        const V4 along = sub(edge[1], edge[0]);
        out = {at, at, normalize_safe(cross(cross(along, kUp), along), {}), 0, true};
    };
    const auto clear = [&](const V4& p, float distance) { return !(p[1] < wall_top) || distance < wall_distance; };
    for (std::size_t i = 0; i < edges.size(); ++i) {
        const auto& [a, b] = edges[i];
        const V4 along = normalize_safe(sub(b, a), {});
        if (!(std::fabs(along[1]) < 0.8f)) continue;
        const V4 level = normalize_safe(flat(along), {});
        V4 point = crossing(candidate.path, a, b), seen = point;
        float distance = 0.f;
        bool chosen = false, spared = false, at_goal = false;
        const auto consider = [&](const V4& p, bool last) {
            const V4 off = sub(p, input.foot);
            distance = length(flat(off));
            if (!(p[1] < input.highest) || !(distance > 0.05f) || !clear(p, distance)) return false;
            const bool aligned = std::fabs(dot3(level, ahead)) > 0.98f || p[1] - input.foot[1] > 0.15f;
            const float slope = off[1] / distance;
            const bool nearer = dot3(ahead, normalize_safe(flat(off), {})) > 0.98f && slope > best_slope && distance < range;
            const bool above = ground < p[1], far = distance > range * 0.7f;
            const bool strong = nearer && slope > steep && aligned && above;
            const bool weak = !best_is_strong && above && nearer && far && !input.sprinting;
            spared = nearer && aligned && above && far && (strong || weak || !last);
            if (!strong && !weak) return false;
            best_slope = slope;
            best_is_strong |= strong;
            return true;
        };
        if (consider(point, false)) {
            chosen = true;
            at_goal = length(sub(point, goal)) < 0.15f;
        }
        if (!at_goal)
            if (const auto down = landing_on(candidate.path, goal[1], a, b)) {
                seen = *down;
                if (consider(*down, true)) {
                    chosen = true;
                    point = *down;
                }
            }
        if (spared) spare[i] = point;
        if (chosen) {
            publish(point, edges[i]);
            best_distance = distance;
            if (best >= 0) spare[static_cast<std::size_t>(best)].reset();
            best = static_cast<int>(i);
        } else if (seen[1] > wall_top && distance < wall_distance) {
            wall_top = seen[1];
            wall_distance = distance;
            if (seen[1] > out.position[1] && distance > best_distance) {
                wall_moved = true;
                if (best >= 0) spare[static_cast<std::size_t>(best)].reset();
            }
        }
    }
    if (wall_moved)
        for (std::size_t i = 0; i < edges.size(); ++i) {
            if (!spare[i]) continue;
            const V4 off = sub(*spare[i], input.foot);
            const float distance = length(flat(off));
            if (clear(*spare[i], distance) && off[1] / distance > best_slope) {
                best_slope = off[1] / distance;
                publish(*spare[i], edges[i]);
            }
        }
    if (out.valid) out.position[1] += 0.015f; // the shoe
    return out.valid;
}

// ---- the answer (82B58410) ----
// `out` is the last answer: with a hit but no step, and no long drop, only its contact changes.
inline void find_step(const StepInput& input, StepCandidates& candidates, StepResult& out, const StepWorld& world) {
    out.valid = false;
    search_steps(input, candidates, world);
    for (const StepCandidate& c : candidates)
        if (c.tried && pick_step(input, c, out, world)) return;
    const V4 start = add(input.foot, input.body);
    bool hit = false;
    for (const StepCandidate& c : candidates) {
        if (!c.hit.valid()) continue;
        hit = true;
        out.contact = c.hit.contact_position;
        if (start[1] - out.contact[1] > kLongestFall) { // a jump down to the death
            out.position = out.contact;
            out.normal = kUp;
            out.valid = true;
            return;
        }
    }
    if (hit) return;
    const V4 end = madd({0.f, -4.9f, 0.f, 0.f}, kLongestFall * kLongestFall, madd(input.end_speed, kLongestFall, add(start, input.reach)));
    out = {end, end, kUp, 0, true};
}

} // namespace skate3::viewer::reference::skate2_walk
