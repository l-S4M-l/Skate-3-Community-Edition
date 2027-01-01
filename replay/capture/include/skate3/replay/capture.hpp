// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== replay ==== THE CAPTURE: the recording of the presentation, one sample per sim tick (research/REPLAY_EDITOR.md). Its own
// piece: the Replay Editor plays it (replay/editor), the career's highlight reels show it (main.cpp reel_sample), the living world
// rides along in it (main.cpp LivingWorldReplay). No editor or movie code here. (Online play does not use it: the frames players
// send each other are the Skate 2 Rust port's replay frames, online/include/skate3/online/frames.hpp, built in online_play.hpp.)
// TU3 DataSysMan (0x82726170) keeps 5400 frames, one per 60 Hz sim tick, of every presentation system; each rendered frame
// (GameModule::Render 0x826D7E20) the time controller gives a frame and a blend delta and every system restores frames
// N-1 / N blended by it (camera: CameraFrame::Lerp 0x828E0FD8, skater: UpdateSkater 0x8278D5A0 / joints 0x8278C9E8; quaternions
// nlerp above cos 5 degrees, slerp below, a joint's always nlerp; positions lerp; a hard-cut / teleport frame is not blended). The
// joints are blended each on its parent and the skeleton composed after that (blend_pose).
// HOST: the port records the completed simulation tick (board bodies, skater joint palette, gameplay camera, the hips) on
// the simulation clock, one sample per sim tick (Drifty, codex/mods-2026-11-22: playback interpolates those tick poses); particles and audio are not recorded. The living-world actors
// (pedestrians, traffic, AI skaters; TU3's LivingWorldPresentation records them too) are recorded as they are drawn: every
// shown extra actor's joint poses, packed (a quaternion of int16s, the translation and scale: ActorPose), and the
// actor look slots (colours, fade), and the editor draws them back over the held world (record_actors / apply_actors).
// Community Edition: the living-world population also rides along as an opaque extra record per frame (Extra: the deck
// viewer's pedestrians and vehicles, LivingWorldPresentation::DoSimSubmit 827BF090 / research/LIVING_WORLD_REPLAY.md); the
// editor draws it after the recorded actors, so pedestrians and traffic are blended between the two frames around the
// playhead and drawn at LOD 0 with the replay camera's distance fade, and every other actor is shown as it was recorded.
#include "skate3/replay/take.hpp"
#include "skate3/render/camera.hpp"
#include "skate3/render/snapshot.hpp"
#include "skate3/viewer/debug_viewer.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace skate3::replay {

// Another presentation system's record for one frame (the host defines what it holds).
struct Extra { virtual ~Extra() = default; };
using ExtraPtr = std::shared_ptr<const Extra>;

// ==== living world in replays ==== one shown extra actor of a sample: its joint poses, each a rotation (unit quaternion x
// 32767), the translation in millimetres from the actor's origin (its first pose's translation) and a scale per axis x 8192
// (the feet carry ~1 % of non-uniform scale), all 16-bit (20 bytes instead of a 64-byte matrix). An actor with a pose that is
// not a rotation x per-axis scale, or reaches past 32 m from its origin, keeps its matrices in `raw`.
struct ActorPose {
    struct Joint { std::array<std::int16_t, 4> q{}; std::array<std::int16_t, 3> t{}; std::array<std::uint16_t, 3> s{8192, 8192, 8192}; };
    std::uint32_t instance = 0;
    std::array<float, 3> origin{};
    std::vector<Joint> joints;
    std::vector<render::Mat4> raw;
    std::size_t count() const { return raw.empty() ? joints.size() : raw.size(); }
};
struct Actors {
    bool recorded = false;                   // the viewer had extra actors when this sample was taken
    std::vector<ActorPose> shown;      // by instance, ascending
    std::vector<std::array<float, 12>> looks; // viewer::DebugViewer::extra_actor_looks
};

// ==== skater tags ==== a frame's tags as a demo's "tags" note keeps them: "<whom>:<line>,..." ("-": none).
inline std::string tags_text(const viewer::SkaterTags& tags) {
    std::string out;
    for (const auto& [whom, line] : tags) out += (out.empty() ? "" : ",") + std::to_string(whom) + ':' + std::to_string(line);
    return out.empty() ? "-" : out;
}
inline viewer::SkaterTags tags_from_text(const std::string& text) {
    viewer::SkaterTags out;
    std::istringstream list(text);
    for (std::uint32_t whom = 0, line = 0; list >> whom && list.get() == ':' && list >> line; list.get()) out.emplace_back(whom, line);
    return out;
}

struct Sample {
    double time = 0.0;  // the recording clock (s): the simulation tick's time, tick * step, plus the recording's offset
    bool cut = false;   // reset / teleport this frame: not blended from the previous sample (wasTeleported)
    render::TransformSnapshot snapshot;
    std::vector<render::Mat4> joints;
    std::optional<render::FreeFlyCamera> camera;
    Vec3 hips{};
    Actors actors;
    // The extra records: `extra` this frame's (sample(): the newer of the two around t), `extra_prev` the older one and
    // `extra_percent` the blend between them (1 = `extra` alone: a cut, the ends of the recording or one frame).
    ExtraPtr extra, extra_prev;
    float extra_percent = 1.f;
    std::uint64_t tick = 0; // HOST (Community Edition): the run's history tick this frame shows (Recorder::stamp), for a clip's track
    viewer::SkaterTags tags; // ==== skater tags ==== over whom this frame had one (stamp)
};

namespace math {
using Quat = std::array<float, 4>; // x y z w
inline Quat blend(Quat a, Quat b, float t, float slerp_under = 0.9961947f) { // CameraFrame::Lerp 0x828E0FD8: shortest path, nlerp when dot > 0.9961947, else slerp
    float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    if (d < 0.f) { for (auto& v : b) v = -v; d = -d; }
    Quat out{};
    if (d > slerp_under) {
        for (int i = 0; i < 4; ++i) out[static_cast<std::size_t>(i)] = a[static_cast<std::size_t>(i)] + (b[static_cast<std::size_t>(i)] - a[static_cast<std::size_t>(i)]) * t;
    } else {
        const float angle = std::acos(std::min(1.f, d)), s = std::sin(angle);
        const float wa = std::sin((1.f - t) * angle) / s, wb = std::sin(t * angle) / s;
        for (int i = 0; i < 4; ++i) out[static_cast<std::size_t>(i)] = a[static_cast<std::size_t>(i)] * wa + b[static_cast<std::size_t>(i)] * wb;
    }
    const float n = std::sqrt(out[0] * out[0] + out[1] * out[1] + out[2] * out[2] + out[3] * out[3]);
    if (n > 0.f) for (auto& v : out) v /= n;
    return out;
}
// Rotation part of a column-major Mat4 (columns 0..2, each `scale` long) -> quaternion.
inline Quat quat_of(const render::Mat4& m, float scale) {
    const float r00 = m[0] / scale, r10 = m[1] / scale, r20 = m[2] / scale, r01 = m[4] / scale, r11 = m[5] / scale, r21 = m[6] / scale,
                r02 = m[8] / scale, r12 = m[9] / scale, r22 = m[10] / scale;
    Quat q{};
    const float tr = r00 + r11 + r22;
    if (tr > 0.f) { const float s = std::sqrt(tr + 1.f) * 2.f; q = {(r21 - r12) / s, (r02 - r20) / s, (r10 - r01) / s, 0.25f * s}; }
    else if (r00 > r11 && r00 > r22) { const float s = std::sqrt(1.f + r00 - r11 - r22) * 2.f; q = {0.25f * s, (r01 + r10) / s, (r02 + r20) / s, (r21 - r12) / s}; }
    else if (r11 > r22) { const float s = std::sqrt(1.f + r11 - r00 - r22) * 2.f; q = {(r01 + r10) / s, 0.25f * s, (r12 + r21) / s, (r02 - r20) / s}; }
    else { const float s = std::sqrt(1.f + r22 - r00 - r11) * 2.f; q = {(r02 + r20) / s, (r12 + r21) / s, 0.25f * s, (r10 - r01) / s}; }
    return q;
}
// ==== living world in replays ==== a joint pose packed (ActorPose::Joint: rotation, translation from `origin`, a scale per
// axis) and back; nullopt when its axes are not at right angles within 1 % (the crowd's skin matrices carry ~0.3 % of shear from
// their blends, which the packing drops), a scale is 0 or past 7.9, or the translation is more than 32 m from the origin.
inline std::optional<ActorPose::Joint> pack_joint(const render::Mat4& m, const std::array<float, 3>& origin) {
    const float s[3]{std::sqrt(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]), std::sqrt(m[4] * m[4] + m[5] * m[5] + m[6] * m[6]),
                     std::sqrt(m[8] * m[8] + m[9] * m[9] + m[10] * m[10])};
    for (const float v : s) if (!(v > 1e-6f && v <= 7.9f)) return std::nullopt;
    render::Mat4 r = m; // the rotation: each axis at unit length
    for (std::size_t c = 0; c < 3; ++c) for (std::size_t k = 0; k < 3; ++k) r[4 * c + k] /= s[c];
    const float d01 = r[0] * r[4] + r[1] * r[5] + r[2] * r[6], d02 = r[0] * r[8] + r[1] * r[9] + r[2] * r[10], d12 = r[4] * r[8] + r[5] * r[9] + r[6] * r[10];
    if (std::abs(d01) > 1e-2f || std::abs(d02) > 1e-2f || std::abs(d12) > 1e-2f) return std::nullopt;
    ActorPose::Joint j;
    for (std::size_t k = 0; k < 3; ++k) {
        const float mm = (m[12 + k] - origin[k]) * 1000.f;
        if (!(std::abs(mm) <= 32767.f)) return std::nullopt;
        j.t[k] = static_cast<std::int16_t>(std::lround(mm));
        j.s[k] = static_cast<std::uint16_t>(std::lround(s[k] * 8192.f));
    }
    auto q = quat_of(r, 1.f);
    const float n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (q[3] < 0.f) for (auto& v : q) v = -v; // one sign per rotation (blends take the shorter way anyway)
    for (std::size_t k = 0; k < 4; ++k) j.q[k] = static_cast<std::int16_t>(std::lround(std::clamp(q[k] / n, -1.f, 1.f) * 32767.f));
    return j;
}
// A joint from its parts: unit quaternion (x y z w), scales per axis, translation.
inline render::Mat4 joint_matrix(const Quat& q, const std::array<float, 3>& s, const std::array<float, 3>& t) {
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    return {(1 - 2 * (y * y + z * z)) * s[0], (2 * (x * y + z * w)) * s[0], (2 * (x * z - y * w)) * s[0], 0.f,
            (2 * (x * y - z * w)) * s[1], (1 - 2 * (x * x + z * z)) * s[1], (2 * (y * z + x * w)) * s[1], 0.f,
            (2 * (x * z + y * w)) * s[2], (2 * (y * z - x * w)) * s[2], (1 - 2 * (x * x + y * y)) * s[2], 0.f,
            t[0], t[1], t[2], 1.f};
}
struct JointParts { Quat q{}; std::array<float, 3> s{}, t{}; };
inline JointParts joint_parts(const ActorPose::Joint& j, const std::array<float, 3>& origin) {
    JointParts p;
    float n = 0.f;
    for (std::size_t k = 0; k < 4; ++k) { p.q[k] = j.q[k] / 32767.f; n += p.q[k] * p.q[k]; }
    n = std::sqrt(n);
    if (n > 0.f) for (auto& v : p.q) v /= n;
    for (std::size_t k = 0; k < 3; ++k) { p.s[k] = j.s[k] / 8192.f; p.t[k] = origin[k] + j.t[k] / 1000.f; }
    return p;
}
inline render::Mat4 unpack_joint(const ActorPose::Joint& j, const std::array<float, 3>& origin) {
    const auto p = joint_parts(j, origin);
    return joint_matrix(p.q, p.s, p.t);
}
inline ActorPose pack_actor(std::uint32_t instance, const std::vector<render::Mat4>& poses) {
    ActorPose a;
    a.instance = instance;
    if (!poses.empty()) a.origin = {poses[0][12], poses[0][13], poses[0][14]};
    a.joints.reserve(poses.size());
    for (const auto& m : poses) {
        const auto j = pack_joint(m, a.origin);
        if (!j) { a.joints.clear(); a.raw = poses; break; }
        a.joints.push_back(*j);
    }
    return a;
}
inline std::vector<render::Mat4> unpack_actor(const ActorPose& a) {
    if (!a.raw.empty()) return a.raw;
    std::vector<render::Mat4> out(a.joints.size());
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = unpack_joint(a.joints[i], a.origin);
    return out;
}
// ---- two recorded poses blended ----
// A recorded joint pose is a SKIN matrix: the joint in the world x its inverse bind. Its translation column is where the model's
// origin would go, a metre and more from the joint, so blending that column carries a turning joint off its bone (user, 2026-12-31: a
// palm drawn at twice its length). TU3 blends each joint on its parent (0x8278CB00: the rotation always nlerped, the translation
// lerped) and composes the skeleton after that; blend_pose does the same from where the skin's bind puts each joint.
struct Rig {
    std::vector<std::int32_t> parents;    // per recorded joint, -1 a root
    std::vector<std::array<float, 3>> at; // where the bind puts it
};
struct Bone { std::array<double, 9> m{1, 0, 0, 0, 1, 0, 0, 0, 1}; std::array<double, 3> t{}; }; // columns; a joint itself, or on its parent
inline Bone operator*(const Bone& a, const Bone& b) {
    Bone r;
    for (std::size_t k = 0; k < 3; ++k) {
        for (std::size_t c = 0; c < 3; ++c) r.m[3 * c + k] = a.m[k] * b.m[3 * c] + a.m[3 + k] * b.m[3 * c + 1] + a.m[6 + k] * b.m[3 * c + 2];
        r.t[k] = a.m[k] * b.t[0] + a.m[3 + k] * b.t[1] + a.m[6 + k] * b.t[2] + a.t[k];
    }
    return r;
}
inline Bone bone_of(const render::Mat4& m, const std::array<float, 3>& at) {
    return Bone{{m[0], m[1], m[2], m[4], m[5], m[6], m[8], m[9], m[10]}, {m[12], m[13], m[14]}} * Bone{{1, 0, 0, 0, 1, 0, 0, 0, 1}, {at[0], at[1], at[2]}};
}
inline std::optional<Bone> inverse(const Bone& b) { // nullopt: scaled away
    const auto& m = b.m;
    const std::array<double, 3> x{m[4] * m[8] - m[5] * m[7], m[5] * m[6] - m[3] * m[8], m[3] * m[7] - m[4] * m[6]};
    const double det = m[0] * x[0] + m[1] * x[1] + m[2] * x[2];
    if (!(std::abs(det) > 1e-12)) return std::nullopt;
    Bone r;
    r.m = {x[0] / det, (m[2] * m[7] - m[1] * m[8]) / det, (m[1] * m[5] - m[2] * m[4]) / det, x[1] / det, (m[0] * m[8] - m[2] * m[6]) / det,
           (m[2] * m[3] - m[0] * m[5]) / det, x[2] / det, (m[1] * m[6] - m[0] * m[7]) / det, (m[0] * m[4] - m[1] * m[3]) / det};
    for (std::size_t k = 0; k < 3; ++k) r.t[k] = -(r.m[k] * b.t[0] + r.m[3 + k] * b.t[1] + r.m[6 + k] * b.t[2]);
    return r;
}
inline std::optional<Quat> turn_of(const Bone& b) { // its rotation, from its first two axes; nullopt: scaled away
    const auto& m = b.m;
    const auto unit = [](std::array<double, 3> v) { const double n = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); for (auto& c : v) c = n > 1e-6 ? c / n : 0.; return v; };
    const auto cross = [](const std::array<double, 3>& p, const std::array<double, 3>& q) {
        return std::array<double, 3>{p[1] * q[2] - p[2] * q[1], p[2] * q[0] - p[0] * q[2], p[0] * q[1] - p[1] * q[0]}; };
    const auto x = unit({m[0], m[1], m[2]}), z = unit(cross(x, {m[3], m[4], m[5]})), y = cross(z, x);
    if (z == std::array<double, 3>{}) return std::nullopt;
    const auto f = [](double v) { return static_cast<float>(v); };
    return quat_of({f(x[0]), f(x[1]), f(x[2]), 0.f, f(y[0]), f(y[1]), f(y[2]), 0.f, f(z[0]), f(z[1]), f(z[2]), 0.f, 0.f, 0.f, 0.f, 1.f}, 1.f);
}
// The rotations blended, the translations lerped, and what a matrix has beside its rotation (a scale per axis, the shear of the thigh
// and shoulder helper joints) lerped too. TU3 makes the helper joints anew from the blended pose (0x82474A80); here they are recorded.
inline Bone blend_bone(const Bone& a, const Bone& b, float t, float slerp_under) {
    Bone out = t < .5f ? a : b;
    if (const auto qa = turn_of(a), qb = turn_of(b); qa && qb) {
        const auto turn = [](const Quat& q) { return bone_of(joint_matrix(q, {1.f, 1.f, 1.f}, {}), {}); };
        Bone rest = *inverse(turn(*qa)) * a;
        const Bone rest_b = *inverse(turn(*qb)) * b;
        for (std::size_t k = 0; k < 9; ++k) rest.m[k] += (rest_b.m[k] - rest.m[k]) * t;
        out = turn(blend(*qa, *qb, t, slerp_under)) * rest;
    }
    for (std::size_t k = 0; k < 3; ++k) out.t[k] = a.t[k] + (b.t[k] - a.t[k]) * t;
    return out;
}
// Two poses of one skeleton at t between them; at the ends the pose as it was recorded. A rig that does not know the joints: each is
// blended about the model's origin, which is right for a placement and wrong for a skin.
inline std::vector<render::Mat4> blend_pose(const std::vector<render::Mat4>& a, const std::vector<render::Mat4>& b, float t, const Rig& rig) {
    if (t >= 1.f || a.size() != b.size()) return b;
    if (t <= 0.f) return a;
    const std::size_t n = b.size();
    const bool known = rig.at.size() >= n && rig.parents.size() == rig.at.size(); // (a skin has joints past the recorded ones when parts were added to it)
    std::vector<std::int32_t> parents(n, -1);
    if (known) {
        const auto recorded = static_cast<std::int32_t>(n);
        for (std::size_t j = 0; j < n; ++j) { // on its nearest recorded ancestor
            std::int32_t p = rig.parents[j];
            for (std::size_t hop = 0; p >= recorded && hop < rig.parents.size(); ++hop) p = rig.parents[static_cast<std::size_t>(p)];
            if (p < recorded) parents[j] = p;
        }
        // A root drawn with another joint's very matrices rides on it (most pros' skins keep the face joints as roots, all on the Head).
        const auto under = [&](std::size_t k, std::size_t j) {
            for (std::size_t hop = 0; hop <= n; ++hop) { if (k == j) return true; if (parents[k] < 0) return false; k = static_cast<std::size_t>(parents[k]); }
            return true;
        };
        for (std::size_t j = 0; j < n; ++j) {
            if (parents[j] >= 0) continue;
            for (std::size_t k = 0; k < n; ++k)
                if (rig.parents[k] >= 0 && a[k] == a[j] && b[k] == b[j] && !under(k, j)) { parents[j] = static_cast<std::int32_t>(k); break; }
        }
    }
    const auto at = [&](std::size_t j) { return known ? rig.at[j] : std::array<float, 3>{}; };
    std::vector<render::Mat4> out = b;
    std::vector<Bone> pose(n);
    std::vector<char> done(n, 0);
    for (bool more = true; more;) { // parents before their children, in whatever order the table has them
        more = false;
        for (std::size_t j = 0; j < n; ++j) {
            const auto p = static_cast<std::size_t>(parents[j]);
            if (done[j] || (parents[j] >= 0 && !done[p])) continue;
            const Bone ja = bone_of(a[j], at(j)), jb = bone_of(b[j], at(j));
            const auto pa = parents[j] < 0 ? std::nullopt : inverse(bone_of(a[p], at(p))), pb = parents[j] < 0 ? std::nullopt : inverse(bone_of(b[p], at(p)));
            pose[j] = pa && pb ? pose[p] * blend_bone(*pa * ja, *pb * jb, t, -1.f) : blend_bone(ja, jb, t, 0.9961947f);
            const Bone skin = pose[j] * Bone{{1, 0, 0, 0, 1, 0, 0, 0, 1}, {-at(j)[0], -at(j)[1], -at(j)[2]}};
            for (std::size_t k = 0; k < 3; ++k) {
                for (std::size_t c = 0; c < 3; ++c) out[j][4 * c + k] = static_cast<float>(skin.m[3 * c + k]);
                out[j][12 + k] = static_cast<float>(skin.t[k]);
            }
            done[j] = 1;
            more = true;
        }
    }
    return out;
}
// A placement in the world (a pedestrian's, a car's): its origin is where it stands.
inline render::Mat4 placement_blend(const render::Mat4& a, const render::Mat4& b, float t) { return blend_pose({a}, {b}, t, {}).front(); }
inline std::vector<render::Mat4> blend_actor(const ActorPose& a, const ActorPose& b, float t, const Rig& rig) { return blend_pose(unpack_actor(a), unpack_actor(b), t, rig); }
// Per joint of a skin the recorded joint of its name (any case: one skater's NECK is another's Neck), -1 where there is none; no
// recorded names: the skin's own order.
inline std::vector<std::int32_t> match_joints(const std::vector<std::string>& skin, const std::vector<std::string>& recorded) {
    const auto lower = [](std::string s) { for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
    std::unordered_map<std::string, std::int32_t> index;
    for (std::size_t i = 0; i < recorded.size(); ++i) index.emplace(lower(recorded[i]), static_cast<std::int32_t>(i));
    std::vector<std::int32_t> out(skin.size(), -1);
    for (std::size_t j = 0; j < skin.size(); ++j) {
        if (recorded.empty()) out[j] = static_cast<std::int32_t>(j);
        else if (const auto it = index.find(lower(skin[j])); it != index.end()) out[j] = it->second;
    }
    return out;
}
// The rig of poses recorded in `recorded`'s joint order (empty: the skin's own) and drawn on this skin.
inline Rig skin_rig(const std::vector<std::string>& names, const std::vector<std::int32_t>& parents, const std::vector<render::Mat4>& inverse_bind,
                    const std::vector<std::string>& recorded = {}) {
    Rig rig;
    if (inverse_bind.size() != names.size() || parents.size() != names.size()) return rig;
    const auto index = match_joints(names, recorded);
    rig.parents.assign(recorded.empty() ? names.size() : recorded.size(), -1);
    rig.at.resize(rig.parents.size());
    for (std::size_t j = 0; j < names.size(); ++j) {
        if (index[j] < 0) continue;
        const auto r = static_cast<std::size_t>(index[j]);
        if (const auto bind = inverse(bone_of(inverse_bind[j], {}))) for (std::size_t k = 0; k < 3; ++k) rig.at[r][k] = static_cast<float>(bind->t[k]);
        std::int32_t p = parents[j];
        for (std::size_t hop = 0; p >= 0 && index[static_cast<std::size_t>(p)] < 0 && hop < names.size(); ++hop) p = parents[static_cast<std::size_t>(p)];
        if (p >= 0 && index[static_cast<std::size_t>(p)] != index[j]) rig.parents[r] = index[static_cast<std::size_t>(p)];
    }
    return rig;
}
// A board's: its wheels and trucks each turn about their own middle and ride on its biggest part, the deck.
inline Rig board_rig(const std::vector<std::array<float, 6>>& bounds) { // per part: minimum x y z, then maximum
    Rig rig;
    std::size_t deck = 0;
    const auto size = [&](std::size_t i) { return bounds[i][3] - bounds[i][0] + bounds[i][4] - bounds[i][1] + bounds[i][5] - bounds[i][2]; };
    for (std::size_t i = 1; i < bounds.size(); ++i) if (size(i) > size(deck)) deck = i;
    for (std::size_t i = 0; i < bounds.size(); ++i) {
        rig.parents.push_back(i == deck ? -1 : static_cast<std::int32_t>(deck));
        const auto& b = bounds[i];
        rig.at.push_back(b[3] < b[0] ? std::array<float, 3>{} : std::array<float, 3>{(b[0] + b[3]) * .5f, (b[1] + b[4]) * .5f, (b[2] + b[5]) * .5f}); // (a part without vertices)
    }
    return rig;
}
inline V3 ice(Vec3 v) { return ice_from_skate(v.x, v.y, v.z); }
inline Vec3 skate(V3 v) { const auto s = skate_from_ice(v); return {s[0], s[1], s[2]}; }
inline Vec3 cross3(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float dot3(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 unit(Vec3 v) { const float n = std::sqrt(dot3(v, v)); return n > 0.f ? Vec3{v.x / n, v.y / n, v.z / n} : v; }
} // namespace math

// The rigs of what a recording is drawn on: the skater, and each extra actor by its instance.
struct Rigs {
    math::Rig skater;
    std::vector<math::Rig> actors;
    Rigs() = default;
    // `skater_joints`: the skater's recorded joint names when they are not this viewer's skater's own (Load Demo).
    explicit Rigs(const viewer::DebugViewer& viewer, const std::vector<std::string>& skater_joints = {})
        : skater(math::skin_rig(viewer.character_joint_names(), viewer.character_joint_parents(), viewer.character_joint_inverse_bind(), skater_joints)) {
        for (std::size_t i = 0; i < viewer.extra_actor_count(); ++i)
            actors.push_back(viewer.extra_actor_board_rig(i) ? math::board_rig(viewer.extra_actor_body_bounds(i))
                                                             : math::skin_rig(viewer.extra_actor_joint_names(i), viewer.extra_actor_joint_parents(i), viewer.extra_actor_inverse_bind(i)));
    }
};

class Recorder {
public:
    static constexpr std::size_t kFrames = 5400; // DataSysMan numframes (0x82726170)
    static constexpr double kStep = 1.0 / 60.0;  // one recorded frame per sim tick

    static constexpr double kHold = 0.25; // longer than any frame's ticks (8 at most): the game ran on without being recorded

    // Whether capture() keeps a frame at `time` (Drifty's): the first, a cut, or a sim tick past the last one kept. One a tick or
    // more before it too: the game's clock began again while nothing was recorded (a reset under a menu, whose cut nobody saw).
    bool wants_capture(double time, bool cut) const {
        if (samples_.empty() || cut) return true;
        const double ahead = time + offset_ - samples_.back().time;
        return ahead >= kStep * 0.999 || ahead <= -kStep * 0.999;
    }
    // `time` is the game's simulation time, which restarts near 0 whenever the board is reset (a respawn, the wipeout
    // teleport, Go To Marker: DeckLab::reset clears its tick count). DataSysMan keeps recording across those (no
    // ResetSystem), so the recording keeps its own clock: a cut that would go back in time continues after the last frame
    // (offset_), and the frames stay in time order for sample()'s binary search and first() / seconds().
    // HOST: time the game ran on unrecorded (online under a pause menu, the object dropper: kHold) is a cut too: the skater would
    // glide from where he was left to where he is found for as long as the menu was up. After either the clock stands as many steps on
    // as the history's ticks (stamp; one without them): Render Video places an edit's times by the ticks alone (main.cpp edit_render).
    // `extra` (optional) builds the frame's extra record; it is called only for a frame that is kept, with true for the first
    // frame after clear() (a recording that starts over).
    void capture(double time, bool cut, const render::TransformSnapshot& snapshot, const std::vector<render::Mat4>& joints,
                 const std::optional<render::FreeFlyCamera>& camera, Vec3 hips, const viewer::DebugViewer* actors_from = nullptr,
                 const std::function<ExtraPtr(bool)>& extra = {}) {
        capture_with(time, cut, snapshot, joints, camera, hips, [&] { return actors_from ? record_actors(*actors_from) : Actors{}; }, extra);
    }
    // The extra record alone (no viewer actors).
    void capture(double time, bool cut, const render::TransformSnapshot& snapshot, const std::vector<render::Mat4>& joints,
                 const std::optional<render::FreeFlyCamera>& camera, Vec3 hips, const std::function<ExtraPtr(bool)>& extra) {
        capture_with(time, cut, snapshot, joints, camera, hips, [] { return Actors{}; }, extra);
    }
    // The same with the actors from `actors()`, called only when the frame is kept (at most once per sim tick).
    template <class ActorsFn>
    void capture_with(double time, bool cut, const render::TransformSnapshot& snapshot, const std::vector<render::Mat4>& joints,
                      const std::optional<render::FreeFlyCamera>& camera, Vec3 hips, ActorsFn&& actors,
                      const std::function<ExtraPtr(bool)>& extra = {}) {
        if (!wants_capture(time, cut)) return;
        time += offset_;
        if (!samples_.empty() && (time <= samples_.back().time || time > samples_.back().time + kHold)) { // time ran backwards (a reset / reload) or on without a recording: a cut, on the recording's clock
            const Sample& last = samples_.back();
            const double next = next_tick_ > last.tick ? last.time + kStep * static_cast<double>(next_tick_ - last.tick) : std::max(time, last.time + kStep);
            offset_ += next - time;
            time = next;
            cut = true;
        }
        Sample s{time, cut, snapshot, joints, camera, hips, actors()};
        s.tick = next_tick_;
        s.tags = next_tags_;
        if (extra) s.extra = extra(samples_.empty());
        samples_.push_back(std::move(s));
        while (samples_.size() > capacity_) samples_.pop_front();
    }
    // ==== living world in replays ==== the extra actors as the viewer draws them this frame (call after every system has posed
    // them): the shown ones (non-empty poses) packed, and the look slots.
    static Actors record_actors(const viewer::DebugViewer& viewer) {
        Actors out;
        const auto n = viewer.extra_actor_count();
        if (!n) return out;
        out.recorded = true;
        for (std::size_t i = 0; i < n; ++i) {
            const auto& poses = viewer.extra_actor_poses(i);
            if (!poses.empty()) out.shown.push_back(math::pack_actor(static_cast<std::uint32_t>(i), poses));
        }
        out.looks = viewer.extra_actor_looks();
        return out;
    }
    // The recorded actors drawn instead of the held world's: shown ones posed, every other instance hidden, the looks restored.
    static void apply_actors(viewer::DebugViewer& viewer, const Actors& actors) {
        if (!actors.recorded) return;
        const auto n = viewer.extra_actor_count();
        std::size_t k = 0;
        for (std::size_t i = 0; i < n; ++i) {
            while (k < actors.shown.size() && actors.shown[k].instance < i) ++k;
            if (k < actors.shown.size() && actors.shown[k].instance == i) viewer.set_extra_actor_poses(i, math::unpack_actor(actors.shown[k]));
            else viewer.set_extra_actor_poses(i, {});
        }
        viewer.set_extra_actor_looks(actors.looks);
    }
    // Bytes the recorded actors take (the REPLAY_RECORDING trace).
    std::size_t actor_bytes() const {
        std::size_t b = 0;
        for (const auto& s : samples_)
            for (const auto& a : s.actors.shown) b += a.joints.size() * sizeof(ActorPose::Joint) + a.raw.size() * sizeof(render::Mat4);
        return b;
    }
    void clear() { samples_.clear(); offset_ = 0.0; own_.reset(); } // DataSysMan::ResetSystem 0x82726B68 (StateReplay leave 0x8271BE40)
    // HOST (Community Edition): the history tick the next captured frame shows (a clip's track takes the frames of its ticks).
    void stamp(std::uint64_t tick, viewer::SkaterTags tags = {}) { next_tick_ = tick; next_tags_ = std::move(tags); }
    // The frames that show history ticks [from, to), in order (a clip's track).
    std::vector<Sample> range(std::uint64_t from, std::uint64_t to) const {
        std::vector<Sample> out;
        for (const auto& s : samples_) if (s.tick >= from && s.tick < to) out.push_back(s);
        return out;
    }
    // A recording in place of this one (a demo's track): the frames as they were, on their own clock. The game's own recording is
    // kept aside (restore()).
    void load(std::vector<Sample> frames) {
        if (!own_) own_.emplace(std::move(samples_), offset_);
        samples_.assign(std::make_move_iterator(frames.begin()), std::make_move_iterator(frames.end()));
        offset_ = 0.0;
        if (capacity_ < samples_.size()) capacity_ = samples_.size();
        ++loads_;
    }
    // HOST (Community Edition, user 2026-12-19: "footage should go back in replays after closing and reopening"): leaving the editor
    // keeps the recording (TU3 clears it, DataSysMan::ResetSystem); a loaded one gives the game's own back. True when one was loaded.
    bool restore() {
        if (!own_) return false;
        samples_ = std::move(own_->first);
        offset_ = own_->second;
        own_.reset();
        ++loads_;
        return true;
    }
    bool holds_loaded() const { return own_.has_value(); }
    // ==== replay studio ==== how many recordings were loaded in place of the game's (a demo's frames): a loaded one is always a new
    // recording to the Advanced Editor, even when it holds the same ticks (an opened project of this very ride).
    std::uint64_t loads() const { return loads_; }
    // HOST (Community Edition): how many frames are kept (TU3: kFrames). A played demo keeps its whole clip.
    void set_capacity(std::size_t frames) { capacity_ = frames < 2 ? 2 : frames; }
    std::size_t capacity() const { return capacity_; }
    bool ordered() const { // every frame later than the one before (sample()'s binary search needs it)
        for (std::size_t i = 1; i < samples_.size(); ++i) if (!(samples_[i].time > samples_[i - 1].time)) return false;
        return true;
    }
    bool empty() const { return samples_.size() < 2; }
    double first() const { return samples_.empty() ? 0.0 : samples_.front().time; }
    double seconds() const { return samples_.size() < 2 ? 0.0 : samples_.back().time - samples_.front().time; }
    std::size_t size() const { return samples_.size(); }
    // ==== replay studio ==== (HOST) the recorded frames as they are, in time order (the reworked editor reads the skater's path from them).
    const std::deque<Sample>& frames() const { return samples_; }

    // The presentation at time t (first() .. first() + seconds()), blended between the two recorded samples around it. `rigs`: what it
    // is drawn on; without them only the camera, the bodies and the hips are right between two samples (blend_pose).
    Sample sample(double t, const Rigs& rigs = {}) const {
        using namespace math;
        if (samples_.empty()) return {};
        if (t <= samples_.front().time) return samples_.front();
        if (t >= samples_.back().time) return samples_.back();
        const auto it = std::upper_bound(samples_.begin(), samples_.end(), t, [](double v, const Sample& s) { return v < s.time; });
        const Sample& b = *it;
        const Sample& a = *(it - 1);
        if (b.cut) return b; // hard cut: the newer frame unblended (CameraPresentation::DoSimRestore 0x827A0080, t = 1)
        const float f = static_cast<float>((t - a.time) / std::max(1e-9, b.time - a.time));
        Sample out;
        out.time = t;
        out.tick = f < 0.5f ? a.tick : b.tick; // HOST: the history tick nearest the playhead (the controller cam's inputs)
        out.tags = f < 0.5f ? a.tags : b.tags;
        out.extra = b.extra;
        out.extra_prev = a.extra;
        out.extra_percent = f;
        out.snapshot = b.snapshot;
        if (a.snapshot.bodies.size() == b.snapshot.bodies.size())
            for (std::size_t i = 0; i < out.snapshot.bodies.size(); ++i) {
                const auto& pa = a.snapshot.bodies[i];
                auto& o = out.snapshot.bodies[i];
                if (o.flags & render::body_flags::teleported) continue;
                for (int k = 0; k < 3; ++k) o.position[k] = pa.position[k] + (o.position[k] - pa.position[k]) * f;
                const Quat q = blend({pa.rotation[0], pa.rotation[1], pa.rotation[2], pa.rotation[3]}, {o.rotation[0], o.rotation[1], o.rotation[2], o.rotation[3]}, f);
                for (int k = 0; k < 4; ++k) o.rotation[k] = q[static_cast<std::size_t>(k)];
            }
        out.joints = blend_pose(a.joints, b.joints, f, rigs.skater);
        out.camera = b.camera;
        if (a.camera && b.camera) {
            auto& c = *out.camera;
            const auto& ca = *a.camera;
            c.position = {ca.position.x + (c.position.x - ca.position.x) * f, ca.position.y + (c.position.y - ca.position.y) * f, ca.position.z + (c.position.z - ca.position.z) * f};
            c.yaw = ca.yaw + std::remainder(c.yaw - ca.yaw, 6.28318531f) * f;
            c.pitch = ca.pitch + (c.pitch - ca.pitch) * f;
            c.roll = ca.roll + (c.roll - ca.roll) * f;
            c.fov_y = ca.fov_y + (c.fov_y - ca.fov_y) * f;
        }
        out.hips = {a.hips.x + (b.hips.x - a.hips.x) * f, a.hips.y + (b.hips.y - a.hips.y) * f, a.hips.z + (b.hips.z - a.hips.z) * f};
        // ==== living world in replays ==== the actors of the newer sample; one shown in both with the same joints is blended as
        // the skater's joints are (an actor appearing / leaving between the two takes the newer sample's state).
        out.actors = b.actors;
        std::size_t k = 0;
        for (auto& actor : out.actors.shown) {
            while (k < a.actors.shown.size() && a.actors.shown[k].instance < actor.instance) ++k;
            if (k >= a.actors.shown.size() || a.actors.shown[k].instance != actor.instance || a.actors.shown[k].count() != actor.count()) continue;
            actor.raw = blend_actor(a.actors.shown[k], actor, f, actor.instance < rigs.actors.size() ? rigs.actors[actor.instance] : Rig{});
            actor.joints.clear();
        }
        if (a.actors.looks.size() == b.actors.looks.size())
            for (std::size_t s = 0; s < out.actors.looks.size(); ++s) out.actors.looks[s][8] = a.actors.looks[s][8] + (b.actors.looks[s][8] - a.actors.looks[s][8]) * f; // opacity
        return out;
    }
    // HOST: the history tick on screen at time t with sample()'s blend between the two frames around it (the weather's clock in a
    // replay: main.cpp set_host_weather_time; live, the game's ticks blended by its alpha give the same number).
    double tick_at(double t) const {
        if (samples_.empty()) return 0.0;
        if (t <= samples_.front().time) return static_cast<double>(samples_.front().tick);
        if (t >= samples_.back().time) return static_cast<double>(samples_.back().tick);
        const auto it = std::upper_bound(samples_.begin(), samples_.end(), t, [](double v, const Sample& s) { return v < s.time; });
        const Sample& b = *it;
        const Sample& a = *(it - 1);
        if (b.cut) return static_cast<double>(b.tick);
        const double f = (t - a.time) / std::max(1e-9, b.time - a.time);
        return static_cast<double>(a.tick) + (static_cast<double>(b.tick) - static_cast<double>(a.tick)) * f;
    }
    // GetAvatarPosition 0x82681870 at a take parameter: 1 the replay (game) camera, 2 three metres along its forward, 3 the hips.
    Avatars avatars(const Sample& s) const {
        using namespace math;
        Avatars a;
        a.hips = ice(s.hips);
        if (s.camera) {
            const Vec3 p = s.camera->position, f = s.camera->forward();
            a.replay_camera = ice(p);
            a.replay_lookat = ice({p.x + f.x * 3.f, p.y + f.y * 3.f, p.z + f.z * 3.f}); // (0, 0, 3) in the replay matrix (0x40400000)
        } else a.replay_camera = a.replay_lookat = a.hips;
        return a;
    }

private:
    std::deque<Sample> samples_;
    double offset_ = 0.0; // recording clock - game presentation time (grows at each reset, see capture)
    std::size_t capacity_ = kFrames;
    std::uint64_t loads_ = 0; // ==== replay studio ==== loads()
    std::uint64_t next_tick_ = 0;
    viewer::SkaterTags next_tags_;
    std::optional<std::pair<std::deque<Sample>, double>> own_; // HOST: the game's recording (and its offset_) while a loaded one shows
};

} // namespace skate3::replay
