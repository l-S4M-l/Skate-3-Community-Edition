// SPDX-License-Identifier: GPL-3.0-only
// ==== collars ==== (user 2026-12-25: "can u fix the collar on the skate 1 shirts") Every top of Skate 1 as the game builds the skater
// (CasLiveSkater), against the mesh its own game ships: from the chest up no cloth is folded over. Fitted point by point over Skate 3's
// body, the leaves, edges and undersides of a collar went different ways (up to 57 cm2 of a top turned by 40 degrees or more; Skate 1's
// long button-up 10); moved together (assets::fit_garment_collar) the most is 0.6. (Skate 2's go the same way, but are
// reshaped for Skate 3's body first, assets::retarget_garment: not to be held against their own mesh.) And at the waist (user, same day: "it kinda bulges out under the arms"): no hem more
// than a little wider than its own or the trousers' (fitted over a loose undershirt that is not worn, up to 2 cm), and no ledges there on a
// heavy skater (each point swelled as the nearest of chest, arm and trousers); and the back of the hem stays with the hips. PROVISIONAL: the limits, between the old numbers and the new.
// ==== sleeves ==== (user 2026-12-29: "whats with the big bulge") A long sleeve stands no further off Skate 3's forearm than Skate 1 made it stand off its own,
// thicker one (assets::take_in_sleeves; 3 to 8 mm without), and does not go with the hand before the cuff (4 to 8 % of it when it bent as the hand's top edge),
// nor is it torn on a heavy skater. Its pros' too (Eric's shirt), only these three: the body of theirs is fitted another way.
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
std::size_t count_of(const assets::SkaterModel& m, std::size_t first, std::string_view material) { // how many it has
    std::size_t i = first;
    while (i < m.indices.size() && m.materials[m.vertices[m.indices[i]].material - 1].name == material) ++i;
    return i - first;
}
bool long_sleeved(const assets::CasDbModel& m) { const auto arms = m.attribute("ArmModelRequired"); return arms == "wrist" || arms == "forearm"; }
// ==== sleeves ==== the forearm, both sides, from 15 to `to` of the way to the wrist: how far its points are from the bone (mean, mm), and how much goes with the hand (%)
struct Bone { V3 elbow, wrist; };
std::array<Bone, 2> forearms(const assets::SkaterModel& arm) {
    std::array<Bone, 2> out{};
    const auto place = [&](std::string name) {
        for (std::size_t j = 0; j < arm.skin->joint_names.size(); ++j)
            if (arm.skin->joint_names[j] == name) {
                const auto& b = arm.skin->inverse_bind[j];
                return V3{-(b[0] * b[12] + b[1] * b[13] + b[2] * b[14]), -(b[4] * b[12] + b[5] * b[13] + b[6] * b[14]), -(b[8] * b[12] + b[9] * b[13] + b[10] * b[14])};
            }
        throw std::runtime_error("no joint " + name);
    };
    for (std::size_t s = 0; s < 2; ++s) out[s] = {place(s ? "RightForeArm" : "LeftForeArm"), place(s ? "RightHand" : "LeftHand")};
    return out;
}
struct Forearm { float off = 0.f, hand = 0.f; };
// (`by`: which points those are, by another shape of the same mesh and its bones: the games' elbows are 3 cm apart, and by its own each shape had other rows of points)
struct Shape { const assets::SkaterModel& mesh; std::size_t first; const std::array<Bone, 2>& bones; };
Forearm forearm(const Shape& m, std::size_t count, float to, const Shape& by) {
    Forearm out;
    std::size_t points = 0;
    const auto from_bone = [](const Shape& s, std::size_t t, std::size_t side) { // how far along it, how far off it
        const auto& p = s.mesh.vertices[s.mesh.indices[s.first + t]].position;
        const auto& [e, w] = s.bones[side];
        const V3 d{w[0] - e[0], w[1] - e[1], w[2] - e[2]}, q{p[0] - e[0], p[1] - e[1], p[2] - e[2]};
        const float along = (q[0] * d[0] + q[1] * d[1] + q[2] * d[2]) / (d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        return std::pair{along, length({q[0] - along * d[0], q[1] - along * d[1], q[2] - along * d[2]})};
    };
    for (std::size_t t = 0; t < count; ++t)
        for (std::size_t side = 0; side < 2; ++side) {
            if (const auto [along, off] = from_bone(by, t, side); along < 0.15f || along > to || off > 0.12f) continue;
            ++points;
            out.off += from_bone(m, t, side).second;
            const auto v = m.mesh.indices[m.first + t];
            for (std::size_t k = 0; k < 4; ++k)
                if (m.mesh.skin->joint_names[m.mesh.skin->joints[v][k]].find("Hand") != std::string::npos) out.hand += m.mesh.skin->weights[v][k];
        }
    if (points < 60) throw std::runtime_error("no forearm");
    return {1000.f * out.off / static_cast<float>(points), 100.f * out.hand / static_cast<float>(points)};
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

    struct Job { const assets::CasDbModel* model; CasLiveSkater::Request request; std::array<float, 7> is{}; std::string error; bool pro = false; }; // is: collar, hem, ledges, thighs, sleeves, hands, torn (the messages below)
    std::vector<Job> jobs;
    std::set<std::string> seen;
    for (const int i : cas.parts.by_slot[cac::outer_torso]) {
        const auto& p = cas.parts.parts[static_cast<std::size_t>(i)];
        if (p.source != CosmeticSource::skate1 || p.flag(cac::is_skinned) || !seen.insert(p.model).second) continue;
        const auto m = live.db()->models.find(std::strtoull(p.model.c_str(), nullptr, 16));
        if (m == live.db()->models.end() || (p.marquee && !long_sleeved(m->second)) || !m->second.attribute("Skate3Mesh").empty()) continue; // (a shirt worn open is Skate 3's mesh: undershirt_fit)
        cas.new_player(true);
        cas.record.installed[cac::outer_torso] = i;
        jobs.push_back({&m->second, CasLiveSkater::parse(cas.profile_text()), {}, {}, p.marquee});
        std::erase_if(jobs.back().request.parts, [](const auto& q) { return q.slot != "OuterTorso" && q.slot != "Rostral" && q.slot != "Arm" && q.slot != "Pants"; });
    }
    if (jobs.empty()) { say("SKIPPED no Skate 1 (SKATE1_DATA)"); return 77; }

    // ==== sleeves ==== each game's own arms, from the shoulder down
    std::array<assets::SkaterModel, 2> arms;
    for (const auto& [id, m] : live.db()->models) {
        const auto from = assets::foreign_model_source(id);
        if (m.slot != "Arm" || m.attribute("ArmModelType") != "shoulder" || m.attribute("Gender") != "male" || (from != CosmeticSource::skate1 && from != CosmeticSource::skate3)) continue;
        if (const auto bytes = assets::cas_sources()->read(assets::cas_model_path(m))) arms[from == CosmeticSource::skate3] = assets::read_model_geometry(*bytes, m, "Arm", false).model;
    }
    if (!arms[0].skin || !arms[1].skin) { say("FAIL no arms"); return 1; }

    std::atomic<std::size_t> next = 0;
    std::vector<std::thread> workers;
    for (unsigned w = 0; w < std::max(1u, std::thread::hardware_concurrency()); ++w)
        workers.emplace_back([&] {
            for (std::size_t j; (j = next++) < jobs.size();) try {
                const auto bytes = assets::cas_sources()->read(assets::cas_model_path(*jobs[j].model));
                if (!bytes) throw std::runtime_error("its file is missing");
                auto as_made = assets::read_model_geometry(*bytes, *jobs[j].model, "OuterTorso", false);
                if (jobs[j].pro) assets::drop_hidden_layers(as_made); // (as the game does)
                const auto& made = as_made.model;
                const auto worn = live.build_for_puppet(jobs[j].request).model;
                // (a joint copied from the tee in capitals is one the game never poses: it finds them by the name as spelled)
                for (const auto& n : worn.skin->joint_names)
                    if (n.size() > 4 && std::none_of(n.begin(), n.end(), [](char c) { return c >= 'a' && c <= 'z'; })) throw std::runtime_error("joint " + n + " in capitals");
                const auto first = first_of(worn, "Retail_OuterTorso");
                const auto count = count_of(worn, first, "Retail_OuterTorso");
                if (count != made.indices.size()) throw std::runtime_error("not in the skater whole");
                auto heavy = jobs[j].request;
                heavy.morphs.fat = 1.f;
                const auto fat = live.build_for_puppet(heavy).model;
                const auto fat_first = first_of(fat, "Retail_OuterTorso");
                if (long_sleeved(*jobs[j].model)) { // ==== sleeves ====
                    const auto theirs = forearms(arms[0]), ours = forearms(arms[1]);
                    const Shape sleeve{worn, first, ours}, own_sleeve{made, 0, theirs}, arm{arms[1], 0, ours}, own_arm{arms[0], 0, theirs};
                    const float gap = forearm(sleeve, count, 0.6f, sleeve).off - forearm(arm, arms[1].indices.size(), 0.6f, arm).off;
                    const float own_gap = forearm(own_sleeve, count, 0.6f, sleeve).off - forearm(own_arm, arms[0].indices.size(), 0.6f, own_arm).off;
                    jobs[j].is[4] = std::abs(gap - own_gap);
                    jobs[j].is[5] = forearm(sleeve, count, 0.8f, sleeve).hand;
                    for (std::size_t t = 0; t + 2 < count; t += 3)
                        if (std::abs(worn.vertices[worn.indices[first + t]].position[0]) >= 0.27f && turned(worn, first, fat, fat_first, t, 0.f)) // 90
                            jobs[j].is[6] += length(face(worn, first, t)) * 0.5e4f;
                }
                if (jobs[j].pro) continue;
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
                for (std::size_t t = 0; t + 2 < made.indices.size(); t += 3)
                    if (const auto& at = made.vertices[made.indices[t]].position; at[1] < 1.15f && std::abs(at[0]) < 0.27f && turned(worn, first, fat, fat_first, t, 0.f)) // 90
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
    constexpr std::array<float, 7> most{2.f, 6.f, 25.f, 12.f, 2.5f, 4.f, 25.f};
    constexpr std::array<const char*, 7> says{" cm2 of its collar and chest folded over", " mm its hem is wider", " cm2 of ledges on a heavy skater", " % of its back hem goes with the thighs", " mm its sleeves stand further off the forearm than made, or nearer", " % of its forearm goes with the hand", " cm2 of its sleeves torn on a heavy skater"};
    const auto long_sleeves = std::count_if(jobs.begin(), jobs.end(), [](const Job& j) { return long_sleeved(*j.model); });
    int failures = long_sleeves < 21; // (Skate 1 has 11 and its pros 10: with none found the last three would pass unmeasured)
    std::array<float, 7> worst{};
    const auto numbers = [&](const std::array<float, 7>& is) {
        std::string out;
        for (std::size_t k = 0; k < is.size(); ++k) out += (k ? ", " : "") + std::to_string(is[k]) + says[k];
        return out;
    };
    for (const auto& j : jobs) {
        bool bad = !j.error.empty();
        for (std::size_t k = 0; k < worst.size(); ++k) worst[k] = std::max(worst[k], j.is[k]), bad = bad || !(j.is[k] < most[k]);
        failures += bad;
        if (bad || argc > 3) say((bad ? "FAIL " : "     ") + j.model->name + ": " + (j.error.empty() ? numbers(j.is) : j.error));
    }
    say(std::to_string(jobs.size()) + " tops, " + std::to_string(long_sleeves) + " with long sleeves, the worst " + numbers(worst) + ": " + (failures ? "FAILED" : "PASSED"));
    return failures ? 1 : 0;
} catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; return 1; }
