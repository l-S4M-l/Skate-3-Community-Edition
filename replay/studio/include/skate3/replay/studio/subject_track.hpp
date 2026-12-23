// SPDX-License-Identifier: GPL-3.0-only
// ==== replay studio ==== The skater's path through a recording as the cameras ask for it (HOST): the hips, the direction of travel,
// the recorded game camera at any time, with lag. One per recording: the Advanced Editor builds it from its recording, a render copy
// of the game from the demo's recorded frames (its track), so a render's cameras are the editor's to the frame.
#pragma once

#include "skate3/replay/studio/camera_rig.hpp"

#include <vector>

namespace skate3::replay::studio {

struct SubjectFrame {
    double t = 0.0;                  // seconds from the recording's first frame
    V3 hips{};
    V3 eye{}, forward{0.f, 0.f, 1.f}; // the recorded game camera
    float fov = 60.f, roll = 0.f;     // degrees, radians
};

class SubjectTrack {
public:
    void clear() { frames_.clear(); headings_.clear(); }
    void add(const SubjectFrame& f) { frames_.push_back(f); headings_.clear(); } // in time order
    bool empty() const { return frames_.empty(); }
    std::size_t size() const { return frames_.size(); }
    SubjectFrame at(double t) const; // between the two frames around t (held at the ends)
    // The recording at t for the cameras: the hips averaged over the last `smoothing` seconds (a camera with lag; with none, over
    // 0.2 s either side, so a camera on the skater does not shake with each push, crouch and landing), the direction of travel
    // (held through a stop, smoothed over 0.3 s either side), the game camera. The head is 0.72 m above the hips (INFERRED).
    // ==== keyed camera jitter ==== (user 2026-12-21: "the keyframes camera movement are jittery"): Follow / Head keys snapped up to
    // half a turn when the skater slowed (the heading fell back to the game camera's), Orbit / Follow / Tripod copied the hips' dips.
    Subject subject(double t, float smoothing) const;

private:
    std::vector<SubjectFrame> frames_;
    // Per frame: the direction of travel (radians, unwrapped so neighbours blend the short way), held through a stop; built on first use.
    mutable std::vector<float> headings_;
    float heading_at(double t) const;
};

} // namespace skate3::replay::studio
