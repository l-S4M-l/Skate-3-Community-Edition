// SPDX-License-Identifier: GPL-3.0-only
// ==== team mode ==== (user 2026-12-28: "were missing all of skate 3s team mode"; research/ONLINE.md "Team mode") Skate 3's unranked
// team challenges: the red and the blue team, made of a session's players. The retail scripts hold the rules
// (Online.IsTeamChallenge, Online.GetTeam); here: who is on which team, alike on every game, and the result screen's rows.
// HOST: the servers know nothing of teams. A team game is a challenge of its own, "<game>~team" under a key of its own, so only
// Community Edition builds that have it meet in it, and a player's team travels between the games themselves: two free bits of
// the frames' flags word (header word 48) in the lobby, a vote note on the round's first facts once it starts.
#pragma once
#include "skate3/assets/end_challenge.hpp"
#include "skate3/assets/fe_format.hpp"
#include "skate3/assets/hud_leaderboard_contest.hpp"
#include "skate3/assets/hud_party.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace online_teams {
inline constexpr std::string_view kSuffix = "~team";
inline bool is_team(std::string_view name) { return name.ends_with(kSuffix); }
inline std::string_view without_team(std::string_view name) { return is_team(name) ? name.substr(0, name.size() - kSuffix.size()) : name; }

// The games only teams play: Street and Tranny contests and Domination. The servers have no type for them: they go as a Death Race
// (everybody at once, from one player on) and are told from one by their retail names, "street_<district>_<number>". `type`: TU3's
// eChallengeTypes; `row`: its place in the Team tab, retail's order; `word`: its name where no text table is at hand.
struct OwnGame {
    std::string_view tag, prefix;
    int type, row;
    const char *label, *helper, *word;
    int list_type() const { return 100 + type; } // in the Team tab's lists and Quick Match, beside the servers' types (whose 8 is the free skate)
};
inline constexpr int kDomination = 51;
inline constexpr std::array<OwnGame, 3> kOwnGames{{{"street", "street_", 8, 2, "ID_MAP_FILTER_CHALLENGETYPES_STREET", "ID_MAP_HELPER_CHALLENGE_STREET", "Street Contest"},
                                                   {"vert", "vert_", 15, 3, "ID_MAP_FILTER_CHALLENGETYPES_VERT", "ID_MAP_HELPER_CHALLENGE_ALL_VERT", "Tranny Contest"},
                                                   {"domination", "dom_", kDomination, 5, "ID_MAP_FILTER_CHALLENGETYPES_DOMINATION", "ID_MAP_HELPER_OL_COMP_DOMINATION", "Domination"}}};
inline const OwnGame* own_game(std::string_view name) {
    for (const auto& g : kOwnGames)
        if (name.starts_with(g.prefix)) return &g;
    return nullptr;
}
inline int list_type(std::string_view name, int net_type) { const auto* own = own_game(name); return own ? own->list_type() : net_type; }
inline bool is_contest(int type) { return type == 8 || type == 15; }

// TU3's names for unranked teams (0x82518288: "ID_UNRANKEDNAME_TEAM%d"): "Red Team" and "Blue Team"
inline constexpr std::array<const char*, 2> kNameIds{"ID_UNRANKEDNAME_TEAM1", "ID_UNRANKEDNAME_TEAM2"};

// A player's pick: 0 none, 1 red, 2 blue.
inline constexpr std::uint32_t kPickShift = 8, kPickMask = 0x0300;
inline std::uint32_t pick_flags(int pick) { return static_cast<std::uint32_t>(pick) << kPickShift & kPickMask; }
inline int pick_of_flags(std::uint32_t flags) { return static_cast<int>((flags & kPickMask) >> kPickShift) % 3; }
inline constexpr std::int32_t kVote = 0x7EA40; // the round's note, a team game having no votes: kVote + pick
inline int pick_of_vote(std::int32_t score) { return score > kVote && score <= kVote + 2 ? score - kVote : 0; }

// The team of each player (0 red, 1 blue) from their picks, in the round's player order: a pick is kept, the others fill the
// smaller team (red first), and neither team is empty with two players or more: the full one's last player goes over.
inline std::vector<int> teams_of(const std::vector<int>& picks) {
    std::vector<int> teams;
    std::array<int, 2> size{};
    for (const int pick : picks) {
        teams.push_back(pick - 1);
        if (pick) ++size[static_cast<std::size_t>(pick - 1)];
    }
    for (int& team : teams)
        if (team < 0) ++size[static_cast<std::size_t>(team = size[1] < size[0] ? 1 : 0)];
    if (teams.size() > 1 && (size[0] == 0 || size[1] == 0)) teams.back() = 1 - teams.back();
    return teams;
}

// What Online.OnlineChallengeComplete reports of a team game: every player's row and the two teams' own.
struct Report {
    struct Player { int index = 0, score = 0; float time = -1.f; bool ignored = false; }; // (Domination: the spots held, and the trick score for the time)
    struct Team { int rank = 1, score = 0; };
    std::vector<Player> players;
    std::array<Team, 2> teams;
};
// The team result screen of it (TU3 8270CDC8, then 825BD398 / 825BCE90): a team's rows by score, a row's place its player's among
// both teams (two players level across the teams share one). `type`: the eResultsLBType the script gives the teams' tables, 0 the
// points, 6 (a race) the points and the time, 13 (a contest) names alone, the teams' scores the rounds they won, 14 (Domination) the
// spots and the trick score; `one_up`: names alone, the team's score its letters. `not_counted`: ID_SCORE_NOT_COUNTED, around the
// score of a player outside his team's best (the bigger team's extra players). HOST: TU3's script marks the table's rows by player
// number (Results_SetPlayerScoreIgnored), so its mark lands on another row when the teams' players alternate; here it is the player's.
inline skate3::assets::EndChallengeTeams result_screen(const Report& report, int local, int type, bool one_up, const std::function<int(int)>& team_of,
                                                       const std::function<std::string(int)>& name_of, const std::array<std::string, 2>& team_names,
                                                       const std::string& not_counted = "({0:s})") {
    skate3::assets::EndChallengeTeams out;
    out.final_results = true;
    out.type = type;
    out.throwdown = one_up ? 1 : 0;
    std::array<std::vector<Report::Player>, 2> sides;
    for (const auto& p : report.players) sides[static_cast<std::size_t>(team_of(p.index))].push_back(p);
    for (auto& side : sides) std::stable_sort(side.begin(), side.end(), [](const auto& a, const auto& b) { return a.score > b.score; });
    std::array<std::size_t, 2> at{};
    const auto add = [&](std::size_t t, int place) {
        const auto& p = sides[t][at[t]];
        if (p.index == local) out.local_team = static_cast<int>(t), out.local_row = static_cast<int>(at[t]);
        ++at[t];
        out.teams[t].rows.push_back({"#" + std::to_string(place), "#" + name_of(p.index), p.score < 0 ? "ID_RACE_DNF" : skate3::assets::leaderboard_hud_value(0, p.score, 0.f),
                                     type == 14 ? skate3::assets::leaderboard_hud_value(0, static_cast<int>(p.time), 0.f)
                                     : p.time < 0.f ? "ID_RACE_DNF" : "#" + skate3::assets::HudHomScoringScreen::time_text(p.time)});
        if (auto& score = out.teams[t].rows.back()[2]; p.ignored && p.score >= 0) score = "#" + skate3::assets::fe_format(not_counted, {score.substr(1)});
        if (type == 13) out.teams[t].rows.back().resize(2);
    };
    for (int place = 1; at[0] < sides[0].size() || at[1] < sides[1].size();) {
        const bool red = at[0] < sides[0].size(), blue = at[1] < sides[1].size();
        const int ahead = !blue ? 1 : !red ? -1 : sides[0][at[0]].score - sides[1][at[1]].score;
        if (ahead >= 0) add(0, place);
        if (ahead <= 0) add(1, place);
        place += ahead == 0 ? 2 : 1;
    }
    for (std::size_t t = 0; t < 2; ++t) {
        out.teams[t].name = "#" + team_names[t];
        out.teams[t].place = report.teams[t].rank;
        out.teams[t].score = one_up ? "#" + std::to_string(report.teams[t].score) : skate3::assets::leaderboard_hud_value(0, report.teams[t].score, 0.f);
        out.teams[t].second = "#";
    }
    return out;
}
} // namespace online_teams
