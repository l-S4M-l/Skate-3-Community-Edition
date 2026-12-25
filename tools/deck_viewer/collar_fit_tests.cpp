// SPDX-License-Identifier: GPL-3.0-only
// ==== collars ==== (user 2026-12-25: "can u fix the collar on the skate 1 shirts") Every top of Skate 1 as the game builds the skater
// (CasLiveSkater), against the mesh its own game ships: from the chest up no cloth is folded over. Fitted point by point over Skate 3's
// body, the leaves, edges and undersides of a collar went different ways (up to 57 cm2 of a top turned by 40 degrees or more; Skate 1's
// long button-up 10); moved together (assets::fit_garment_collar) the most is 0.6. (Skate 2's go the same way, but are
// reshaped for Skate 3's body first, assets::retarget_garment: not to be held against their own mesh.) And at the waist (user, same day: "it kinda bulges out under the arms"): no hem more
// than a little wider than its own or the trousers' (fitted over a loose undershirt that is not worn, up to 2 cm), and no ledges there on a
// heavy skater (each point swelled as the nearest of chest, arm and trousers); and the back of the hem stays with the hips. PROVISIONAL: the limits, between the old numbers and the new.
// Usage: skate3_collar_fit_tests <game data> <repo root>. A third word: every top's numbers. Skate 1 through SKATE1_DATA; without it skipped (77).
#include "skate3/io/long_path.hpp"
#include "cas_live_skater.hpp"
#include "skate3/assets/create_skater.hpp"
#include <cmath>
#include <iostream>
#include <set>

using skate3::viewer::host::CasLiveSkater;
namespace assets = skate3::assets;
namespace cac = skate3::assets::cac;
using assets::CosmeticSource;
using V3 = std::array<float, 3>;

namespace {
V3 face(const assets::SkaterModel& m, std::size_t first, std::size_t t) { // twice its area along its normal
    const auto at = [&](std::size_t k) { return m.vertices[m.indices[first + t + k]].position; };
    const auto a = at(0), b = at(1), c = at(2);
    const V3 u{b[0] - a[0], b[1] - a[1], b[2] - a[2]}, v{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    return {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
}
float length(const V3& a) { return std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); }
bool turned(const assets::SkaterModel& a, std::size_t a_first, const assets::SkaterModel& b, std::size_t b_first, std::size_t t, float cosine) {
    const auto n = face(a, a_first, t), m = face(b, b_first, t);
    return n[0] * m[0] + n[1] * m[1] + n[2] * m[2] < cosine * length(n) * length(m);
}
std::size_t first_of(const assets::SkaterModel& m, std::string_view material) { // that part's first index in the skater
    std::size_t i = 0;
    while (i < m.indices.size() && m.materials[m.vertices[m.indices[i]].material - 1].name != material) ++i;
    return i;
}
} // namespace

int main(int argc, char** argv) try {
    if (argc < 3) { std::cerr << "usage: skate3_collar_fit_tests <game data> <repo root>\n"; return 2; }
    const std::filesystem::path data = argv[1];
    auto* const said = std::cout.rdbuf(nullptr); // (the builder's own lines)
    const auto say = [&](const std::string& line) { std::cout.rdbuf(said); std::cout.clear(); std::cout << line << std::endl; std::cout.rdbuf(nullptr); };
    CasLiveSkater live;
    if (!live.open(data / "content/createacharacter.big", data, std::filesystem::path(argv[2]) / "private")) { say("FAIL no Create-A-Skater data"); return 1; }
    assets::CasSession cas;
    cas.record_path = std::filesystem::temp_directory_path() / "skate3-collar-fit-tests" / "record.txt";
    cas.open_sources = [] { return assets::cas_sources(); };
    if (!cas.ensure_loaded()) { say("FAIL the part database"); return 1; }

    struct Job { const assets::CasDbModel* model; CasLiveSkater::Request request; std::array<float, 4> is{}; std::string error; }; // is: collar, hem, ledges, thighs (the messages below)
    std::vector<Job> jobs;
    std::set<std::string> seen;
    for (const int i : cas.parts.by_slot[cac::outer_torso]) {
        const auto& p = cas.parts.parts[static_cast<std::size_t>(i)];
        if (p.source != CosmeticSource::skate1 || p.marquee || p.flag(cac::is_skinned) || !seen.insert(p.model).second) continue;
        const auto m = live.db()->models.find(std::strtoull(p.model.c_str(), nullptr, 16));
        if (m == live.db()->models.end()) continue;
        cas.new_player(true);
        cas.record.installed[cac::outer_torso] = i;
        jobs.push_back({&m->second, CasLiveSkater::parse(cas.profile_text()), {}, {}});
        std::erase_if(jobs.back().request.parts, [](const auto& q) { return q.slot != "OuterTorso" && q.slot != "Rostral" && q.slot != "Arm" && q.slot != "Pants"; });
    }
    if (jobs.empty()) { say("SKIPPED no Skate 1 (SKATE1_DATA)"); return 77; }

    std::atomic<std::size_t> next = 0;
    std::vector<std::thread> workers;
    for (unsigned w = 0; w < std::max(1u, std::thread::hardware_concurrency()); ++w)
        workers.emplace_back([&] {
            for (std::size_t j; (j = next++) < jobs.size();) try {
                const auto bytes = assets::cas_sources()->read(assets::cas_model_path(*jobs[j].model));
                if (!bytes) throw std::runtime_error("its file is missing");
                const auto made = assets::read_model_geometry(*bytes, *jobs[j].model, "OuterTorso", false).model;
                const auto worn = live.build_for_puppet(jobs[j].request).model;
                // (a joint copied from the tee in capitals is one the game never poses: it finds them by the name as spelled)
                for (const auto& n : worn.skin->joint_names)
                    if (n.size() > 4 && std::none_of(n.begin(), n.end(), [](char c) { return c >= 'a' && c <= 'z'; })) throw std::runtime_error("joint " + n + " in capitals");
                const auto first = first_of(worn, "Retail_OuterTorso");
                if (first + made.indices.size() > worn.indices.size()) throw std::runtime_error("not in the skater whole");
                for (std::size_t t = 0; t + 2 < made.indices.size(); t += 3)
                    if (made.vertices[made.indices[t]].position[1] >= 1.25f && turned(made, 0, worn, first, t, 0.766f)) // 40 degrees
                        jobs[j].is[0] += length(face(made, 0, t)) * 0.5e4f;
                // the hem: half its width up to 1 m, against its own and the trousers'
                float own = 0.f, now = 0.f;
                for (const auto i : made.indices)
                    if (const auto& at = made.vertices[i].position; at[1] < 1.f && std::abs(at[0]) < 0.27f) own = std::max(own, std::abs(at[0]));
                for (std::size_t t = 0; t < made.indices.size(); ++t)
                    if (const auto& at = made.vertices[made.indices[t]].position; at[1] < 1.f && std::abs(at[0]) < 0.27f) now = std::max(now, std::abs(worn.vertices[worn.indices[first + t]].position[0]));
                for (auto i = first_of(worn, "Retail_Pants"); i < worn.indices.size() && worn.materials[worn.vertices[worn.indices[i]].material - 1].name == "Retail_Pants"; ++i)
                    if (const auto& at = worn.vertices[worn.indices[i]].position; at[1] > 0.8f) own = std::max(own, std::abs(at[0]));
                jobs[j].is[1] = (now - own) * 1000.f;
                auto heavy = jobs[j].request;
                heavy.morphs.fat = 1.f;
                const auto fat = live.build_for_puppet(heavy).model;
                for (std::size_t t = 0; t + 2 < made.indices.size(); t += 3)
                    if (const auto& at = made.vertices[made.indices[t]].position; at[1] < 1.15f && std::abs(at[0]) < 0.27f && turned(worn, first, fat, first_of(fat, "Retail_OuterTorso"), t, 0.f)) // 90
                        jobs[j].is[2] += length(face(made, 0, t)) * 0.5e4f;
                // the back of the hem, up to 1 m: how much of it goes with the thighs (in a crouch it swung up with them, and the trousers came through)
                float thighs = 0.f;
                std::size_t points = 0;
                for (std::size_t t = 0; t < made.indices.size(); ++t)
                    if (const auto& at = made.vertices[made.indices[t]].position; at[1] < 1.f && at[2] < -0.05f && std::abs(at[0]) < 0.27f) {
                        ++points;
                        for (std::size_t k = 0; k < 4; ++k)
                            if (const auto& n = worn.skin->joint_names[worn.skin->joints[worn.indices[first + t]][k]]; n.find("UpLeg") != std::string::npos || n.find("UPLEG") != std::string::npos)
                                thighs += worn.skin->weights[worn.indices[first + t]][k];
                    }
                jobs[j].is[3] = points ? 100.f * thighs / static_cast<float>(points) : 0.f;
            } catch (const std::exception& e) { jobs[j].error = e.what(); }
        });
    for (auto& w : workers) w.join();
    constexpr std::array<float, 4> most{2.f, 6.f, 25.f, 12.f};
    constexpr std::array<const char*, 4> says{" cm2 of its collar and chest folded over", " mm its hem is wider", " cm2 of ledges on a heavy skater", " % of its back hem goes with the thighs"};
    int failures = 0;
    std::array<float, 4> worst{};
    const auto numbers = [&](const std::array<float, 4>& is) {
        std::string out;
        for (std::size_t k = 0; k < is.size(); ++k) out += (k ? ", " : "") + std::to_string(is[k]) + says[k];
        return out;
    };
    for (const auto& j : jobs) {
        bool bad = !j.error.empty();
        for (std::size_t k = 0; k < worst.size(); ++k) worst[k] = std::max(worst[k], j.is[k]), bad = bad || j.is[k] >= most[k];
        failures += bad;
        if (bad || argc > 3) say((bad ? "FAIL " : "     ") + j.model->name + ": " + (j.error.empty() ? numbers(j.is) : j.error));
    }
    say(std::to_string(jobs.size()) + " tops, the worst " + numbers(worst) + ": " + (failures ? "FAILED" : "PASSED"));
    return failures ? 1 : 0;
} catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; return 1; }
