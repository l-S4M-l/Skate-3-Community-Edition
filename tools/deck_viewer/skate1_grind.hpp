#pragma once
// How Skate 1 finds and picks a rail (research/SKATE1_PHYSICS.md, "Finding a grind"). Same inputs and results as Skate 3's functions
// of the same name in grind_core.*; a caller of the Skate 1 set takes these instead.
//   contacts               82641400 deck, 82641650 trucks, 826419F8 nose and tail: the first edge that is hit counts, not the nearest
//   trajectory_box_filter  82640E90, consider_grind_primitive 82696B28, best_grind 82696910, admitted_displacement 82696E80
#include "grind_core.hpp"

namespace skate3::viewer::skate1 {
namespace grind = skate3::viewer::reference::grind;
using grind::V;

// Code constants: how deep the edge may sit in the deck, squared (Skate 3: 0.0036 for both).
inline constexpr float kBoardslideDepthSquared = 0.0579999983f * 0.0579999983f; // 8211D93C
inline constexpr float kTipslideDepthSquared = 0.0500000007f * 0.0500000007f;   // 8269B978

// Skate 3's tests on one edge at a time, in the order the query gave them. Flag word 0: Skate 1 does not look whether the board lies on its back.
inline std::optional<grind::TruckContact> deck_contact(const grind::Frame4& board, float above, float below, float deck_center_to_truck,
                                                       const std::vector<grind::Primitive>& edges) {
    for (std::size_t i = 0; i < edges.size(); ++i)
        if (const auto hit = grind::deck_contact(board, 0, above, below, deck_center_to_truck, {edges[i]})) return grind::TruckContact{hit->position, i};
    return std::nullopt;
}
inline std::array<std::optional<grind::TruckContact>, 2> truck_contacts(const grind::Frame4& board, float truck_to_wheel, float deck_center_to_truck,
                                                                        const std::vector<grind::Primitive>& edges) {
    std::array<std::optional<grind::TruckContact>, 2> out{};
    for (std::size_t i = 0; i < edges.size() && !(out[0] && out[1]); ++i) {
        const auto hits = grind::truck_contacts(board, 0, truck_to_wheel, deck_center_to_truck, {edges[i]});
        for (std::size_t truck = 0; truck < 2; ++truck)
            if (hits[truck] && !out[truck]) out[truck] = grind::TruckContact{hits[truck]->position, i};
    }
    return out;
}
inline std::array<std::optional<grind::TruckContact>, 2> tip_contacts(const grind::Frame4& board, std::uint32_t state, std::uint32_t flags_2468,
                                                                      float truck_distance, const std::vector<grind::Primitive>& edges) {
    for (std::size_t i = 0; i < edges.size(); ++i) {
        auto hits = grind::tip_contacts(board, 0, state, flags_2468, truck_distance, {edges[i]});
        if (!hits[0] && !hits[1]) continue;
        for (auto& hit : hits)
            if (hit) hit->primitive = i;
        return hits; // both ends of the first edge that touches one
    }
    return {};
}

// Of parallel edges up to 0.6 m apart (Skate 3: 0.1 m, and by height) only the one nearer the take-off stays.
inline std::vector<std::size_t> trajectory_box_filter(const std::vector<std::size_t>& indices, const std::vector<grind::Primitive>& primitives, const V& takeoff) {
    using namespace grind::math;
    constexpr float kParallel = 9.99999975e-05f, kNearest = 9.99999975e-05f, kFarthest = 0.360000014f; // 8215A238, 82191450
    std::vector<V> directions;
    for (const std::size_t i : indices) {
        const V d = sub(primitives[i].end, primitives[i].start);
        directions.push_back(scale(d, t_inverse_length(dot3(d, d))));
    }
    const auto across = [](const V& v, const V& direction) { return sub(v, scale(direction, dot3(direction, v))); };
    std::vector<std::size_t> kept;
    for (std::size_t i = 0; i < indices.size(); ++i) {
        const auto& a = primitives[indices[i]];
        const V middle = scale(add(a.start, a.end), 0.5f);
        bool keep = true;
        for (std::size_t j = 0; j < indices.size(); ++j) {
            const V crossed = cross(directions[i], directions[j]);
            if (i == j || !(dot3(crossed, crossed) < kParallel)) continue;
            const auto& b = primitives[indices[j]];
            const V apart = across(sub(b.start, a.start), directions[j]);
            const float square = dot3(apart, apart);
            if (!(square > kNearest && square < kFarthest)) continue;
            const V from = sub(b.start, middle);
            if (!(dot3(from, sub(b.end, middle)) < 0.f)) continue; // the other edge does not run past the middle of this one
            const V here = sub(middle, takeoff), there = sub(add(middle, across(from, directions[j])), takeoff);
            if (dot3(here, here) > dot3(there, there)) keep = false;
        }
        if (keep) kept.push_back(indices[i]);
    }
    return kept;
}

// Where the path passes the edge. A path that passes the end by up to a tenth of the edge's own length still counts (Skate 3: 0.1 m).
inline std::optional<grind::GrindTrajectoryCandidate> consider_grind_primitive(const reference::trajectory::Prediction& prediction, const grind::Primitive& edge,
                                                                               std::size_t primitive, float padding) {
    using namespace grind::math;
    const V delta = sub(edge.end, edge.start);
    const V unscaled = cross(delta, cross(V{0.f, 1.f, 0.f, 0.f}, delta));
    const V normal = scale(unscaled, t_inverse_length(dot3(unscaled, unscaled)));
    const V offset = madd(normal, prediction.request.radius, scale(normal, padding));
    const auto& path = prediction.request.trajectory;
    const auto time = grind::descending_plane_time(path, add(edge.start, offset), normal);
    if (!time) return std::nullopt;
    const V trajectory_point = sub(path.position_at(*time), offset);
    const V direction = t_normalize(delta);
    const V difference = sub(trajectory_point, edge.start);
    const V point = madd(direction, dot3(direction, difference), edge.start);
    const V extension = scale(delta, 0.1f);
    if (!(dot3(sub(point, sub(edge.start, extension)), sub(point, add(edge.end, extension))) < 0.f)) return std::nullopt;
    grind::GrindTrajectoryCandidate c;
    c.point = point;
    c.trajectory_point = trajectory_point;
    c.direction = direction;
    c.approach = t_normalize(sub(path.velocity, scale(normal, dot3(normal, path.velocity))));
    c.distance = t_length(cross(difference, direction));
    c.time = *time;
    c.frame = static_cast<std::int32_t>(*time * 59.9999962f); // 82690D78
    c.primitive = primitive;
    return c;
}

// The one edge Skate 1 helps towards: of those within the lock distance the one the path runs along most, else the nearest. When that one is
// refused afterwards there is no second try (Skate 3 goes on to the next).
inline std::optional<grind::GrindTrajectoryCandidate> best_grind(const std::vector<grind::GrindTrajectoryCandidate>& candidates, float lock_distance) {
    const grind::GrindTrajectoryCandidate* chosen = nullptr;
    float nearest = 1000.f, straightest = -1.f;
    for (const auto& c : candidates) {
        const float along = std::fabs(grind::math::dot3(c.approach, c.direction));
        if (c.distance < lock_distance && along > straightest) {
            nearest = -1.f;
            straightest = along;
        } else if (c.distance < nearest) {
            nearest = c.distance;
        } else {
            continue;
        }
        chosen = &c;
    }
    return chosen ? std::optional(*chosen) : std::nullopt;
}

// How far the path is moved to meet the edge, or nothing when it may not be. `lock_to_tip`: physics_trajectory.GrindLockToTipDist of Skate 1's
// records. Not there: Skate 3's refusals of a rail far below the landing, a steep one and an "Impossible" one, and its 0.1 m least lock.
inline std::optional<V> admitted_displacement(const reference::trajectory::Prediction& prediction, const grind::GrindTrajectoryCandidate& candidate,
                                              const grind::Primitive& edge, const V& reference_velocity, const V& body_position,
                                              const grind::GrindSurfaceEvidence& surface, const grind::GrindAssistLimits& limits, float lock_to_tip) {
    using namespace grind::math;
    const bool ledge = surface.kind == 2;
    const V direction = t_normalize(sub(edge.end, edge.start));
    V into = sub(reference_velocity, scale(direction, dot3(direction, reference_velocity)));
    if (std::fabs(into[1] * (1.f - std::fabs(direction[1]))) > limits.max_downward_speed) return std::nullopt;
    into[1] = 0.f;
    if (dot3(into, into) > (ledge ? limits.max_speed_squared_ledge : limits.max_speed_squared_rail)) return std::nullopt;
    float lock = limits.lock_distance, reach = lock_to_tip + lock;
    if (ledge) {
        const bool high_side = dot3(sub(candidate.trajectory_point, candidate.point), surface.side) > 0.f;
        const bool body_high_side = dot3(sub(body_position, edge.start), surface.side) > 0.f;
        lock *= limits.ledge_scalars[(high_side ? 0 : 2) + (body_high_side ? 0 : 1)];
        reach = high_side ? lock : lock_to_tip + lock;
    }
    if (candidate.distance >= reach) return std::nullopt;
    const V miss = sub(candidate.trajectory_point, edge.start);
    V correction = scale(sub(miss, scale(candidate.direction, dot3(candidate.direction, miss))), -1.f);
    const float distance = t_length(correction);
    if (distance >= lock) {
        const float half_deck = std::fma(limits.deck_dimensions[1], 0.5f, limits.deck_dimensions[0] * 0.5f);
        correction = scale(correction, std::fma(-limits.tip_scalar, half_deck, distance) / distance);
    }
    const V original = prediction.request.trajectory.velocity;
    const V adjusted = madd(correction, reciprocal(candidate.time), original);
    const float turn = dot3(original, original) * dot3(adjusted, adjusted) > 9.99999975e-05f ? t_angle_between(original, adjusted) : 0.f;
    if (turn > limits.maximum_adjust_angle * 0.0174532924f) return std::nullopt;
    return correction;
}

} // namespace skate3::viewer::skate1
