// Rule tests of the TU3 ScoreModule port (research/SCORING_1TO1.md) on a small synthetic scorable table / trick database
// and ScoringTuning::provisional_for_tests(). They check TU3's rules and arithmetic order, not retail point values
// (tests/scoring_retail_tests.cpp does that on the user's own data).
#include "skate3/scoring.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstdio>

using namespace skate3::scoring;
using skate3::PhysicsSet;

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

static ScorableCatalog make_catalog() {
    ScorableCatalog c;
    // A subset of gScorableInfo with its real ids, categories and trick types.
    const ScorableInfo rows[] = {
        {0, -1, -1, Category::ground, TrickType::slide, "fspowerslide"}, {1, -1, -1, Category::ground, TrickType::slide, "bspowerslide"},
        {2, -1, -1, Category::ground, TrickType::manual, "nosemanual"}, {3, -1, -1, Category::ground, TrickType::manual, "tailmanual"},
        {4, -1, -1, Category::ground, TrickType::revert, "fsrevert"}, {5, -1, -1, Category::ground, TrickType::revert, "bsrevert"},
        {7, -1, -1, Category::grinds, TrickType::grind, "bs_50_50"},
        {95, -1, -1, Category::flips, TrickType::flip, "inwardheelflip"}, {96, -1, -1, Category::flips, TrickType::flip, "kickflip"},
        {97, 96, 96, Category::flips, TrickType::flip, "kickflip2"},
        {128, -1, -1, Category::air, TrickType::air, "ollie"},
        {129, -1, -1, Category::metric, TrickType::none, "air_horizontal_distance"}, {130, -1, -1, Category::metric, TrickType::none, "air_height_to_peak"},
        {131, -1, -1, Category::metric, TrickType::none, "air_total_height_gain"}, {132, -1, -1, Category::metric, TrickType::none, "air_player_spin"},
        {133, -1, -1, Category::metric, TrickType::none, "air_player_flip"}, {237, -1, -1, Category::metric, TrickType::none, "air_metric"},
        {252, -1, -1, Category::grabs, TrickType::grab, "superman"}, {253, -1, -1, Category::metric, TrickType::none, "generic_metric"},
        {254, -1, -1, Category::grabs, TrickType::grab, "nosegrab_airwalk"},
    };
    for (const auto& r : rows) c.set(r);
    return c;
}
static TrickDatabase make_db() {
    TrickDatabase db;
    auto add = [&](const char* n, ScorableId id, int base, float min, TrickType ty) { TrickSettings s; s.name = n; s.id = id; s.base_score = base; s.min_trick_time = min; s.type = ty; db.add(s); };
    add("kickflip", 96, 100, 0.2f, TrickType::flip); add("inwardheelflip", 95, 100, 0.2f, TrickType::flip);
    add("kickflip2", 97, 150, 0.0f, TrickType::flip);
    add("superman", 252, 50, 0.1f, TrickType::grab); add("nosegrab_airwalk", 254, 50, 0.1f, TrickType::grab);
    add("bs_50_50", 7, 80, 0.1f, TrickType::grind); add("tailmanual", 3, 20, 0.0f, TrickType::manual); add("nosemanual", 2, 20, 0.0f, TrickType::manual);
    return db;
}

struct Run {
    explicit Run(PhysicsSet set = PhysicsSet::skate3) : m(cat, db, t, set) {}
    ScorableCatalog cat = make_catalog();
    TrickDatabase db = make_db();
    ScoringTuning t = [] { auto tu = ScoringTuning::provisional_for_tests(); tu.AirToCleanLandingPointScale = 1.1f; tu.AirToSketchyLandingPointScale = 0.9f; return tu; }();
    ScoreModule m;
    std::vector<ScoreEvent> log;
    void ticks(int n, const FrameInput& f) { for (int i = 0; i < n; ++i) { m.step(f); log.insert(log.end(), m.events().begin(), m.events().end()); } }
    std::vector<float> values(EventType ty) const { std::vector<float> v; for (auto& e : log) if (e.type == ty) v.push_back(e.value); return v; }
    int count(EventType ty) const { int c = 0; for (auto& e : log) if (e.type == ty) ++c; return c; }
};

static FrameInput ground(float speed = 6.f) { FrameInput f; f.filtered = FilteredState::ground; f.damped_com_velocity = {0, 0, speed}; f.board_velocity_direction = {0, 0, 1}; return f; }
static FrameInput air(const char* trick = nullptr, float speed = 6.f) {
    FrameInput f = ground(speed); f.filtered = FilteredState::air; f.physical_state = 200;
    if (trick) { f.anim_name = trick; f.anim_bits = 0x01000000u; }
    return f;
}
static FrameInput landing(std::uint32_t result) { FrameInput f = ground(); f.landing_analyzed = true; f.landing_result = result; f.landing_side_speed = 1.f; f.landing_anim_scalar = 1.f; return f; }
// takeoff -> 40 air ticks -> landing analysed this tick -> 30 rolling ticks
static void flip(Run& r, const char* trick = "kickflip", std::uint32_t land = 2) { r.ticks(5, ground()); r.ticks(40, air(trick)); r.ticks(1, landing(land)); r.ticks(30, ground()); }

// ==== skate 1 / 2 physics ==== One ride on each game's rules, against what each game's code gives (Skate 3, Skate 2, Skate 1).
// The rules and their addresses: research/SKATE1_PHYSICS.md and SKATE2_PHYSICS.md, "Scoring".
template <class Ride, class T> static void each_game(const char* what, Ride ride, const std::array<T, 3>& expected) {
    constexpr PhysicsSet sets[]{PhysicsSet::skate3, PhysicsSet::skate2, PhysicsSet::skate1};
    for (std::size_t i = 0; i < 3; ++i) {
        Run r(sets[i]);
        const T got = ride(r);
        if (!(got == expected[i])) { std::printf("FAIL %s, game %zu of 3 / 2 / 1: %.9g, expected %.9g\n", what, i, static_cast<double>(got), static_cast<double>(expected[i])); ++failures; }
    }
}
static float first(const std::vector<float>& v) { return v.empty() ? -1.f : v[0]; }

static void older_games() {
    CHECK(scorable_count(PhysicsSet::skate3) == 332 && scorable_count(PhysicsSet::skate2) == 269 && scorable_count(PhysicsSet::skate1) == 139);
    const auto landed = [](std::uint32_t result, float anim_scalar) {
        return [=](Run& r) {
            FrameInput l = landing(result); l.landing_anim_scalar = anim_scalar;
            r.ticks(5, ground()); r.ticks(40, air("kickflip")); r.ticks(1, l); r.ticks(30, ground());
            return first(r.values(EventType::sequence_finished));
        };
    };
    each_game("a clean landing", landed(0, 1.f), std::array{std::fmaf(100.f, 1.1f, 0.f), 100.f, 100.f});
    each_game("a sketchy landing", landed(1, 1.f), std::array{std::fmaf(100.f, 0.9f, 0.f), std::fmaf(100.f, 0.9f, 0.f), 100.f});
    each_game("a sketchy landing that is only named", [&](Run& r) { landed(1, 0.3f)(r); return r.m.state().landing_sketchy; }, std::array{false, false, true});
    const auto body_flip = [](float up) {
        return [=](Run& r) {
            FrameInput f = air("superman"); f.flipping = true; f.player.up = {0, up, 0};
            r.ticks(5, ground()); r.ticks(20, air("superman")); r.ticks(20, f); r.ticks(1, landing(2)); r.ticks(30, ground());
            return std::abs(r.m.state().finished.air_body_flips);
        };
    };
    each_game("a body flip still upright", body_flip(1.f), std::array{1, 1, 0});
    each_game("a body flip upside down", body_flip(-1.f), std::array{1, 1, 1});
    each_game("an air the game holds the score in", [](Run& r) {
        FrameInput f = air("kickflip"); f.air_locked = true;
        r.ticks(5, ground()); r.ticks(20, f);
        return r.m.state().trick_points > 0;
    }, std::array{false, true, true});
    const auto manual = [](float speed) {
        return [=](Run& r) {
            r.t.ManualMinSpeed = 1.f;
            FrameInput f = ground(); f.anim_bits = 0x04000000u; f.wheels_in_contact = 2; f.deck_speed = speed;
            r.ticks(5, ground()); r.ticks(30, f);
            return r.count(EventType::trick_begun);
        };
    };
    each_game("a manual that stands still", manual(0.5f), std::array{1, 1, 0});
    each_game("a manual that rolls", manual(2.f), std::array{1, 1, 1});
    const auto powerslide = [](float step) {
        return [=](Run& r) {
            TrickSettings s; s.name = "fspowerslide"; s.id = 0; s.base_score = 10; s.type = TrickType::slide; r.db.add(s);
            r.ticks(5, ground());
            for (int i = 0; i < 40; ++i) { FrameInput f = ground(); f.anim_bits = 0x80000000u; f.deck_position.z = step * static_cast<float>(i); r.ticks(1, f); }
            return r.m.state().ground_powerslide_distance > 0.f;
        };
    };
    each_game("a powerslide of 3 mm a tick", powerslide(0.003f), std::array{false, true, true});
    each_game("a powerslide of 0.5 mm a tick", powerslide(0.0005f), std::array{false, false, true});
    each_game("a manual sideways to the board", [](Run& r) { // Skate 3 counts the way along the board, the older games the whole way
        r.t.ManualMinSpeed = 0.f;
        r.ticks(5, ground());
        for (int i = 0; i < 30; ++i) { FrameInput f = ground(); f.anim_bits = 0x04000000u; f.wheels_in_contact = 2; f.deck_speed = 6.f; f.deck_position.x = 0.1f * static_cast<float>(i); r.ticks(1, f); }
        return r.m.state().ground_manual_distance > 1.f;
    }, std::array{false, true, true});
    each_game("a bail in the air calls the trick off", [](Run& r) {
        FrameInput w = air(); w.filtered = FilteredState::wipeout;
        r.ticks(5, ground()); r.ticks(20, air("kickflip")); r.ticks(1, w);
        return r.count(EventType::trick_cancelled);
    }, std::array{1, 1, 0});
    each_game("a challenge switches flips off", [](Run& r) {
        FrameInput f = air("kickflip"); f.trick_type_enabled[static_cast<std::size_t>(TrickType::flip)] = false;
        r.ticks(5, ground()); r.ticks(20, f);
        return r.count(EventType::trick_begun);
    }, std::array{0, 0, 1});
    each_game("jumping over a car", [](Run& r) {
        r.t.OverEntityPoints = {50.f, 75.f, 0.f, 0.f};
        FrameInput over = air("kickflip"); over.entities_under = 2;
        r.ticks(5, ground()); r.ticks(10, air("kickflip")); r.ticks(10, over); r.ticks(10, air("kickflip")); r.ticks(1, landing(2)); r.ticks(5, ground());
        return first(r.values(EventType::entity_cleared));
    }, std::array{75.f, 75.f, -1.f});
    each_game("the line when the board is called back", [](Run& r) {
        flip(r);
        FrameInput f = ground(); f.retrieving_board = true; r.ticks(1, f);
        return r.count(EventType::line_finished);
    }, std::array{1, 1, 0});
    each_game("a trick that ended just before the sequence", [](Run& r) { // only Skate 1 leaves it in the sequence's list
        FrameInput nose = ground(); nose.anim_bits = 0x08000000u; nose.wheels_in_contact = 2; nose.deck_speed = 6.f;
        FrameInput tail = nose; tail.anim_bits = 0x04000000u;
        r.ticks(5, ground()); r.ticks(1, nose); r.ticks(1, ground()); r.ticks(40, tail);
        return static_cast<int>(r.m.state().trick_count);
    }, std::array{0, 0, 1});
    each_game("the angle of a spin to the last bit", [](Run& r) { // the older games' own arccosine; 0.05 rad a tick for 40 ticks
        r.ticks(5, ground());
        for (int i = 1; i <= 40; ++i) {
            FrameInput f = air(); const float a = 0.05f * static_cast<float>(i);
            f.board.forward = {std::sin(a), 0.f, std::cos(a)}; f.board.right = {std::cos(a), 0.f, -std::sin(a)};
            r.ticks(1, f);
        }
        return r.m.state().air_spin_degrees;
    }, std::array{111.726776f, 111.706657f, 111.706657f});
    each_game("a revert", [](Run& r) {
        r.t.RevertPoints = 7.f;
        TrickSettings s; s.name = "fsrevert"; s.id = 4; s.base_score = 30; s.type = TrickType::revert; r.db.add(s);
        FrameInput f = ground(); f.anim_bits = 0x20000000u; f.reverting = true;
        r.ticks(5, ground()); r.ticks(20, f); r.ticks(40, ground());
        return first(r.values(EventType::sequence_finished));
    }, std::array{30.f, 30.f, 7.f});
    { // Skate 2's hippy jump counts the skater's half turns against the board, 100 degrees being one (S2 82BB5DD8)
        Run r(PhysicsSet::skate2);
        r.cat.set({id::hippyjump, -1, -1, Category::air, TrickType::hippyjump, "hippyjump"});
        TrickSettings s; s.name = "hippyjump"; s.id = r.cat.find("hippyjump"); s.base_score = 50; s.type = TrickType::hippyjump; r.db.add(s);
        r.ticks(5, ground());
        for (const float degrees : {0.f, 40.f, 80.f, 99.f, 101.f}) {
            FrameInput f = ground(); f.filtered = FilteredState::offboard; f.anim_name = "hippyjump"; f.anim_bits = 0x01000000u;
            const float a = degrees * 0.017453292f;
            f.player.forward = {std::sin(a), 0, std::cos(a)}; f.player.right = {std::cos(a), 0, -std::sin(a)};
            r.ticks(1, f);
            CHECK(std::abs(r.m.state().hud.hippy_spin_180) == (degrees > 100.f ? 1 : 0));
        }
    }
}

int main() {
    older_games();
    { // PointGraphEval::Evaluate 82481E10: ordered clamps, knots start the next segment, fused interpolation
        PointGraph g; for (int i = 0; i < 8; ++i) { g.x[i] = static_cast<float>(i); g.y[i] = 10.f * static_cast<float>(i) + 0.1f; }
        CHECK(g.evaluate(-1.f) == g.y[0]); CHECK(g.evaluate(7.f) == g.y[7]); CHECK(g.evaluate(1e9f) == g.y[7]);
        CHECK(g.evaluate(2.f) == g.y[2]);
        const float v = 2.3333333f, slope = (g.y[3] - g.y[2]) / (g.x[3] - g.x[2]);
        CHECK(std::bit_cast<std::uint32_t>(g.evaluate(v)) == std::bit_cast<std::uint32_t>(std::fmaf(slope, v - g.x[2], g.y[2])));
        CHECK(g.evaluate(std::nanf("")) == g.y[7]); // unordered compare falls through to the upper clamp
    }
    { // nothing scores until the skater has been on the ground (CalculateScoreCollectorType: Teleport collector)
        Run r; r.ticks(40, air("kickflip"));
        CHECK(r.count(EventType::trick_begun) == 0); CHECK(r.m.state().collector == CollectorState::teleport);
    }
    { // a flip is begun once, ended once, banked once (neutral landing: no clean / sketchy factor)
        Run r; flip(r);
        CHECK(r.count(EventType::trick_begun) == 1); CHECK(r.count(EventType::trick_ended) == 1);
        CHECK(r.count(EventType::sequence_began) == 1); CHECK(r.count(EventType::sequence_finished) == 1);
        const auto b = r.values(EventType::sequence_finished);
        CHECK(b.size() == 1 && b[0] == 100.f);
    }
    { // clean landing (CalcLandingQuality result 0): x AirToCleanLandingPointScale, fused into the sequence (82DA6468)
        Run r; flip(r, "kickflip", 0);
        const auto b = r.values(EventType::sequence_finished);
        CHECK(b.size() == 1 && b[0] == std::fmaf(100.f, 1.1f, 0.f));
        CHECK(r.m.state().landing_clean);
    }
    { // sketchy landing needs result 1, side speed > MinSideSpeedForSketchyLanding and |anim scalar| > 0.5
        Run r; flip(r, "kickflip", 1);
        const auto b = r.values(EventType::sequence_finished);
        CHECK(b.size() == 1 && b[0] == std::fmaf(100.f, 0.9f, 0.f));
    }
    { // tap trick: ended before MinTrickTime (0.2 s = 12 ticks) -> base * TapTrickPointScalar
        Run r; r.ticks(5, ground()); r.ticks(3, air("kickflip")); r.ticks(40, air()); r.ticks(1, landing(2)); r.ticks(30, ground());
        bool tap = false; for (auto& e : r.log) if (e.type == EventType::trick_ended) { tap = e.tap; CHECK(e.value == 50.f); }
        CHECK(tap);
    }
    { // repetition: the line history halves the second kickflip (test curve 1 -> 0.8); a different flip is not penalised
        Run r; flip(r); flip(r); flip(r, "inwardheelflip");
        std::vector<float> ends; for (auto& e : r.log) if (e.type == EventType::trick_ended) ends.push_back(e.value);
        CHECK(ends.size() == 3 && ends[0] == 100.f && ends[1] == 80.f && ends[2] == 100.f);
    }
    { // a trick with a convert-from link (gScorableInfo +4) converts the current scorable: its points are replaced
        Run r; r.ticks(5, ground()); r.ticks(20, air("kickflip")); r.ticks(20, air("kickflip2")); r.ticks(1, landing(2)); r.ticks(30, ground());
        CHECK(r.count(EventType::trick_converted) == 1);
        const auto b = r.values(EventType::sequence_finished);
        CHECK(b.size() == 1 && b[0] == 150.f);
    }
    { // multiplier: the finishing sequence gets the multiplier from before its own stoke; tiers rise afterwards
        Run r; flip(r);
        CHECK(r.m.state().multiplier == 1.5f); // 100 momentum >= first threshold 100 (test tuning)
        auto mults = [&] { std::vector<float> v; for (auto& e : r.log) if (e.type == EventType::sequence_finished) v.push_back(e.value2); return v; };
        CHECK(mults().front() == 1.f);
        for (int i = 0; i < 6; ++i) flip(r, i % 2 ? "kickflip" : "inwardheelflip");
        CHECK(r.m.state().multiplier >= 2.f && r.m.state().multiplier <= 3.f);
        CHECK(mults()[1] == 1.5f);
    }
    { // Party Play disables the multiplier while still banking each sequence.
        Run r;
        const auto unscaled = [](FrameInput frame) { frame.multiplier_active = false; return frame; };
        for (int i = 0; i < 8; ++i) {
            r.ticks(5, unscaled(ground()));
            r.ticks(40, unscaled(air(i % 2 ? "kickflip" : "inwardheelflip")));
            r.ticks(1, unscaled(landing(2)));
            r.ticks(30, unscaled(ground()));
        }
        CHECK(r.count(EventType::sequence_finished) == 8);
        CHECK(r.m.state().multiplier == 1.f);
        for (const auto& e : r.log)
            if (e.type == EventType::sequence_finished) CHECK(e.value > 0.f && e.value <= 100.f && e.value2 == 1.f);
    }
    { // bail: the sequence is scaled by WipeoutSequencePenalty (0), the line ends into the session, multiplier back to 1
        Run r; flip(r); r.ticks(5, ground()); r.ticks(40, air("inwardheelflip"));
        FrameInput w; w.filtered = FilteredState::wipeout; w.physical_state = 300; r.ticks(10, w);
        CHECK(r.count(EventType::bailed) == 1);
        const auto b = r.values(EventType::sequence_finished);
        CHECK(b.size() == 2 && b[1] == 0.f);
        CHECK(r.m.state().multiplier == 1.f && r.m.state().line_score == 0.f && r.m.state().session_score == 100.f);
    }
    { // manual: no speed gate in TU3 (UpdateManual 82DAA8E0), only the tracker banks (the manual's base never does)
        Run slow, fast;
        for (Run* r : {&slow, &fast}) {
            r->ticks(5, ground());
            FrameInput m = ground(r == &slow ? 0.5f : 5.f); m.anim_bits = 0x04000000u; // tail manual
            for (int i = 0; i < 60; ++i) { m.deck_position.z = static_cast<float>(i) * (r == &slow ? 0.01f : 0.1f); r->ticks(1, m); }
            r->ticks(30, ground());
        }
        const auto bs = slow.values(EventType::sequence_finished), bf = fast.values(EventType::sequence_finished);
        CHECK(bs.size() == 1 && bs[0] > 0.f);           // slow manual scores (time curve)
        CHECK(bf.size() == 1 && bf[0] > bs[0]);         // distance adds points
        for (auto& e : slow.log) if (e.type == EventType::trick_ended) CHECK(e.name == "tailmanual");
    }
    { // ground grabs: only coffin (id 60) scores; other grab bits on the ground are ignored
        Run r; r.ticks(5, ground()); FrameInput g = ground(); g.anim_name = "superman"; g.anim_bits = 0x02000000u; r.ticks(30, g); r.ticks(30, ground());
        CHECK(r.count(EventType::trick_begun) == 0);
    }
    { // air: a grind-type id is ignored by the air collector; grab hold points accrue on AirGrabTimeScore
        Run r; r.ticks(5, ground()); FrameInput a = air(); a.anim_name = "superman"; a.anim_bits = 0x02000000u;
        r.ticks(40, a); r.ticks(1, landing(2)); r.ticks(30, ground());
        const auto b = r.values(EventType::sequence_finished);
        CHECK(b.size() == 1 && b[0] > 50.f); // base 50 plus hold points
    }
    { // spin: with no trick the board yaw counts (82DA8BE0); 150 deg with a 40 deg allowance counts as a 180, 130 does not.
      // Sign: TU3's AngleBetweenVectors 8296EC98 makes a positive (right-handed) yaw about Y a NEGATIVE count.
        auto spin = [](float total_deg) {
            Run r; r.ticks(5, ground());
            for (int i = 1; i <= 30; ++i) {
                FrameInput f = air(); const float a = total_deg * static_cast<float>(i) / 30.f * 0.017453292f;
                f.board.forward = {std::sin(a), 0.f, std::cos(a)}; f.board.right = {std::cos(a), 0.f, -std::sin(a)};
                r.ticks(1, f);
            }
            return r.m.state().spin_180_count;
        };
        CHECK(spin(150.f) == -1); CHECK(spin(130.f) == 0); CHECK(spin(-150.f) == 1);
    }
    { // HUD feed (PhysOutModule_Hud::Update 82775328 reads): +0x392C / +0x3018 / +0x301C only on air-collector ticks.
      // A body flip during an announced grab is -1 (back) / +1 (front) (UpdateFlipMetric 82DA8EB8).
        Run r; r.ticks(5, ground());
        CHECK(!r.m.state().hud.air_filled);
        FrameInput a = air("superman"); a.anim_bits = 0x02000000u; a.flipping = true; a.front_flipping = false;
        r.ticks(20, a);
        CHECK(r.m.state().hud.air_filled && r.m.state().hud.air_body_flips == -1 && r.m.state().hud.air_spin_180 == 0);
        a.front_flipping = true; r.ticks(1, a);
        CHECK(r.m.state().hud.air_body_flips == 1);
        r.ticks(1, landing(2));
        CHECK(!r.m.state().hud.air_filled && r.m.state().hud.air_body_flips == 0); // Scoring2 starts from its default copy
        CHECK(r.m.state().finished.air_body_flips == 1);
    }
    { // a cancelled scorable reaches TricksCancelled (AnnounceTrickCancelled 82DA60F0): the air collector exits unscored
      // into the wipeout collector (82DA8550), and Scoring2 +0x3930 marks a wipeout entered from a sequence-worthy air.
        Run r; r.ticks(5, ground());
        r.ticks(20, air("kickflip"));
        FrameInput w = air(); w.filtered = FilteredState::wipeout; r.ticks(1, w);
        CHECK(r.count(EventType::trick_cancelled) == 1);
        CHECK(r.m.state().hud.wipeout_in_sequence && r.m.state().hud.just_entered_wipeout);
    }
    { // frame-rate independence: same gameplay timeline at different render rates -> identical result
        float results[6]; int idx = 0;
        for (double fps : {30.0, 60.0, 120.0, 144.0, 240.0, 333.0}) {
            Run r; FixedStepper clock;
            const double total = 8.0, dt = 1.0 / fps;
            for (double tt = 0; tt < total; tt += dt) {
                for (int n = clock.advance(dt); n > 0; --n) {
                    const auto tick = clock.ticks() - n;
                    const int phase = static_cast<int>(tick % 120);
                    r.ticks(1, phase < 10 ? ground() : phase < 60 ? air(phase < 40 ? "kickflip" : nullptr) : phase == 60 ? landing(0) : ground());
                }
            }
            results[idx++] = r.m.state().session_score + r.m.state().line_score;
        }
        for (int i = 1; i < 6; ++i) CHECK(results[i] == results[0]);
    }
    std::printf(failures ? "scoring tests: %d failure(s)\n" : "scoring tests: all passed\n", failures);
    return failures ? 1 : 0;
}
