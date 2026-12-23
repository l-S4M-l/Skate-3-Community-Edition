// SPDX-License-Identifier: GPL-3.0-only
// ==== replay studio ==== subject_track.hpp. HOST (Community Edition).
#include "skate3/replay/studio/subject_track.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace skate3::replay::studio {

SubjectFrame SubjectTrack::at(double t) const {
    if (frames_.empty()) return {};
    if (t <= frames_.front().t) return frames_.front();
    if (t >= frames_.back().t) return frames_.back();
    const auto it = std::upper_bound(frames_.begin(), frames_.end(), t, [](double v, const SubjectFrame& f) { return v < f.t; });
    const auto& b = *it;
    const auto& a = *(it - 1);
    const float u = static_cast<float>((t - a.t) / std::max(b.t - a.t, 1e-6));
    SubjectFrame out;
    out.t = t;
    out.hips = lerp(a.hips, b.hips, u);
    out.eye = lerp(a.eye, b.eye, u);
    out.forward = lerp(a.forward, b.forward, u);
    out.fov = studio::lerp(a.fov, b.fov, u);
    out.roll = studio::lerp(a.roll, b.roll, u);
    return out;
}

float SubjectTrack::heading_at(double t) const {
    const auto n = frames_.size();
    if (headings_.size() != n) {
        std::vector<float> raw(n);
        int moved = -1; // the last frame the skater rode at (0.4 m over 0.4 s: slower, the hips' push and sway lead the way)
        for (std::size_t i = 0; i < n; ++i) {
            const V3 ahead = at(frames_[i].t + .2).hips, behind = at(frames_[i].t - .2).hips;
            const float dx = ahead.x - behind.x, dz = ahead.z - behind.z;
            if (dx * dx + dz * dz > .4f * .4f) {
                raw[i] = std::atan2(dx, dz);
                if (moved < 0) std::fill(raw.begin(), raw.begin() + static_cast<std::ptrdiff_t>(i), raw[i]); // before the first ride: its way
                moved = static_cast<int>(i);
            } else raw[i] = moved >= 0 ? raw[static_cast<std::size_t>(moved)] : std::atan2(frames_[i].forward.x, frames_[i].forward.z);
        }
        for (std::size_t i = 1; i < n; ++i) raw[i] = unwrap(raw[i], raw[i - 1]);
        headings_.assign(n, 0.f); // a triangle over 0.3 s either side, every frame in it
        for (std::size_t i = 0, lo = 0; i < n; ++i) {
            while (frames_[i].t - frames_[lo].t > .3) ++lo;
            float sum = 0.f, weight = 0.f;
            for (std::size_t j = lo; j < n && frames_[j].t - frames_[i].t < .3; ++j) {
                const float w = 1.f - static_cast<float>(std::abs(frames_[j].t - frames_[i].t) / .3);
                sum += raw[j] * w;
                weight += w;
            }
            headings_[i] = sum / weight;
        }
    }
    if (t <= frames_.front().t) return headings_.front();
    if (t >= frames_.back().t) return headings_.back();
    const auto i = static_cast<std::size_t>(std::upper_bound(frames_.begin(), frames_.end(), t, [](double v, const SubjectFrame& f) { return v < f.t; }) - frames_.begin());
    return studio::lerp(headings_[i - 1], headings_[i], static_cast<float>((t - frames_[i - 1].t) / std::max(frames_[i].t - frames_[i - 1].t, 1e-6)));
}

Subject SubjectTrack::subject(double t, float smoothing) const {
    Subject s;
    if (frames_.empty()) return s;
    V3 hips{};
    if (smoothing > 0.f) {
        constexpr int n = 9;
        for (int i = 0; i < n; ++i) hips = hips + at(t - smoothing * static_cast<double>(i) / (n - 1)).hips * (1.f / n);
    } else { // no lag: a triangle over 0.2 s either side (a recording, so the frames ahead are there)
        float weight = 0.f;
        for (int k = -4; k <= 4; ++k) { const float w = 5.f - static_cast<float>(std::abs(k)); hips = hips + at(t + .2 * k / 4.0).hips * w; weight += w; }
        hips = hips * (1.f / weight);
    }
    const auto now = at(t);
    s.hips = hips;
    s.head = hips + V3{0.f, .72f, 0.f};
    s.heading = heading_at(t - smoothing * .5);
    s.game_eye = now.eye;
    s.game_forward = now.forward;
    s.game_fov = now.fov;
    s.game_roll = now.roll;
    return s;
}

} // namespace skate3::replay::studio
