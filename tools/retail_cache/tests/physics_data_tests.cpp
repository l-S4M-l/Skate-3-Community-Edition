// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 / 2 physics ==== (skate3/physics_data.hpp)
// skate3_physics_data_tests <game data>/big <the build's retail cache>:
//  1. no copy, a damaged one, another game's: one sentence each, never a crash.
//  2. skate3: the same records and the same cache files as without the option.
//  3. with the player's Skate 2 / Skate 1 (SKATE2_DATA / SKATE1_DATA, found as the worlds find them; skipped without): every value
//     against the older game's raw bytes, every decision, nothing outside the skating touched, the profiles built.
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/game_data.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/skate2_data.hpp"
#include "skate3/assets/skate2_world.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/physics_data.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
namespace pd = skate3::physics_data;
using namespace skate3::assets;
using skate3::PhysicsSet;
using Bytes = std::vector<std::uint8_t>;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    failures += ok ? 0 : 1;
}
void env(const char* name, const std::string& value) {
#ifdef _WIN32
    _putenv_s(name, value.c_str());
#else
    setenv(name, value.c_str(), 1);
#endif
}
Bytes slurp(const fs::path& p) {
    skate3::io::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
void spill(const fs::path& p, std::span<const std::uint8_t> b) {
    skate3::io::create_directories(p.parent_path());
    skate3::io::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}
float word(std::span<const std::uint8_t> b, std::size_t i) {
    return std::bit_cast<float>(std::uint32_t{b[i * 4]} << 24 | std::uint32_t{b[i * 4 + 1]} << 16 | std::uint32_t{b[i * 4 + 2]} << 8 | b[i * 4 + 3]);
}
std::uint64_t key(const std::string& n) { return n.starts_with("Hash_") ? std::strtoull(n.c_str() + 5, nullptr, 16) : attrib_hash64(n); }

Bytes raw(const AttribDatabase& db, const AttribCollection& c, std::uint64_t field) {
    const auto v = db.resolve_field(c, field);
    return v && !v->value->array ? Bytes(v->value->raw.begin(), v->value->raw.end()) : Bytes{};
}
Bytes raw(const AttribDatabase& db, const char* cls, const char* record, const char* field) {
    const auto* c = db.find_collection(cls, record);
    return c ? raw(db, *c, key(field)) : Bytes{};
}
float real(const AttribDatabase& db, const char* cls, const char* record, const char* field) {
    const auto b = raw(db, cls, record, field);
    return b.size() == 4 ? word(b, 0) : NAN;
}
// All values of `db` that `pick` takes, as text: two databases with the same text answer the same.
template <class Pick> std::string dump(const AttribDatabase& db, Pick pick) {
    std::ostringstream out;
    for (const auto& c : db.collections()) {
        const auto* def = db.find_class(c.class_key);
        if (!def || !pick(db.name(c.class_key))) continue;
        for (const auto& f : def->fields) {
            const auto v = db.resolve_field(c, f.key);
            if (!v) continue;
            out << c.class_key << ' ' << c.key << ' ' << f.key << ' ' << (v->value->is_text() ? "text" : "") << v->value->array.has_value() << ' ';
            out.write(reinterpret_cast<const char*>(v->value->raw.data()), static_cast<std::streamsize>(v->value->raw.size()));
        }
    }
    return out.str();
}
bool skating(const std::string& cls) {
    for (const char* p : {"physics", "anim", "ballspring", "inputlistener", "recognizer", "skater_breadcrumbs", "slowmotion_controller", "state_controller", "scoring2_"})
        if (cls.starts_with(p)) return true;
    return cls == "scoring_trick";
}

void answers(const fs::path& scratch, const std::optional<fs::path>& two, const std::optional<fs::path>& one) {
    const auto says = [](PhysicsSet set, const char* part, const std::string& what) {
        const auto p = pd::problem(set);
        check(p.find(part) != std::string::npos && p.back() == '.', what + ": \"" + p + "\"");
        try {
            (void)pd::load(set, "no such db.big");
            check(false, what + ": load() refuses too");
        } catch (const std::runtime_error& e) { check(p == e.what(), what + ": load() says the same"); }
    };
    env("SKATE1_DATA", "");
    env("SKATE2_DATA", "");
    check(pd::problem(PhysicsSet::skate3).empty(), "skate3 needs nothing");
    says(PhysicsSet::skate2, "needs your own copy of Skate 2", "no Skate 2");
    says(PhysicsSet::skate1, "needs your own copy of Skate 1", "no Skate 1");

    const Bytes junk(5000, 0x5a);
    spill(scratch / "junk2/db/db.big", junk);
    env("SKATE2_DATA", (scratch / "junk2").string());
    says(PhysicsSet::skate2, "copy of Skate 2 is damaged", "a Skate 2 that is no archive");

    // A folder the Skate 1 finder accepts (it looks at the world's tables only).
    const auto fake1 = [&](const std::string& name, std::span<const std::uint8_t> vlt, std::span<const std::uint8_t> bin) {
        for (const char* f : {"BAM.xst", "BAM.xsm", "BAM.xsf"}) spill(scratch / name / "content/world/stream" / f, junk);
        if (!vlt.empty()) spill(scratch / name / "db/skater.vlt", vlt);
        if (!bin.empty()) spill(scratch / name / "db/skater.bin", bin);
        env("SKATE1_DATA", (scratch / name).string());
    };
    fake1("none1", {}, {});
    says(PhysicsSet::skate1, "copy of Skate 1 is damaged", "a Skate 1 without its vault");
    fake1("junk1", junk, junk);
    says(PhysicsSet::skate1, "copy of Skate 1 is damaged", "a Skate 1 with a vault of junk");
    if (one) {
        const auto vlt = slurp(*one / "db/skater.vlt"), bin = slurp(*one / "db/skater.bin");
        fake1("cut1", std::span(vlt).first(vlt.size() / 2), bin);
        says(PhysicsSet::skate1, "copy of Skate 1 is damaged", "a Skate 1 cut in half");
        fake1("cut1bin", vlt, std::span(bin).first(bin.size() / 2));
        says(PhysicsSet::skate1, "copy of Skate 1 is damaged", "a Skate 1 with half its values");
    }
    if (two) {
        const Skate2Big db(*two / "db/db.big");
        const auto vlt = db.read("data/db/skater.vlt"), bin = db.read("data/db/skater.bin");
        fake1("other1", *vlt, *bin);
        says(PhysicsSet::skate1, "holds another game", "Skate 2 where Skate 1 should be");
    }
}

void with_copy(PhysicsSet set, const fs::path& big, const fs::path& cache) {
    const auto who = std::string(skate3::to_text(set)) + ": ";
    const bool two = set == PhysicsSet::skate2;
    check(pd::problem(set).empty(), who + "ready");
    const auto stock = load_attrib_database(big / "db.big");
    const auto data = pd::load(set, big / "db.big");
    const auto &now = *data.values, &own = *data.own;

    // Every value both games have, bit for bit; every other one by its decision.
    std::size_t same = 0, wrong = 0, kept = 0, decided = 0, open = 0;
    std::string first;
    for (const auto& c : stock.collections()) {
        const auto cls = stock.name(c.class_key);
        if (!skating(cls) && !(two && cls.starts_with("camera"))) continue;
        const auto* c_now = now.find_collection(c.class_key, c.key);
        const auto old_class = !two && cls == "physics_feetik" ? attrib_hash64("physics_feetiK") : c.class_key;
        const auto* c_old = own.find_collection(old_class, c.key);
        for (const auto& f : stock.find_class(c.class_key)->fields) {
            const auto was = raw(stock, c, f.key), is = raw(now, *c_now, f.key);
            if (was.empty() || stock.resolve_field(c, f.key)->value->is_text()) continue;
            const auto bad = [&](const char* why) { if (!wrong++) first = cls + "/" + stock.name(c.key) + "." + stock.name(f.key) + why; };
            const auto* f_old = c_old ? own.find_class(old_class)->field(f.key) : nullptr;
            if (is.size() != was.size()) { bad(" has another size"); continue; }
            if (f_old) {
                auto old = raw(own, *c_old, f.key);
                old.resize(old.empty() ? f_old->size : std::min<std::size_t>(old.size(), f_old->size));
                if (f.size == 36 && cls == "physics_skeleton_drives") {
                    constexpr int s2[]{0, 1, 2, 3, -1, 4, 5, 6, 7}, s1[]{1, 0, 0, 0, -1, 2, 3, 4, 5};
                    for (std::size_t w = 0; w < 9; ++w) {
                        const int from = (two ? s2 : s1)[w];
                        const auto& src = from < 0 ? was : old;
                        if (!std::equal(is.begin() + static_cast<std::ptrdiff_t>(w * 4), is.begin() + static_cast<std::ptrdiff_t>(w * 4 + 4),
                                        src.begin() + (from < 0 ? static_cast<int>(w) : from) * 4)) { bad(" drive record"); break; }
                    }
                } else if (f_old->size == 4 && f.size == 48) { // auto_pump_max_crouch: a number in Skate 1, a curve since
                    for (std::size_t w = 8; w < 12; ++w) if (word(is, w) != word(old, 0)) { bad(" curve"); break; }
                } else {
                    old.resize(is.size()); // a bool on its own fills four bytes
                    if (old != is) bad("");
                }
                ++same;
                continue;
            }
            const pd::Decision* d = nullptr;
            for (const auto& row : pd::decisions())
                if ((two ? row.skate2 : row.skate1) && row.cls == cls && (key(row.field) == f.key || (*row.field == '*' && !own.find_class(old_class)) ||
                                                                         (*row.field == '+' && !c_old))) { d = &row; break; }
            if (!d) { bad(" has no decision"); continue; }
            ++decided;
            kept += d->take == pd::Take::keep;
            open += std::string_view(d->why).starts_with("OPEN");
            if (d->take == pd::Take::keep && is != was) bad(" was to be kept");
            if (d->take == pd::Take::zero && is.size() <= 4 && std::any_of(is.begin(), is.end(), [](auto b) { return b != decltype(b){}; })) bad(" was to be zero"); // (a curve keeps its points along x)
        }
    }
    check(!wrong, who + std::to_string(same) + " values bit for bit the game's own, " + std::to_string(decided) + " decided (" + std::to_string(kept) +
                      " stay Skate 3's, " + std::to_string(open) + " of all decided OPEN); " + std::to_string(wrong) + " wrong " + first);

    const auto other = [&](const std::string& cls) { return !skating(cls) && !(two && cls.starts_with("camera")); };
    check(dump(now, other) == dump(stock, other), who + "nothing outside the skating changed");

    // The decisions that compute something, worked out here again.
    for (const char* mode : {"default", "easy", "normal", "hardcore", "motorized", "test"}) {
        const auto is = [&](const char* field, const char* cls, const char* source) { return real(now, "physics_mode", mode, field) == real(own, cls, "default", source); };
        check(is("JumpMinHeight", "physics_jump", "MinHeight") && is("JumpMaxHeight", "physics_jump", "MaxHeight") &&
                  is("MaxPushDVStart", "physics_push", "MaxHumanPushDV") && is("MaxPushDVEnd", "physics_push", "MaxHumanPushDV") &&
                  is("PumpEffectFactor", "physics_pumping", "PumpEffectFactor") && is("GrindLockDist", "physics_trajectory", "GrindLockToCentreDist") &&
                  is("MaxAutoBodySpinSpeed", "physics_airstates", "MaxAutoBodySpinSpeed") &&
                  is("Wipeout_GroundXZAcceleration", "physics_wipeout", "Wipeout_GroundXZAcceleration") &&
                  raw(now, "physics_mode", mode, "AutoPushEnabled").at(0) == 0 && raw(now, "physics_mode", mode, "EasyBodySpins").at(0) == 0 &&
                  raw(now, "physics_mode", mode, "WipeoutCheckForBadLanding").at(0) == 1 && raw(now, "physics_mode", mode, "JumpHeightOverrideEnabled").at(0) == 0 &&
                  raw(now, "physics_mode", mode, "Hash_F8CBC0F5FEF2240E").at(0) == 1 && real(now, "physics_mode", mode, "Hash_84CB2F459F3FC811") > 1000.f,
              who + "mode " + mode + " rides on the game's one set");
    }
    const auto curve = raw(now, "physics_wipeout", "default", "Hash_4F08D9BAE6831524"), graph = raw(own, "physics_wipeout", "default", "MaxLandingAngleForWipeoutGraph");
    const std::size_t n = (graph.size() / 4 - (graph.size() % 32 ? 4 : 0)) / 2, g = graph.size() % 32 ? 4 : 0, k = curve.size() % 32 ? 4 : 0;
    const float from = real(own, "physics_wipeout", "default", "MinSpeedBeforeCaringAboutLandingWipeout"), to = real(own, "physics_wipeout", "default", "MaxSpeedForLandingWipeout"),
                good = real(own, "physics_wipeout", "default", "MaxAngleForGoodLandingAtMaxSpeed");
    bool fits = n >= 4 && curve.size() / 4 - k == 2 * n;
    for (std::size_t i = 0; fits && i < n; ++i)
        fits = std::abs((word(curve, k + i) - from) / (to - from) - word(graph, g + i)) < 1e-5f &&
               std::abs(word(curve, k + n + i) - (word(graph, g + n + i) * (1.5707964f - good) + good)) < 1e-5f;
    check(fits, who + "the landing limit is the game's formula at every point");
    const auto flip = raw(now, "physics_airstates", "default", "Hash_AA79C93673533C5B");
    check(word(flip, flip.size() / 4 - 1) == real(own, "physics_airstates", "default", "MinAirTimeForBodyFlip"), who + "one flip time on every slope");
    if (!two) {
        const float spring = real(own, "physics_animation", "default", "HookSoftDsp");
        check(std::abs(real(now, "physics_animation", "default", "HookSoftDmp") - (2.f * std::sqrt(spring) - .016f * spring)) < 1e-3f, who + "the hook's damping");
        check(dump(now, [](const std::string& cls) { return cls.starts_with("camera"); }) == dump(stock, [](const std::string& cls) { return cls.starts_with("camera"); }),
              who + "Skate 3's camera");
    }

    // The cache: a folder of its own, the stock one left alone, a second call builds nothing.
    std::ostringstream log, again;
    const auto stock_paths = skate3::retail_cache::paths(cache);
    const auto before = std::vector{slurp(stock_paths.skater_profile), slurp(stock_paths.board_profile), slurp(stock_paths.camera_profile), slurp(cache / "manifest.txt")};
    const auto p = pd::ensure(set, big, cache, log);
    const auto p2 = pd::ensure(set, big, cache, again);
    check(before == std::vector{slurp(stock_paths.skater_profile), slurp(stock_paths.board_profile), slurp(stock_paths.camera_profile), slurp(cache / "manifest.txt")},
          who + "the stock cache is as it was");
    check(p.stock_root == stock_paths.stock_root && p.skater_rig == stock_paths.skater_rig && p.skater_profile != stock_paths.skater_profile &&
              slurp(p.skater_profile).size() > 1000 && slurp(p.skater_profile) != before[0] && slurp(p.board_profile) != before[1] &&
              (slurp(p.camera_profile) == before[2]) == !two && again.str().empty() && p2.board_profile == p.board_profile,
          who + "its own skater and board profile" + (two ? ", its own camera" : ", Skate 3's camera"));
}
} // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3) return std::puts("skate3_physics_data_tests <game data>/big <retail cache>"), 2;
    const auto two = find_skate2_data(), one = find_skate1_data();
    const auto big = fs::absolute(argv[1]), cache = fs::absolute(argv[2]);
    // Outside every "skate 2 data" folder, or the finder walks up to the real one.
    const auto home = fs::current_path(), scratch = fs::temp_directory_path() / ("skate3-physics-data-" + std::to_string(std::hash<std::string>{}(cache.string())));
    skate3::io::remove_all(scratch);
    skate3::io::create_directories(scratch);
    fs::current_path(scratch);
    answers(scratch, two, one);
    fs::current_path(home);
    skate3::io::remove_all(scratch);

    const auto all = [](const std::string&) { return true; };
    std::ostringstream log;
    const auto a = pd::ensure(PhysicsSet::skate3, big, cache, log), b = skate3::retail_cache::paths(cache);
    check(log.str().empty() && a.skater_profile == b.skater_profile && a.board_profile == b.board_profile && a.camera_profile == b.camera_profile,
          "skate3: the cache of always, nothing built again");
    check(dump(*pd::load(PhysicsSet::skate3, big / "db.big").values, all) == dump(load_attrib_database(big / "db.big"), all), "skate3: the records of always");

    if (two) { env("SKATE2_DATA", two->string()); with_copy(PhysicsSet::skate2, big, cache); }
    else std::puts("SKIP Skate 2's values: no copy (SKATE2_DATA)");
    if (one) { env("SKATE1_DATA", one->string()); with_copy(PhysicsSet::skate1, big, cache); }
    else std::puts("SKIP Skate 1's values: no copy (SKATE1_DATA)");
    std::printf("%s (%d failure%s)\n", failures ? "FAILED" : "PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
