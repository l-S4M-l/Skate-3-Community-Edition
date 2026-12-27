// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== Leaderboards: demos ==== (HOST, Community Edition; user, 2026-12-26: "allow a user to download a demo if it exists, and then if it
// does let the user also do compare against") A run of SKATE.RECORDS with its demo file, as the PB book's rival (pb_book.hpp): which
// challenge it was on and which of the demo's ticks are the run. The site only has the score; the demo says the rest: its spot
// ("set spot"), its map, and its round events (a run starts on the tick that lets the skater go and shows the timer: 43 of 43 PB demos).
#include "demo_score.hpp"
#include "physics_choice.hpp"
#include "../../viewer/examples/pb_book.hpp"

#include "skate3/replay/demo_file.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace record_demo {

namespace pb = skate3::viewer::pb;

// The file a run's demo is kept in. Its number makes it one of a kind; the words are the site's, so only plain characters stay.
inline std::string file_name(std::string_view spot, std::int64_t score, std::string_view player, int id) {
    std::string out;
    for (const char c : std::string(spot) + " " + std::to_string(score) + " " + std::string(player))
        if (c >= 0x20 && c < 0x7f && std::string_view("\\/:*?\"<>|").find(c) == std::string_view::npos) out += c;
    return out + " #" + std::to_string(id) + ".s3demo";
}

// The run's first and end tick in the demo: the last run in the clip whose score bar reached `score`, else the clip's last run, else
// (no round events) the clip.
inline std::pair<std::int64_t, std::int64_t> run_ticks(const skate3::replay::demo::File& f, std::int64_t score) {
    const auto clip = f.header.clip.value_or(std::pair<std::uint64_t, std::uint64_t>{0, f.rows.size()});
    std::vector<std::uint64_t> starts;
    for (const auto& n : f.notes)
        if (n.kind == "hold" && n.value == "0" && n.tick < clip.second &&
            std::any_of(f.notes.begin(), f.notes.end(), [&](const auto& t) { return t.kind == "hud_timer" && t.value.starts_with("t|") && t.tick + 1 >= n.tick && t.tick <= n.tick + 1; }))
            starts.push_back(n.tick);
    auto best = std::pair{clip.first, clip.second};
    bool scored = false;
    for (std::size_t i = 0; i < starts.size(); ++i) {
        const auto from = starts[i], to = i + 1 < starts.size() ? starts[i + 1] : clip.second;
        if (to <= clip.first) continue; // (before what the demo shows)
        const bool match = std::any_of(f.notes.begin(), f.notes.end(), [&](const auto& n) {
            if (n.kind != "hud_dpo" || n.tick < from || n.tick >= to) return false;
            const auto points = demo_hud::ScoreCheck::points(n.value);
            return points && std::abs(*points - score) <= 1; // (the bar cuts its fraction off)
        });
        if (match || !scored) best = {from, to};
        scored = scored || match;
    }
    return {static_cast<std::int64_t>(best.first), static_cast<std::int64_t>(best.second)};
}

struct Rival { pb::Session session; pb::Run run; };

// Throws std::runtime_error saying why there is nothing to compare. `spot`: the site's name, whose "(Round 2)" is a 1-Up's round.
inline Rival rival(const skate3::replay::demo::File& f, const std::filesystem::path& file, std::string_view spot, const std::string& player, std::int64_t score) {
    const auto* setting = f.header.setting("spot");
    const auto in = demo_hud::split(setting ? *setting : std::string()); // mode | challenge | kind | title | rules (main.cpp demo_spot_text)
    if (in.size() < 4 || in[1].empty() || (in[0] != "party" && in[0] != "online")) throw std::runtime_error("This demo was not recorded in a challenge");
    Rival out;
    auto& s = out.session;
    s.key = in[0] + "|" + in[1] + "|" + std::filesystem::path(f.header.map).stem().string(); // (main.cpp pb_frame's key)
    s.title = in[3];
    s.type = in[2];
    s.map = f.header.map;
    s.mode = in[0];
    if (s.type == "1-Up") { // a round is a session of its own
        const auto at = spot.find("(Round ");
        const int round = at == std::string_view::npos ? 1 : std::max(1, std::atoi(std::string(spot.substr(at + 7)).c_str()));
        s.key += "|round " + std::to_string(round);
        s.title += " Round " + std::to_string(round);
    }
    // ==== skate 1 / 2 physics ==== a set's runs on their own, as pb_frame keeps the player's
    const auto* physics = f.header.setting("physics_set");
    const auto set = physics ? skate3::physics_set_from_text(*physics) : skate3::PhysicsSet::skate3;
    if (!set) throw std::runtime_error(physics_choice::file_problem(physics, {}));
    s.key = physics_choice::record_key(std::move(s.key), *set);
    s.title = physics_choice::record_title(std::move(s.title), *set);
    auto& r = out.run;
    r.player = player;
    r.value = score;
    r.demo = pb::path_text(file);
    std::tie(r.demo_from, r.demo_to) = run_ticks(f, score);
    return out;
}

} // namespace record_demo
