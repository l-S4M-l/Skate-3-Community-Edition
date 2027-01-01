// ==== replay ==== Recorder (replay/capture/include/skate3/replay/capture.hpp): the recording keeps its own clock across board resets.
// The deck viewer stamps each frame with the game's presentation time, (DeckLab ticks - 1 + alpha) / 60, and DeckLab::reset (a
// respawn, the wipeout teleport, Go To Marker) sets the ticks back to 0. DataSysMan records on through those, so the frames after
// a reset must come after the ones before it: first() / seconds() span the whole recording and sample() finds the right frame.
#include "skate3/replay/capture.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL %s\n", what); ++failures; }
}
} // namespace

int main() {
    using skate3::replay::Recorder;
    constexpr double step = 1.0 / 60.0;
    const skate3::render::TransformSnapshot snapshot{};
    const std::vector<skate3::render::Mat4> joints;
    const std::optional<skate3::render::FreeFlyCamera> camera;

    // Two runs: 2 s from the spawn, a reset (the respawn's first frame is a cut at game time (-1 + alpha) / 60), then 1 s more.
    // hips.x tells the runs apart: 100 + game time for the first, 200 + game time for the second.
    Recorder rec;
    for (int t = 0; t <= 120; ++t) rec.capture(t * step, t == 0, snapshot, joints, camera, {100.f + static_cast<float>(t * step), 0.f, 0.f});
    for (int t = 0; t <= 60; ++t) rec.capture((t - 0.5) * step, t == 0, snapshot, joints, camera, {200.f + static_cast<float>((t - 0.5) * step), 0.f, 0.f});
    check(rec.size() == 182, "every frame kept");
    check(rec.ordered(), "frames in time order after the reset");
    check(std::fabs(rec.first()) < 1e-9, "the recording starts at the first run's first frame");
    check(std::fabs(rec.seconds() - (2.0 + step + 60 * step)) < 1e-6, "seconds() spans both runs (3 s + one step)");
    const auto before = rec.sample(rec.first() + 1.0);
    check(std::fabs(before.hips.x - 101.f) < 1e-3f, "1 s in: the first run, 1 s after its spawn");
    const auto cut = rec.sample(rec.first() + 2.0 + 0.5 * step);
    check(std::fabs(cut.hips.x - (200.f - static_cast<float>(0.5 * step))) < 1e-4f, "between the runs: the reset frame unblended (a cut)");
    const auto after = rec.sample(rec.first() + 2.0 + step + 0.5);
    check(std::fabs(after.hips.x - (200.f + static_cast<float>(0.5 * step) + 0.5f - static_cast<float>(step))) < 1e-3f, "2.5 s in: the second run, 0.5 s after its reset");
    const auto end = rec.sample(rec.first() + rec.seconds());
    check(std::fabs(end.hips.x - (200.f + static_cast<float>(59.5 * step))) < 1e-4f, "the end: the second run's last frame");

    // A second reset keeps adding to the clock; clear() (ResetSystem) starts it again from the game's time.
    rec.capture(-0.5 * step, true, snapshot, joints, camera, {300.f, 0.f, 0.f});
    check(rec.ordered() && std::fabs(rec.seconds() - (2.0 + step + 60 * step + step)) < 1e-6, "a second reset continues the clock");
    rec.clear();
    rec.capture(5.0, true, snapshot, joints, camera, {400.f, 0.f, 0.f});
    rec.capture(5.0 + step, false, snapshot, joints, camera, {401.f, 0.f, 0.f});
    check(std::fabs(rec.first() - 5.0) < 1e-9 && std::fabs(rec.seconds() - step) < 1e-9, "clear() drops the offset");

    // HOST: a loaded recording (a demo's track) puts the game's own aside; restore() (leaving the editor) gives it back with its clock,
    // and the game records on after it; restore() without a load changes nothing.
    {
        Recorder own;
        for (int t = 0; t <= 200; ++t) own.capture(t * step, t == 0, snapshot, joints, camera, {static_cast<float>(t), 0.f, 0.f});
        own.capture(-0.5 * step, true, snapshot, joints, camera, {201.f, 0.f, 0.f}); // a reset: the clock now has an offset
        const double seconds = own.seconds();
        check(!own.restore() && own.size() == 202, "restore() without a load keeps the recording");
        std::vector<skate3::replay::Sample> demo(2);
        demo[0].time = 0.0; demo[1].time = step; demo[1].hips.x = 999.f;
        own.load(demo);
        check(own.holds_loaded() && own.size() == 2 && own.sample(own.first() + own.seconds()).hips.x == 999.f, "load() shows the demo's frames");
        own.load(demo); // a second demo over the first: the game's recording stays the one aside
        check(own.restore() && !own.holds_loaded() && own.size() == 202 && std::fabs(own.seconds() - seconds) < 1e-9, "restore() gives the game's recording back");
        own.capture(0.5 * step, false, snapshot, joints, camera, {202.f, 0.f, 0.f}); // the game goes on (its clock is past the reset)
        check(own.size() == 203 && own.ordered() && own.sample(own.first() + own.seconds()).hips.x == 202.f, "the game records on after the restore");
    }

    // Frames closer than one step apart are still dropped (one frame per sim tick), a non-cut backwards frame too.
    Recorder dense;
    dense.capture(0.0, true, snapshot, joints, camera, {});
    dense.capture(0.5 * step, false, snapshot, joints, camera, {});
    dense.capture(step, false, snapshot, joints, camera, {});
    dense.capture(0.2 * step, false, snapshot, joints, camera, {});
    check(dense.size() == 2 && dense.ordered(), "sub-step and non-cut backwards frames dropped");

    // A reset under a menu: its frame was not captured, so no cut arrives with the clock's restart. The recording goes on at once.
    {
        Recorder menu;
        for (int t = 0; t <= 300; ++t) menu.capture(t * step, t == 0, snapshot, joints, camera, {static_cast<float>(t), 0.f, 0.f});
        for (int t = 3; t <= 63; ++t) menu.capture(t * step, false, snapshot, joints, camera, {1000.f + static_cast<float>(t), 0.f, 0.f});
        check(menu.size() == 301 + 61 && menu.ordered(), "a restarted clock without a cut: every frame after it kept");
        check(menu.sample(menu.first() + 300.5 * step).hips.x == 1003.f, "and its first frame is a cut");
    }
    // The game running on unrecorded (online under a pause menu): a cut, and the recording's clock stays the ticks' own, which Render
    // Video places an edit by. A reset in that time (game time from 0 again at tick 800) changes nothing in either.
    {
        Recorder held;
        const auto put = [&](int tick, int game, float x) { held.stamp(static_cast<std::uint64_t>(tick)); held.capture(game * step, tick == 0, snapshot, joints, camera, {x, 0.f, 0.f}); };
        for (int t = 0; t <= 60; ++t) put(t, t, static_cast<float>(t));
        for (int t = 660; t <= 720; ++t) put(t, t, static_cast<float>(t));
        check(held.size() == 122 && held.ordered() && std::fabs(held.seconds() - 720 * step) < 1e-6, "ten seconds nobody recorded: the clock went on");
        check(held.sample(held.first() + 300 * step).hips.x == 660.f && held.tick_at(held.first() + 300 * step) == 660.0, "in them the next frame stands, not a glide to it");
        for (int t = 1000; t <= 1060; ++t) put(t, t - 800, static_cast<float>(t));
        check(held.ordered() && std::fabs(held.seconds() - 1060 * step) < 1e-6 && held.sample(held.first() + 900 * step).hips.x == 1000.f, "a reset under the menu: still the ticks' clock, a cut");
        for (int t = 2000; t <= 2060; ++t) put(t, t - 700, static_cast<float>(t)); // (a clock restarted under the menu that is past the last frame's by now)
        check(held.ordered() && std::fabs(held.seconds() - 2060 * step) < 1e-6 && held.tick_at(held.first() + 2030 * step) == 2030.0, "whatever the game's clock says by then");
        put(2068, 1368, 2068.f); // a slow frame (8 ticks) is no hold
        check(std::fabs(held.sample(held.first() + 2064 * step).hips.x - 2064.f) < 1e-2f, "a slow frame is blended as before");
    }

    // tick_at (the weather's clock in a replay): the stamped history tick, blended as sample() blends; a cut is not blended.
    {
        Recorder ticks;
        for (std::uint64_t k = 10; k <= 12; ++k) { ticks.stamp(k); ticks.capture(static_cast<double>(k) * step, false, snapshot, joints, camera, {}); }
        ticks.stamp(40);
        ticks.capture(13 * step, true, snapshot, joints, camera, {});
        check(std::fabs(ticks.tick_at(10.25 * step) - 10.25) < 1e-9, "tick_at between two frames: their ticks blended");
        check(std::fabs(ticks.tick_at(12.5 * step) - 40.0) < 1e-9, "tick_at before a cut: the cut's tick");
        check(ticks.tick_at(0.0) == 10.0 && ticks.tick_at(1.0) == 40.0, "tick_at past the ends: the end frames' ticks");
    }

    // The 5400-frame ring keeps the newest frames across a reset.
    Recorder ring;
    for (int t = 0; t < 5000; ++t) ring.capture(t * step, t == 0, snapshot, joints, camera, {});
    for (int t = 0; t < 1000; ++t) ring.capture((t - 0.5) * step, t == 0, snapshot, joints, camera, {});
    check(ring.size() == Recorder::kFrames && ring.ordered(), "the ring stays in order when it wraps after a reset");
    check(std::fabs(ring.seconds() - (Recorder::kFrames - 1) * step) < 1e-6, "the ring spans 5400 frames");

    // The living world's record rides with each kept frame (DoSimSubmit 827BF090) and comes back as the two frames around the
    // playhead with the blend between them (UpdateLivingWorldPresentationEntities 827BADD8 (prev, current, percent)).
    {
        struct Tick final : skate3::replay::Extra { int tick = 0; bool restart = false; };
        using skate3::replay::ExtraPtr;
        Recorder lw;
        int built = 0, restarts = 0;
        const auto record = [&](int tick) {
            return std::function<ExtraPtr(bool)>([&built, &restarts, tick](bool restart) {
                ++built; restarts += restart ? 1 : 0;
                auto t = std::make_shared<Tick>(); t->tick = tick; t->restart = restart; return ExtraPtr(std::move(t)); });
        };
        const auto tick_of = [](const ExtraPtr& p) { const auto* t = dynamic_cast<const Tick*>(p.get()); return t ? t->tick : -1; };
        for (int t = 0; t <= 10; ++t) {
            lw.capture(t * step, t == 0, snapshot, joints, camera, {}, record(t));
            lw.capture((t + 0.5) * step, false, snapshot, joints, camera, {}, record(1000 + t)); // a second rendered frame in the tick: dropped
        }
        check(lw.size() == 11 && built == 11, "the record is built only for the kept frames");
        check(restarts == 1, "the first frame of the recording is a restart");
        const auto mid = lw.sample(lw.first() + 4.25 * step);
        check(tick_of(mid.extra_prev) == 4 && tick_of(mid.extra) == 5 && std::fabs(mid.extra_percent - 0.25f) < 1e-4f, "the two ticks around the playhead, 25% of the way");
        const auto start = lw.sample(lw.first());
        check(tick_of(start.extra) == 0 && !start.extra_prev && start.extra_percent == 1.f, "the start: the first tick alone");
        const auto last = lw.sample(lw.first() + lw.seconds() + 1.0);
        check(tick_of(last.extra) == 10 && last.extra_percent == 1.f, "past the end: the last tick alone");
        // A reset is a cut: the new frame alone, never blended from the run before it.
        lw.capture(-0.5 * step, true, snapshot, joints, camera, {}, record(20));
        lw.capture(0.5 * step, false, snapshot, joints, camera, {}, record(21));
        const auto across = lw.sample(lw.first() + 10.5 * step);
        check(tick_of(across.extra) == 20 && across.extra_percent == 1.f, "across a reset: the cut frame unblended");
        const auto after_cut = lw.sample(lw.first() + 11.5 * step);
        check(tick_of(after_cut.extra_prev) == 20 && tick_of(after_cut.extra) == 21 && std::fabs(after_cut.extra_percent - 0.5f) < 1e-4f, "after the cut: blended again");
        // clear() (ResetSystem): the next kept frame restarts the record; a capture without a record keeps none.
        lw.clear();
        lw.capture(0.0, true, snapshot, joints, camera, {}, record(30));
        lw.capture(step, false, snapshot, joints, camera, {});
        check(restarts == 2 && tick_of(lw.sample(lw.first()).extra) == 30 && !lw.sample(lw.first() + step).extra, "clear() restarts the record");
    }

    // The editor's 100-marker limit (0x82613500) counts TU3's keys: a deleted clip's keys go with it (ICELITETake::Delete
    // 0x82C89528), so 60 hard cuts placed and deleted again leave the channel's two keys, not 122.
    {
        skate3::replay::Channel<skate3::replay::CameraKey, skate3::replay::CameraSelectors> c;
        bool inserted = true;
        for (int n = 0; n < 60; ++n) { inserted = inserted && c.insert(0.5, true, 1e-4); c.remove_boundary(0); }
        check(inserted && c.count() == 1 && c.live_keys() == 2, "placed and deleted clips leave two live keys");
        check(c.keys.size() > 100, "(the deleted keys stay in the port's key list)");
        c.insert(0.25, false, 1e-4);
        c.insert(0.75, true, 1e-4);
        check(c.count() == 3 && c.live_keys() == 5, "a soft cut adds one key, a hard cut two (ChangeSize +1 / +2)");
    }

    // ==== living world in replays ==== a joint pose packed into a ActorPose and back stays within 0.1 mm at 2 m from its
    // origin; a sheared one is refused (kept raw); two samples' actors blend like the skater's joints.
    {
        using namespace skate3::replay;
        const float a = 0.7f, c = std::cos(a), s = std::sin(a);
        const skate3::render::Mat4 m{c, 0.f, -s, 0.f, 0.f, 1.f, 0.f, 0.f, s, 0.f, c, 0.f, 12.5f, -3.25f, 400.f, 1.f};
        const std::array<float, 3> origin{12.f, -3.f, 399.f};
        const auto packed = math::pack_joint(m, origin);
        check(packed.has_value(), "a rotation + translation packs");
        if (packed) {
            const auto back = math::unpack_joint(*packed, origin);
            float worst = 0.f;
            for (int k = 0; k < 16; ++k) worst = std::max(worst, std::fabs(back[static_cast<std::size_t>(k)] - m[static_cast<std::size_t>(k)]) * (k < 12 ? 2.f : 1.f));
            check(worst < 1e-3f, "packed joint round trip within 1 mm at 2 m");
        }
        skate3::render::Mat4 foot = m; // a foot's ~1 % non-uniform scale is kept
        for (int k = 0; k < 3; ++k) foot[static_cast<std::size_t>(k)] *= 1.0107f;
        if (const auto pf = math::pack_joint(foot, origin)) {
            const auto back = math::unpack_joint(*pf, origin);
            float worst = 0.f;
            for (int k = 0; k < 12; ++k) worst = std::max(worst, std::fabs(back[static_cast<std::size_t>(k)] - foot[static_cast<std::size_t>(k)]));
            check(worst < 5e-4f, "a non-uniformly scaled joint round trips");
        } else check(false, "a non-uniformly scaled joint packs");
        skate3::render::Mat4 shear = m;
        shear[4] += 0.2f;
        check(!math::pack_joint(shear, origin).has_value(), "a sheared pose is not packed");
        check(!math::pack_joint(m, {100.f, 0.f, 0.f}).has_value(), "a pose past 32 m from the origin is not packed");
        const auto far = math::pack_actor(1, {m, shear});
        check(far.joints.empty() && far.raw.size() == 2, "an actor with an unpackable pose keeps its matrices");
        ActorPose p0, p1;
        p0.instance = p1.instance = 3;
        skate3::render::Mat4 m1 = m;
        m1[12] += 1.f;
        p0 = math::pack_actor(3, {m});
        p1 = math::pack_actor(3, {m1});
        ActorPose other;
        other.instance = 7;
        other = math::pack_actor(7, {m});
        Recorder r;
        int made = 0;
        r.capture_with(0.0, true, snapshot, joints, camera, {}, [&] { ++made; Actors x; x.recorded = true; x.shown = {p0}; return x; });
        r.capture_with(0.5 * step, false, snapshot, joints, camera, {}, [&] { ++made; return Actors{}; }); // dropped: not asked
        r.capture_with(step, false, snapshot, joints, camera, {}, [&] { ++made; Actors x; x.recorded = true; x.shown = {p1, other}; return x; });
        check(made == 2, "actors are made only for the frames kept");
        const auto mid = r.sample(0.5 * step);
        check(mid.actors.recorded && mid.actors.shown.size() == 2, "the newer sample's actors");
        if (mid.actors.shown.size() == 2) {
            const auto blended = math::unpack_actor(mid.actors.shown[0]);
            check(blended.size() == 1 && std::fabs(blended[0][12] - (m[12] + 0.5f)) < 1e-3f, "an actor in both samples is blended halfway");
            const auto fresh = math::unpack_actor(mid.actors.shown[1]);
            check(fresh.size() == 1 && std::fabs(fresh[0][12] - m[12]) < 1e-3f, "an actor new in the newer sample is taken as it is");
        }
    }

    // Between two samples a joint stays on its bone (user, 2026-12-31: a palm drawn at twice its length): the recorded matrices are skin
    // matrices, whose translation is the model origin's and not the joint's, so blending them as they are carries a turning joint away.
    {
        using namespace skate3::replay;
        using skate3::render::Mat4;
        using At = std::array<float, 3>;
        // a skin's joints, children before their parents as the retail tables have them; the last is a thigh helper; Jaw is a root that rides on Head
        const std::vector<std::string> names{"LeftHandRing1", "LeftHand", "LeftArm", "Hips", "Jaw", "Head", "LeftUpLegHlp"};
        const std::vector<std::int32_t> parents{1, 2, 3, -1, -1, 3, 3};
        const std::vector<At> bind{{.596f, 1.001f, .109f}, {.513f, 1.042f, .1f}, {.18f, 1.43f, -.042f}, {0.f, .921f, 0.f}, {0.f, 1.588f, .008f}, {0.f, 1.585f, -.008f}, {.081f, .931f, 0.f}};
        std::vector<Mat4> inverse_bind;
        for (const auto& p : bind) inverse_bind.push_back({1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -p[0], -p[1], -p[2], 1});
        const auto place = [](const Mat4& m, const At& p) { At r{}; for (std::size_t k = 0; k < 3; ++k) r[k] = m[k] * p[0] + m[4 + k] * p[1] + m[8 + k] * p[2] + m[12 + k]; return r; };
        const auto apart = [](const At& p, const At& q) { return std::hypot(p[0] - q[0], p[1] - q[1], p[2] - q[2]); };
        // the skin matrices of a pose: each joint turned about z on its parent, the Hips at `x`; the helper with a scale per axis and shear
        const auto pose = [&](float x, float hips, float arm, float hand, float finger) {
            std::vector<math::Bone> joint(names.size());
            const auto on = [&](std::size_t j, const math::Bone& parent, const At& from, float turn) {
                const double c = std::cos(turn), s = std::sin(turn);
                joint[j] = parent * math::Bone{{c, s, 0, -s, c, 0, 0, 0, 1}, {bind[j][0] - from[0], bind[j][1] - from[1], bind[j][2] - from[2]}};
            };
            on(3, math::Bone{{1, 0, 0, 0, 1, 0, 0, 0, 1}, {x, 21.f, -410.f}}, bind[3], hips);
            on(2, joint[3], bind[3], arm); on(1, joint[2], bind[2], hand); on(0, joint[1], bind[1], finger);
            on(5, joint[3], bind[3], hand); on(6, joint[3], bind[3], 0.f);
            joint[6] = joint[6] * math::Bone{{.62, .1, 0, .2, .76, 0, 0, .1, .88}, {}};
            std::vector<Mat4> skin;
            for (std::size_t j = 0; j < names.size(); ++j) {
                const auto& b = joint[j == 4 ? 5 : j]; const At& p = bind[j == 4 ? 5 : j];
                const auto m = b * math::Bone{{1, 0, 0, 0, 1, 0, 0, 0, 1}, {-p[0], -p[1], -p[2]}};
                Mat4 out{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
                for (std::size_t k = 0; k < 3; ++k) { for (std::size_t c = 0; c < 3; ++c) out[4 * c + k] = static_cast<float>(m.m[3 * c + k]); out[12 + k] = static_cast<float>(m.t[k]); }
                skin.push_back(out);
            }
            return skin;
        };
        const std::vector<std::vector<Mat4>> ticks{pose(300.f, 0.f, 0.f, 0.f, 0.f), pose(300.15f, .35f, .9f, -.7f, 1.2f), pose(300.3f, .5f, .2f, .9f, -.3f)};
        Recorder rec2;
        for (std::size_t t = 0; t < ticks.size(); ++t)
            rec2.capture_with(static_cast<double>(t) * step, t == 0, snapshot, ticks[t], camera, {}, [&] { Actors x; x.recorded = true; x.shown = {math::pack_actor(1, ticks[t])}; return x; });
        Rigs rigs;
        rigs.skater = math::skin_rig(names, parents, inverse_bind);
        rigs.actors = {{}, rigs.skater};
        const auto stretch = [&](const std::vector<Mat4>& m) { // the worst change of a joint's distance from its parent
            float worst = 0.f;
            for (std::size_t j = 0; j < names.size(); ++j) {
                if (parents[j] < 0) continue;
                const auto p = static_cast<std::size_t>(parents[j]);
                worst = std::max(worst, std::fabs(apart(place(m[j], bind[j]), place(m[p], bind[p])) - apart(bind[j], bind[p])));
            }
            return worst;
        };
        check(stretch(rec2.sample(.5 * step).joints) > .05f, "(blended about the model's origin the fast hand leaves its arm by over 5 cm)");
        float worst = 0.f, actor = 0.f, jaw = 0.f, helper = 0.f;
        for (const double t : {.1, .25, .5, .75, .9, 1.25, 1.5, 1.75}) {
            const auto s = rec2.sample(t * step, rigs);
            worst = std::max(worst, stretch(s.joints));
            actor = std::max(actor, stretch(math::unpack_actor(s.actors.shown[0])));
            jaw = std::max(jaw, apart(place(s.joints[4], bind[4]), place(s.joints[5], bind[4])));
            const auto on_hips = *math::inverse(math::bone_of(s.joints[3], {})) * math::bone_of(s.joints[6], {}), want = *math::inverse(math::bone_of(ticks[0][3], {})) * math::bone_of(ticks[0][6], {});
            for (std::size_t k = 0; k < 9; ++k) helper = std::max(helper, static_cast<float>(std::fabs(on_hips.m[k] - want.m[k])));
        }
        check(worst < 1e-3f, "between two samples every joint keeps its distance from its parent");
        check(actor < 3e-3f, "a recorded actor's too");
        check(jaw < 2e-4f, "a root drawn with the Head's matrices stays on the Head");
        { // the same where the skin has the Jaw under the Head: drawn with its matrices on both ticks, so with its blended one too
            auto under_head = parents;
            under_head[4] = 5;
            const auto m = math::blend_pose(ticks[0], ticks[1], .3f, math::skin_rig(names, under_head, inverse_bind));
            float off = 0.f;
            for (std::size_t k = 0; k < 16; ++k) off = std::max(off, std::fabs(m[4][k] - m[5][k]));
            check(off < 1e-4f, "a face joint copied from the Head is the Head's between two ticks");
        }
        check(helper < 1e-3f, "a helper joint keeps its scale per axis and its shear");
        check(rec2.sample(step, rigs).joints == ticks[1] && rec2.sample(0., rigs).joints == ticks[0] && rec2.sample(2 * step, rigs).joints == ticks[2], "on a tick the pose is the recorded one bit for bit");
        const auto half = math::blend_pose(ticks[0], pose(300.f, 0.f, 0.f, 0.f, 1.2f), .5f, rigs.skater), turned = pose(300.f, 0.f, 0.f, 0.f, .6f);
        check(apart(place(half[0], {.7f, 1.f, .1f}), place(turned[0], {.7f, 1.f, .1f})) < 1e-3f, "half way a joint has made half its turn");
        // poses in another skater's joint order (a loaded demo): the rig by name, a joint this skin lacks (LeftArm) or has too many of
        {
            const std::vector<std::string> recorded{"HIPS", "Tail", "LEFTARM", "LEFTHAND", "LEFTHANDRING1"};
            const std::vector<std::size_t> from{3, 3, 2, 1, 0};
            std::vector<Mat4> x, y;
            for (const auto j : from) { x.push_back(ticks[0][j]); y.push_back(ticks[1][j]); }
            const auto rig = math::skin_rig(names, parents, inverse_bind, recorded);
            check(rig.parents == std::vector<std::int32_t>{-1, -1, 0, 2, 3} && apart(rig.at[4], bind[0]) < 1e-6f, "the rig in the recorded order");
            const auto m = math::blend_pose(x, y, .5f, rig);
            check(std::fabs(apart(place(m[4], bind[0]), place(m[3], bind[1])) - apart(bind[0], bind[1])) < 1e-3f, "and the finger on its hand with it");
            auto less = names; less[2] = "Other";
            check(math::skin_rig(less, parents, inverse_bind, recorded).parents[3] == 0, "over a joint nobody recorded, on the next one up");
            const auto short_pose = math::blend_pose({ticks[0].begin(), ticks[0].begin() + 4}, {ticks[1].begin(), ticks[1].begin() + 4}, .5f, rigs.skater);
            check(short_pose.size() == 4 && std::fabs(apart(place(short_pose[0], bind[0]), place(short_pose[1], bind[1])) - apart(bind[0], bind[1])) < 1e-3f, "a pose recorded before the skin got more joints");
        }
        // a board: a wheel rolled by 140 degrees between two ticks turns about its axle, not about the board's origin
        {
            const auto rig = math::board_rig({{.05f, 0.f, .2f, .09f, .05f, .25f}, {-.1f, .08f, -.4f, .1f, .1f, .4f}});
            check(rig.parents == std::vector<std::int32_t>{1, -1}, "the wheel on the deck");
            const At axle{.07f, .025f, .225f};
            const float c = std::cos(2.44f), s = std::sin(2.44f);
            const Mat4 still{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 5, 6, 7, 1};
            const Mat4 rolled{1, 0, 0, 0, 0, c, s, 0, 0, -s, c, 0, 5, 6 + axle[1] - c * axle[1] + s * axle[2], 7 + axle[2] - s * axle[1] - c * axle[2], 1};
            const auto m = math::blend_pose({still, still}, {rolled, still}, .5f, rig);
            check(apart(place(m[0], axle), place(still, axle)) < 1e-4f, "a rolling wheel stays on its axle");
        }
    }

    { // ==== skater tags ==== a tag is there from the frame it came on to the one it went, never blended away
        Recorder tagged;
        const skate3::viewer::SkaterTags on{{skate3::viewer::tagged_player, 8}, {1200, 16}};
        for (int t = 0; t < 30; ++t) {
            tagged.stamp(static_cast<std::uint64_t>(t), t >= 10 && t < 20 ? on : skate3::viewer::SkaterTags{});
            tagged.capture(t * step, t == 0, snapshot, joints, camera, {});
        }
        const auto at = [&](double frame) { return tagged.sample(tagged.first() + frame * step).tags; };
        check(at(9.3).empty() && at(9.7) == on && at(15.5) == on && at(19.3) == on && at(19.7).empty(), "a replay's frames keep their tags");
        check(skate3::replay::tags_from_text(skate3::replay::tags_text(on)) == on && skate3::replay::tags_text({}) == "-" &&
              skate3::replay::tags_from_text("-").empty(), "and a demo's note of them comes back");
    }

    if (failures) { std::printf("replay_recorder_tests: %d failure(s)\n", failures); return EXIT_FAILURE; }
    std::printf("replay_recorder_tests: all passed\n");
    return EXIT_SUCCESS;
}
