// SPDX-License-Identifier: GPL-3.0-only
// ==== undershirts ==== (user 2026-12-29, the Eric Shirt: "fix this and make it openable pls") Every Skate 1 / Skate 2 top worn over Skate 3's undershirt,
// as the game builds the skater (CasLiveSkater), at the middle and both ends of Body Shape: how much of the undershirt shows through the top,
// seen from 12 sides at two heights. And the Eric Shirt's second style: one item in the list with two wear styles, the open one Skate 3's own open
// shirt point for point, with its cloth and an undershirt.
// Usage: skate3_undershirt_fit_tests <game data> <repo root>. A third word: every top's numbers. Skate 1 / Skate 2 through SKATE1_DATA / SKATE2_DATA; without Skate 1 skipped (77).
#include "skate3/io/long_path.hpp"
#include "cas_live_skater.hpp"
#include "skate3/assets/create_skater.hpp"
#include <atomic>
#include <cmath>
#include <iostream>
#include <set>
#include <thread>

using skate3::viewer::host::CasLiveSkater;
namespace assets = skate3::assets;
namespace cac = skate3::assets::cac;
using assets::CosmeticSource;
using V3 = std::array<float, 3>;

namespace {
float dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 cross(const V3& a, const V3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
// cm2 of the undershirt in front of a face of the top that looks at the viewer, less than 3 cm behind it and before the undershirt's own far
// side (else it is seen in the top's opening): the worst side
float through(const assets::SkaterModel& m) {
    constexpr float px = 0.003f, half = 0.42f;
    constexpr int n = static_cast<int>(2.f * half / px);
    const auto at = [&](std::size_t i) { const auto& p = m.vertices[m.indices[i]].position; return V3{p[0], p[1] - 1.15f, p[2]}; };
    std::vector<std::size_t> top, under, other; // (other: the head, the arms, the trousers: what is behind them is not seen)
    float sense = 0.f; // the top's winding
    for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3) {
        const auto& name = m.materials[m.vertices[m.indices[t]].material - 1].name;
        if (name != "Retail_OuterTorso") { (name == "Retail_InnerTorso" ? under : other).push_back(t); continue; }
        top.push_back(t);
        const V3 a = at(t), b = at(t + 1), c = at(t + 2);
        if (std::abs(a[0]) < 0.2f) sense += dot(cross({b[0] - a[0], b[1] - a[1], b[2] - a[2]}, {c[0] - a[0], c[1] - a[1], c[2] - a[2]}), {a[0], 0.f, a[2]});
    }
    if (top.empty() || under.empty()) throw std::runtime_error("no top or no undershirt");
    float worst = 0.f;
    std::vector<float> front(n * n), far(n * n);
    std::vector<char> close(n * n);
    for (const float high : {0.f, 0.785f})
        for (int side = 0; side < 12; ++side) {
            const float turn = 0.5235988f * static_cast<float>(side);
            const V3 out{std::sin(turn) * std::cos(high), std::sin(high), std::cos(turn) * std::cos(high)}, right{std::cos(turn), 0.f, -std::sin(turn)}, up = cross(out, right);
            const auto each = [&](const std::vector<std::size_t>& faces, const auto& spot) {
                for (const auto t : faces) {
                    const V3 a = at(t), b = at(t + 1), c = at(t + 2);
                    const V3 normal = cross({b[0] - a[0], b[1] - a[1], b[2] - a[2]}, {c[0] - a[0], c[1] - a[1], c[2] - a[2]});
                    const float facing = dot(normal, out) * (sense < 0.f ? -1.f : 1.f) / std::max(1e-12f, std::sqrt(dot(normal, normal)));
                    std::array<V3, 3> p;
                    for (std::size_t k = 0; k < 3; ++k) { const V3 q = at(t + k); p[k] = {(dot(q, right) + half) / px, (dot(q, up) + half) / px, -dot(q, out)}; }
                    const float area = (p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * (p[1][1] - p[0][1]);
                    if (std::abs(area) < 1e-6f) continue;
                    const auto from = [&](std::size_t k) { return std::max(0, static_cast<int>(std::min({p[0][k], p[1][k], p[2][k]}))); };
                    const auto to = [&](std::size_t k) { return std::min(n - 1, static_cast<int>(std::max({p[0][k], p[1][k], p[2][k]}))); };
                    for (int y = from(1); y <= to(1); ++y)
                        for (int x = from(0); x <= to(0); ++x) {
                            const float X = static_cast<float>(x) + 0.5f - p[0][0], Y = static_cast<float>(y) + 0.5f - p[0][1];
                            const float v = (X * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * Y) / area, w = ((p[1][0] - p[0][0]) * Y - X * (p[1][1] - p[0][1])) / area;
                            if (v >= 0.f && w >= 0.f && v + w <= 1.f) spot(static_cast<std::size_t>(y * n + x), (1.f - v - w) * p[0][2] + v * p[1][2] + w * p[2][2], facing);
                        }
                }
            };
            std::fill(front.begin(), front.end(), 1e9f), std::fill(far.begin(), far.end(), 1e9f), std::fill(close.begin(), close.end(), char{0});
            each(under, [&](std::size_t i, float d, float) { front[i] = std::min(front[i], d); });
            each(under, [&](std::size_t i, float d, float) { if (d > front[i] + 0.002f) far[i] = std::min(far[i], d); });
            each(top, [&](std::size_t i, float d, float facing) { // 1: the top close behind it, 2: the top in front of it
                if (d < front[i]) close[i] = 2;
                else if (close[i] != 2 && facing > 0.2f && d < front[i] + 0.03f && d < far[i]) close[i] = 1;
            });
            each(other, [&](std::size_t i, float d, float) { if (d < front[i]) close[i] = 2; });
            worst = std::max(worst, static_cast<float>(std::count(close.begin(), close.end(), char{1})) * px * px * 1e4f);
        }
    return worst;
}
} // namespace

int main(int argc, char** argv) try {
    if (argc < 3) { std::cerr << "usage: skate3_undershirt_fit_tests <game data> <repo root>\n"; return 2; }
    const std::filesystem::path data = argv[1];
    auto* const said = std::cout.rdbuf(nullptr); // (the builder's own lines)
    const auto say = [&](const std::string& line) { std::cout.rdbuf(said); std::cout.clear(); std::cout << line << std::endl; std::cout.rdbuf(nullptr); };
    CasLiveSkater live;
    if (!live.open(data / "content/createacharacter.big", data, std::filesystem::path(argv[2]) / "private")) { say("FAIL no Create-A-Skater data"); return 1; }
    assets::CasSession cas;
    cas.record_path = std::filesystem::temp_directory_path() / "skate3-undershirt-fit-tests" / "record.txt";
    cas.open_sources = [] { return assets::cas_sources(); };
    if (!cas.ensure_loaded()) { say("FAIL the part database"); return 1; }
    const auto model = [&](const cac::Part& p) { return live.db()->models.find(std::strtoull(p.model.c_str(), nullptr, 16)); };
    const auto wearing = [&](int top) {
        cas.new_player(true);
        cas.record.installed[cac::outer_torso] = top;
        auto r = CasLiveSkater::parse(cas.profile_text());
        std::erase_if(r.parts, [](const auto& q) { return q.slot != "OuterTorso" && q.slot != "InnerTorso" && q.slot != "Rostral" && q.slot != "Arm" && q.slot != "Pants"; });
        return r;
    };

    struct Job { std::string name; CasLiveSkater::Request request; float most = 0.f; std::array<float, 3> is{}; std::string error; };
    std::vector<Job> jobs;
    std::set<std::string> seen;
    int eric = -1, eric_open = -1, skate3_open = -1;
    for (const int i : cas.parts.by_slot[cac::outer_torso]) {
        const auto& p = cas.parts.parts[static_cast<std::size_t>(i)];
        const auto m = model(p);
        if (m == live.db()->models.end() || !seen.insert(p.model).second) continue;
        if (m->second.name == "ip_eric__shirt") eric = i;
        if (m->second.name == "ip_eric__shirt_open") eric_open = i;
        if (m->second.name == "shirt_ls_buttonup_male_open") skate3_open = i;
        if ((p.source != CosmeticSource::skate1 && p.source != CosmeticSource::skate2) || m->second.attribute("InnerCutTypeRequired").empty() || cas.parts.gender(p) == cac::PartDb::female || !m->second.attribute("Skate3Mesh").empty()) continue;
        // (P: between the numbers before, Skate 1's up to 68 and Skate 2's to 320, and now, 14 and 47; Skate 3's own open jackets have up to 47 standing, linings seen edge on)
        jobs.push_back({m->second.name, wearing(i), i == eric ? 3.f : p.source == CosmeticSource::skate1 ? 20.f : 55.f, {}, {}});
    }
    if (eric < 0) { say("SKIPPED no Skate 1 (SKATE1_DATA)"); return 77; }
    std::atomic<std::size_t> next = 0;
    std::vector<std::thread> workers;
    for (unsigned w = 0; w < std::max(1u, std::thread::hardware_concurrency()); ++w)
        workers.emplace_back([&] {
            for (std::size_t j; (j = next++) < jobs.size();) try {
                for (std::size_t shape = 0; shape < 3; ++shape) {
                    auto r = jobs[j].request;
                    r.morphs.fat = shape == 1 ? 1.f : 0.f, r.morphs.thin = shape == 2 ? 1.f : 0.f;
                    jobs[j].is[shape] = through(live.build_for_puppet(r).model);
                }
            } catch (const std::exception& e) { jobs[j].error = e.what(); }
        });
    for (auto& w : workers) w.join();
    int failures = 0;
    for (const auto& j : jobs) {
        const bool bad = !j.error.empty() || *std::max_element(j.is.begin(), j.is.end()) > j.most;
        failures += bad;
        if (bad || argc > 3) say((bad ? "FAIL " : "     ") + j.name + ": " + (j.error.empty() ? std::to_string(j.is[0]) + " cm2 of the undershirt through it, heavy " + std::to_string(j.is[1]) + ", thin " + std::to_string(j.is[2]) + ", at most " + std::to_string(j.most) : j.error));
    }

    // ==== open shirts ====
    const auto check = [&](bool good, const char* what) { if (!good) ++failures, say(std::string("FAIL ") + what); };
    check(eric_open >= 0 && skate3_open >= 0, "the Eric Shirt has an open style");
    if (eric_open >= 0 && skate3_open >= 0) {
        const auto& closed = cas.parts.parts[static_cast<std::size_t>(eric)];
        const auto& open = cas.parts.parts[static_cast<std::size_t>(eric_open)];
        auto styles = cas.parts.wear_style_parts(closed);
        std::sort(styles.begin(), styles.end());
        check(styles == std::vector<int>{std::min(eric, eric_open), std::max(eric, eric_open)}, "its two styles are one item, and nothing else is in it");
        check(closed.flag(cac::is_default_wear_style) && !open.flag(cac::is_default_wear_style), "the closed one is in the list");
        check(open.material == closed.material && open.thumbnail == closed.thumbnail, "in the same picture");
        check(cas.parts.text(open, cac::inner_cut_type_required) == cas.parts.text(cas.parts.parts[static_cast<std::size_t>(skate3_open)], cac::inner_cut_type_required), "it is worn over an undershirt");
        const auto ours = live.build_for_puppet(wearing(eric_open)).model, theirs = live.build_for_puppet(wearing(skate3_open)).model;
        bool same = ours.vertices.size() == theirs.vertices.size() && ours.indices == theirs.indices;
        for (std::size_t i = 0; same && i < ours.vertices.size(); ++i) same = std::equal(ours.vertices[i].position, ours.vertices[i].position + 3, theirs.vertices[i].position);
        check(same, "the skater in it is the one in Skate 3's open shirt, point for point");
    }
    say(std::to_string(jobs.size()) + " tops over an undershirt, the Eric Shirt closed and open: " + (failures ? "FAILED" : "PASSED"));
    return failures ? 1 : 0;
} catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; return 1; }
