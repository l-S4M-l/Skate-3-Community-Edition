// SPDX-License-Identifier: GPL-3.0-only
// ==== vari fix ==== The PhysOut -> ScoreModule adapter (score_feed.hpp) on the user's own game data: the scorer reads the
// AnimOut packet of the PREVIOUS animation tick, as TU3's physics tick does (Update5_ProcessOutput 82DB6EC0 copies the trick
// data at 82DB7974..7980 and the stance bytes at 82DB7A64..7AA4 from AnimOutPhysIn). Retail numbers: the tester's console
// report (goofy, fakie out of a nose manual) and the user's clips CONSOLE POINTS.mp4 / recomp points.mp4 (2026-12-03), where
// the port showed "<Flip> Dark Catch" with no "<Flip>" line when the dark catch started on the first air tick.
// Usage: skate3_score_feed_tests <data/big/db.big> <tu3-mapped.bin>
#include "score_feed.hpp"

#include <cmath>
#include <cstdio>

using namespace skate3;
using namespace skate3::viewer::graph_skater;

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

namespace {

struct Rider {
    ScoreFeed& feed;
    TickOutput out{};
    ScoreFrame frame{};
    assets::TrickDisplayInput hud{};
    std::vector<scoring::ScoreEvent> log;
    float z = 0.f, yaw_degrees = 0.f;
    explicit Rider(ScoreFeed& f) : feed(f) {
        out.com_velocity = {0.f, 0.f, 6.f};   // rolling at 6 m/s (not a stationary takeoff)
        out.damped_com_velocity = out.com_velocity; // (scoring reads the damped one)
        out.reckoning_up = {0.f, 1.f, 0.f};
        frame.deck_velocity = {0.f, 0.f, 6.f};
    }
    void tick() {
        const float a = yaw_degrees * 0.017453292f;
        const float s = std::sin(a), c = std::cos(a);
        out.reckoning_system = {{{c, 0.f, -s, 0.f}, {0.f, 1.f, 0.f, 0.f}, {s, 0.f, c, 0.f}, {0.f, 0.f, 0.f, 1.f}}};
        frame.deck_right = {c, 0.f, -s}; frame.deck_up = {0.f, 1.f, 0.f}; frame.deck_forward = {s, 0.f, c};
        z += 0.1f; frame.deck_position = {0.f, 0.f, z};
        assets::TrickDisplayEvents events{};
        feed.tick(out, frame, hud, events);
        log.insert(log.end(), feed.module().events().begin(), feed.module().events().end());
        out.landing_analyzed = false;
    }
    void trick(const char* name) {
        out.score_trick = name ? std::optional<anim::AttributeName>(anim::encode_name(name)) : std::nullopt;
        out.score_trick_name = name ? name : "";
        out.score_flags = name ? 0x01000000u : 0u; // the graph's Score bits for a ScoringTrick (trace: 01000000)
    }
    void ground(int n, std::uint32_t manual_bits = 0) {
        out.filtered_category = 1; frame.physical_state = 100; frame.wheels_in_contact = manual_bits ? 2 : 4;
        for (int i = 0; i < n; ++i) { if (manual_bits && !out.score_trick) out.score_flags = manual_bits; tick(); }
    }
    void air(int n, float spin_per_tick = 0.f) {
        out.filtered_category = 2; frame.physical_state = 201; frame.wheels_in_contact = 0;
        for (int i = 0; i < n; ++i) { yaw_degrees += spin_per_tick; tick(); }
    }
    // RevertGround 102 with the graph's revert bit beside the manual's (t_manual_revert.xml), then State 70 on the first tick after it.
    void revert(int n, std::uint32_t manual_bits = 0) {
        out.filtered_category = 1; frame.physical_state = 102; frame.wheels_in_contact = manual_bits ? 2 : 4;
        for (int i = 0; i < n; ++i) { out.score_flags = manual_bits | 0x20000000u; tick(); }
        frame.revert_exited_normally = true; ground(1, manual_bits); frame.revert_exited_normally = false;
    }
    std::vector<float> values(scoring::EventType type) const { std::vector<float> v; for (const auto& e : log) if (e.type == type) v.push_back(e.value); return v; }
    float begun(const std::string& name) const {
        for (const auto& e : log) if (e.type == scoring::EventType::trick_begun && e.name == name) return e.value;
        return -1.f;
    }
};

// The goofy tester's air out of a fakie nose manual, as the port's graph publishes it with B held through the pop: the flip's
// name on the takeoff ground ticks only, the dark catch from the FIRST air tick (Trick.NoseTrick.<Flip>.DarkCatch), no name in
// InAirDark, the Dark Late flip-out, then the rest of a 360 body spin. Returns the HUD points the air added.
int fakie_manual_dark_catch(Rider& r, const char* flip, const char* dark_catch) {
    r.out.riding_fakie = true; r.out.regular_stance = false; // goofy, rolling fakie (anim +0x9B)
    r.trick(nullptr); r.ground(20);
    r.ground(40, 0x08000000u); // nose manual (Score bit 27 -> scorable 2, UpdateManual 82DAA8E0)
    const int before = r.feed.module().state().hud_points;
    r.trick(flip); r.ground(6);          // Takeoff.FromManual / LeftGround (physical 100 / 103): still the ground collector
    r.trick(dark_catch); r.air(12, 6.f); // DarkCatch from the first air tick
    r.trick(nullptr); r.air(6, 6.f);     // InAirDark publishes no ScoringTrick
    r.trick("DARKTOLIGHTHEELFLIP"); r.air(9, 6.f);
    r.trick(nullptr); r.air(33, 6.f);    // 60 ticks x 6 deg = 360 deg of body spin in all
    return r.feed.module().state().hud_points - before;
}

} // namespace

int main(int argc, char** argv) {
    const char* db = argc > 1 ? argv[1] : "../skate 3 data/game/data/big/db.big";
    const char* image = argc > 2 ? argv[2] : "private/menu/tu3-mapped.bin";
    {
        ScoreFeed probe;
        if (!probe.load(db, image, nullptr)) { std::printf("cannot load scoring: %s\n", probe.why().c_str()); return 2; }
    }
    // Console (the tester's report, goofy): Nollie 360 Hardflip Dark Catch 360 = 1,182 and Nollie Laserflip Dark Catch 360 =
    // 1,148 = (300 / 275 + Dark Catch 150 + Dark Late flip 50 + AirPlayerSpin(360) 360) x 1.375 (AirFromFakie 1.25 x
    // AirFromManual 1.1, AirCollector::Enter 82DA8078) = 1182.5 / 1148.125. The port before the fix: the flip never scored,
    // (150 + 50 + 360) x 1.375 = 770 (+ the nose manual = the reported 809) and (150 + 25 + 360) x 1.375 = 735.
    const struct { const char* flip; const char* dark_catch; const char* collection; float flip_points; float air; } cases[] = {
        {"N_360HARDFLIP", "N_360HARDFLIP_DARKCATCH", "n_360hardflip", 412.5f, 1182.5f},
        {"N_LASERFLIP", "N_LASERFLIP_DARKCATCH", "n_laserflip", 378.125f, 1148.125f},
    };
    for (const auto& c : cases) {
        ScoreFeed feed;
        feed.load(db, image, nullptr);
        Rider r(feed);
        const int added = fakie_manual_dark_catch(r, c.flip, c.dark_catch);
        const float flip = r.begun(c.collection);
        const float catch_points = r.begun(std::string(c.collection) + "_darkcatch");
        std::printf("goofy fakie nose manual %s dark catch + dark late heelflip + 360: %s %.3f, dark catch %.3f, air +%d (console %.1f)\n",
                    c.collection, c.collection, flip, catch_points, added, c.air);
        CHECK(flip == c.flip_points);               // the flip scores although its dark catch starts on the first air tick
        CHECK(catch_points == 206.25f);             // 150 x 1.375
        CHECK(std::abs(static_cast<float>(added) - c.air) <= 1.f); // HUD ints: (int)(air + seq + pending) + (int)trick
    }
    { // The stance the scorer reads is the previous animation tick's too: a takeoff on the tick the animation turns fakie
      // (the packet's fakie byte set only from the first air tick) is not a fakie air (82DA8078 reads +0x9B at Enter).
        ScoreFeed feed;
        feed.load(db, image, nullptr);
        Rider r(feed);
        r.trick(nullptr); r.ground(30);
        r.trick("N_360HARDFLIP"); r.ground(6);
        r.out.riding_fakie = true; r.air(20);
        const float flip = r.begun("n_360hardflip");
        std::printf("fakie byte set on the first air tick: n_360hardflip %.3f (x1.0)\n", flip);
        CHECK(flip == 300.f);
    }
    { // ==== stationary take-off ==== (user, 2026-12-10: low-speed tricks scored less than retail) AirCollector::Enter 82DA8078
      // reads SystemReckoning's DAMPED COM velocity: under 4 m/s across up the air is x0.2. The real game (trace mod, 6 kickflips
      // after a 10-tick push) stored "not stationary" with the raw COM speed 3.64-3.74 m/s and the damped one ~4.0-4.1; after a
      // 6-tick push (damped ~3.3-3.6) it stored "stationary". The raw speed alone must not decide it.
        const auto takeoff = [&](float damped, float raw) {
            ScoreFeed feed;
            feed.load(db, image, nullptr);
            Rider r(feed);
            r.out.damped_com_velocity = {0.f, 0.f, damped};
            r.out.com_velocity = {0.f, 0.f, raw};
            r.trick(nullptr); r.ground(30);
            r.trick("N_360HARDFLIP"); r.ground(6);
            r.air(20);
            return r.begun("n_360hardflip");
        };
        const float rolling = takeoff(4.4f, 3.6f), slow = takeoff(3.6f, 4.4f);
        std::printf("take-off damped 4.4 / raw 3.6 m/s: n_360hardflip %.3f; damped 3.6 / raw 4.4: %.3f\n", rolling, slow);
        CHECK(rolling == 300.f); // full points, as the real game at a damped ~4.0-4.1 with the raw under 4
        CHECK(slow == 60.f);     // x AirFromStationaryBonusScale 0.2
    }
    { // ==== border tricks ==== (user, 2026-12-22: in S.K.A.T.E. "fly out to the border so it gets sent from the out of bounds teleport
      // reset"; the port posted a bail and dropped the trick) Teleporting 702 out of a flip: the module's teleport collector ends the
      // air as landed, and only the teleport itself (the first tick after 702) resets the scoring. A physics respawn (an out-of-bounds
      // floor, a long fall over 300 air frames: State 69) ends the same air wiped out. The graph's category follows 702 a tick later.
        struct Result { int airs = 0, landed = 0, first = -1, wipeout_pulses = 0; bool career_landing = false, wiping_out = false, reset_after = false; };
        enum class Case { border, floor, long_fall };
        const auto teleport_out = [&](Case what) {
            ScoreFeed feed;
            feed.load(db, image, nullptr);
            Rider r(feed);
            Result result;
            const auto step = [&](std::uint32_t physical, std::uint32_t filtered, bool requested) {
                r.frame.physical_state = physical; r.out.filtered_category = filtered; r.frame.requested_teleport = requested;
                r.tick();
                const auto& s = feed.module().state();
                if (const auto& air = s.online.air_finished) {
                    ++result.airs; result.landed += air->landed_successfully;
                    result.first = air->first;
                }
                result.wipeout_pulses += s.hud.just_entered_wipeout;
                result.career_landing |= feed.telemetry().air_finished || feed.telemetry().sequence_completed;
                result.wiping_out |= feed.telemetry().wiping_out;
            };
            r.trick(nullptr); r.ground(30);
            r.trick("N_360HARDFLIP"); r.ground(6); r.air(20);
            CHECK(feed.module().state().in_sequence);
            if (what == Case::long_fall) step(201, 2, true); // State 69 on the fall's own tick, before 702
            step(702, 2, what != Case::border);
            r.trick(nullptr); // the graph is in its teleport motion from here: no ScoringTrick
            step(702, 5, what != Case::border);
            r.frame.wheels_in_contact = 4;
            step(100, 1, false); // the first tick after the teleport
            const auto& s = feed.module().state();
            result.reset_after = !s.in_sequence && s.hud_points == 0 && s.collector == scoring::CollectorState::ground;
            for (int i = 0; i < 10; ++i) step(100, 1, false);
            return result;
        };
        ScoreFeed names;
        names.load(db, image, nullptr);
        const int flip = names.catalog().find("n_360hardflip");
        const struct { Case what; const char* name; int landed, pulses; } expected[] = {
            {Case::border, "the online border", 1, 0}, {Case::floor, "an out-of-bounds floor", 0, 1}, {Case::long_fall, "a long fall", 0, 1}};
        for (const auto& e : expected) {
            const Result r = teleport_out(e.what);
            std::printf("teleported out of a 360 hardflip by %s: %d air(s) ended, %d landed, first trick %d (%d), wipeout pulses %d\n", e.name, r.airs, r.landed, r.first, flip, r.wipeout_pulses);
            CHECK(r.airs == 1);
            CHECK(r.landed == e.landed);
            CHECK(r.first == flip);
            CHECK(r.wipeout_pulses == e.pulses);
            CHECK(!r.career_landing); // no landing for the career, statistics or Party Play
            CHECK(!r.wiping_out);
            CHECK(r.reset_after);
        }
    }
    { // ==== revert in a manual ==== (user, 2026-12-30: "reverting drops your points if your in a manual it should not do that") One combo
      // through up to 6 reverts (UpdateManual 82DAA8E0); the 7th ends it. A revert of the real game: 25 ticks, State 70 on the next one.
        const auto manual = [&](int reverts) {
            ScoreFeed feed;
            feed.load(db, image, nullptr);
            Rider r(feed);
            r.trick(nullptr); r.ground(30); r.ground(60, 0x04000000u);
            for (int i = 0; i < reverts; ++i) { r.revert(25, 0x04000000u); r.ground(40, 0x04000000u); }
            r.trick(nullptr); r.ground(30);
            return r.values(scoring::EventType::sequence_finished);
        };
        const auto none = manual(0), one = manual(1), six = manual(6), seven = manual(7);
        std::printf("a manual with 0 / 1 / 6 / 7 reverts in it banks %zu / %zu / %zu / %zu combo(s), the first %.1f / %.1f / %.1f / %.1f\n", none.size(), one.size(),
                    six.size(), seven.size(), none.empty() ? 0.f : none[0], one.empty() ? 0.f : one[0], six.empty() ? 0.f : six[0], seven.empty() ? 0.f : seven[0]);
        CHECK(none.size() == 1 && one.size() == 1 && six.size() == 1);
        CHECK(seven.size() == 2);
        CHECK(one[0] > none[0] + 10.f && six[0] > one[0] + 10.f); // the longer manual and its reverts (10 points for the first, less for each repeat)
    }
    { // A revert after a landing holds the combo to the next trick, as before the fix (the animation's revert bit), and gives its 10 points once.
        ScoreFeed feed;
        feed.load(db, image, nullptr);
        Rider r(feed);
        r.trick(nullptr); r.ground(30);
        r.trick("KICKFLIP"); r.ground(6); r.air(20); r.trick(nullptr); r.air(20);
        r.ground(1); r.revert(25);
        r.trick("KICKFLIP"); r.ground(6); r.air(20); r.trick(nullptr); r.air(20);
        r.ground(30);
        const auto banked = r.values(scoring::EventType::sequence_finished);
        int reverts = 0;
        for (const auto& e : r.log) if (e.type == scoring::EventType::trick_ended && e.name == "fsrevert") { ++reverts; CHECK(e.value == 10.f); }
        std::printf("kickflip, revert, kickflip: %zu combo(s), %.1f, %d revert(s)\n", banked.size(), banked.empty() ? 0.f : banked[0], reverts);
        CHECK(banked.size() == 1 && reverts == 1);
    }
    std::printf(failures ? "score feed: %d failure(s)\n" : "score feed: all passed\n", failures);
    return failures ? 1 : 0;
}
