// ==== online turns kept ==== (research/ONLINE.md "Turns kept when somebody leaves") Who gets each turn of an online 1-Up / Spot
// Battle on TU3's own graphs when players leave, join or come back in play: played headless through the online graph's wrappers
// and the wire's codecs, loaded again for a joiner as the server does, with the leave and the join swept over the game's ticks.
// The rule: nobody goes twice while somebody who was there all along waits; in a 1-Up a player is out of it only with every
// letter, and when the round's leader leaves, the round starts again (TU3's rule: every turn is to come again) at the player who was
// cut short; in a Spot Battle every player who is there has one turn a round, and the script knows the last one. With Online.KeepTurns false (a round an older game is
// in) the same sweep must find faults: it can see them.
// usage: skate3_online_turns_tests <db.big> [step in ticks] [first tick]
#include "../deck_viewer/online_one_up_carry.hpp"
#include "skate3/missions/challenge_data.hpp"
#include "skate3/missions/challenge_natives.hpp"
#include "skate3/missions/challenge_runtime.hpp"
#include "skate3/missions/skate2_challenge.hpp"
#include "skate3/online/protocol.hpp"

#include <algorithm>
#include <iostream>
#include <map>
#include <set>
#include <utility>

using namespace skate3::missions;
namespace net = skate3::online;
using V = ChallengeValue;
using Out = std::vector<V>;
using In = std::span<const V>;

namespace {
int number_of(const V* v) { return v && v->kind == V::Kind::Number ? static_cast<int>(v->n) : -999; }
int number_of(const std::optional<V>& v) { return v ? number_of(&*v) : -999; }

struct Event { int tick; std::uint64_t user; bool joins; };
struct Case {
    int players = 4, first = 1; // the player the battle's rounds start at (Random.GetRandomNumber)
    int leader = 0;             // 1-Up: 0 every run beats the one before (nobody is ever out); else the player nobody beats
    bool keep = true;
    std::vector<Event> events;
};
struct Run { std::uint64_t user; int round, began; bool counts = true, last = false; };
struct Game { std::vector<Run> runs; std::map<int, int> ended; /* a battle's round: the tick the next one began */ std::map<std::uint64_t, int> from, to /* left, or out of the 1-Up */; std::string problem, text; int ticks = 0; bool over = false; };

struct Challenge {
    ChallengeDatabase::Challenge record;
    ChallengeGraphCode graph;
    std::shared_ptr<const ChallengeDataProvider> data;
    bool one_up = false;
};

Game play(const Challenge& ch, const Case& c) {
    Game out;
    std::vector<std::uint64_t> users;
    for (int i = 1; i <= c.players; ++i) out.from[users.emplace_back(static_cast<std::uint64_t>(i))] = 0;
    std::vector<std::uint64_t> waiting;
    std::vector<std::uint8_t> carried;
    std::size_t next_event = 0, settled = 2 * users.size() + 3; // a 1-Up is followed two times round after the last event
    const std::string run_state = ch.one_up ? "perform_run" : "challenge_running";
    const auto fault = [&](const std::string& what) { if (out.problem.empty()) out.problem = what + " at tick " + std::to_string(out.ticks); };
    while (!out.over && out.problem.empty()) {
        HeadlessPartyGame game(static_cast<int>(users.size()));
        game.self = ch.data;
        game.online_mode = true;
        ChallengeRuntime rt(ch.graph, ch.data, ch.record.key);
        ChallengeContext ctx;
        ctx.game_mode = 5;
        ctx.challenge_name = ch.record.name;
        ctx.challenge_type = ch.record.type;
        game.context = &ctx;
        register_challenge_natives(rt, game, ctx);
        std::set<int> gone;
        std::optional<V> restore;
        std::optional<std::vector<std::uint8_t>> handed;
        if (!carried.empty() && ch.one_up) {
            if (const auto state = net::decode_one_up_carry(carried, users)) restore = online_challenge::one_up_carry_to_script(*state);
        } else if (!carried.empty()) {
            if (const auto state = net::decode_carry(carried, users)) { // as online_challenge.hpp carry_value
                V root = V::table(), order = V::table(), ranking = V::table(), score = V::table(), bonus = V::table();
                for (const auto i : state->order) order.items.push_back(V::number(i + 1));
                score.items.assign(state->ranking.size(), V::number(0));
                bonus.items.assign(state->ranking.size(), V::boolean(false));
                for (const auto& r : state->ranking) {
                    ranking.items.push_back(V::number(r.player + 1));
                    score.items[static_cast<std::size_t>(r.player)] = V::number(r.score);
                }
                restore = root.set("Round", V::number(state->round)).set("Played", V::number(state->played)).set("Order", order).set("Ranking", ranking).set("Score", score).set("Bonus", bonus);
            }
        }
        if (!carried.empty() && !restore) fault("the carried state does not read");
        carried.clear();
        const auto hold = [&](ChallengeRuntime&, In) -> Out { return {V::number(handed ? 1 : waiting.empty() ? 0 : 2)}; };
        rt.add_native("Online", "KeepTurns", [&](ChallengeRuntime&, In) -> Out { return {V::boolean(c.keep)}; });
        double line = 0; // the last one landed
        rt.add_native("Trick", "GetCompletedSequenceScore", [&](ChallengeRuntime&, In) -> Out { return {V::number(line)}; });
        rt.add_native("Online", "RoundLock", [](ChallengeRuntime&, In) -> Out { return {V::number(0)}; });
        rt.add_native("Online", "IsPlayerDisconnected", [&](ChallengeRuntime&, In a) -> Out { return {V::boolean(!a.empty() && gone.contains(number_of(&a[0])))}; });
        rt.add_native("Random", "GetRandomNumber", [&](ChallengeRuntime&, In a) -> Out { return {V::number(std::min(c.first, a.empty() ? 1 : number_of(&a[0])))}; });
        rt.add_native("Online", "HasCarry", [&](ChallengeRuntime&, In) -> Out { return {V::boolean(restore.has_value())}; });
        rt.add_native("Online", "TakeCarry", [&](ChallengeRuntime&, In) -> Out {
            Out taken;
            if (restore) taken.push_back(std::move(*restore));
            restore.reset();
            return taken;
        });
        rt.add_native("Online", "SpotBattleHold", hold);
        rt.add_native("Online", "OneUpHold", hold);
        rt.add_native("Online", "OneUpCarry", [&](ChallengeRuntime&, In a) -> Out {
            if (const auto state = a.empty() ? std::nullopt : online_challenge::one_up_carry_from_script(a[0], static_cast<int>(users.size()))) handed = net::encode_one_up_carry(*state, users);
            return {V::boolean(handed.has_value())};
        });
        rt.add_native("Online", "SpotBattleCarry", [&](ChallengeRuntime&, In a) -> Out { // as online_challenge.hpp spot_battle_carry
            net::SpotBattleCarry state;
            state.round = number_of(a[0].get("Round"));
            state.played = number_of(a[0].get("Played"));
            for (const V& i : a[0].get("Order")->items) state.order.push_back(number_of(&i));
            for (const V& e : a[0].get("Ranking")->items) state.ranking.push_back({number_of(&e.items[0]), number_of(&e.items[1]), e.items[2].truthy()});
            handed = net::encode_carry(state, users);
            return {};
        });
        rt.start();
        std::string state;
        int in_state = 0, turn = -1, since_run = 0;
        std::uint64_t cut = 0; // the player whose run the leader's leave ended
        for (int f = 0; !handed && !out.over && out.problem.empty(); ++f, ++out.ticks, ++in_state) {
            for (; next_event < c.events.size() && c.events[next_event].tick <= out.ticks; ++next_event) {
                const Event& e = c.events[next_event];
                const auto at = std::find(users.begin(), users.end(), e.user);
                if (e.joins) {
                    waiting.push_back(e.user);
                    out.text += " (" + std::to_string(e.user) + " waits)";
                } else if (at != users.end() && !gone.contains(static_cast<int>(at - users.begin()))) {
                    const int id = static_cast<int>(at - users.begin());
                    gone.insert(id);
                    out.to[e.user] = out.ticks;
                    rt.post("playerdisconnected", V::table().set("PlayerIndex", V::number(id)).set("PlayerID", V::number(id)));
                    if (c.keep) rt.pump(); // as online_challenge.hpp next_tick
                    out.text += " (" + std::to_string(e.user) + " leaves in " + state + ")";
                }
            }
            // the clock runs fast: four ticks' timers a tick, forty once a run has its line
            for (int k = state == run_state && in_state > 60 ? 39 : 3; k > 0; --k) rt.advance_timers();
            game.frame(rt, f);
            rt.tick();
            for (const auto& l : rt.take_log())
                if (l.starts_with("ERROR") || l.starts_with("MISSING")) fault(l);
            game.take_log();
            if (rt.failed()) fault("the script failed");
            if (rt.state() != state) {
                if (state == run_state && rt.state() == "special_disconnected" && !gone.contains(turn)) cut = out.runs.back().user;
                if (state == "special_disconnected" && rt.state() == "setup_run") // the round's leader left: it starts again
                    for (Run& r : out.runs) r.counts = false;
                state = rt.state();
                in_state = 0;
                if (const int round = ch.one_up ? 0 : number_of(rt.var("CurrentRound", 1)); round > 1) out.ended.try_emplace(round - 1, out.ticks);
                if (state == run_state) {
                    since_run = 0;
                    if (ch.one_up) turn = game.turns_named.empty() ? -1 : game.turns_named.back();
                    else {
                        const auto order = rt.var("PlayerOrderMap", 2);
                        const int at = number_of(rt.var("CurrentPlayerIndex", 1));
                        turn = order && at >= 1 && at <= static_cast<int>(order->items.size()) ? number_of(&order->items[static_cast<std::size_t>(at - 1)]) - 1 : -1;
                    }
                    if (turn < 0 || turn >= static_cast<int>(users.size()) || gone.contains(turn)) { fault("a turn nobody can take"); break; }
                    const std::uint64_t again = std::exchange(cut, 0);
                    if (again && again != users[static_cast<std::size_t>(turn)] && !out.to.contains(again)) fault(std::to_string(again) + " was cut short and does not go again");
                    const int round = ch.one_up ? 0 : number_of(rt.var("CurrentRound", 1));
                    out.runs.push_back({users[static_cast<std::size_t>(turn)], round, out.ticks});
                    if (const auto last = rt.var("LastRun", 1); last && last->truthy()) out.runs.back().last = true;
                    out.text += " " + (round ? "r" + std::to_string(round) + ":" : std::string()) + std::to_string(users[static_cast<std::size_t>(turn)]);
                    if (ch.one_up) { // out of the 1-Up: those with every letter, and those who left
                        const auto rows = rt.var("Competitor", 3), alive = rt.var("NonEliminatedPlayers", 2);
                        const int letters = number_of(rt.var("MaxLetters", 1));
                        for (int i = 0; rows && alive && i < static_cast<int>(rows->items.size()); ++i) {
                            const bool in = std::any_of(alive->items.begin(), alive->items.end(), [&](const V& p) { return number_of(&p) == i + 1; });
                            if (!in) out.to.try_emplace(users[static_cast<std::size_t>(i)], out.ticks);
                            if (in != (!gone.contains(i) && number_of(rows->items[static_cast<std::size_t>(i)].get("NumLetters")) < letters))
                                fault("player " + std::to_string(users[static_cast<std::size_t>(i)]) + (in ? " is still in the 1-Up" : " is out of the 1-Up with letters left"));
                        }
                    }
                }
            }
            if (state == run_state && in_state == 60 && !gone.contains(turn)) {
                const double runs = static_cast<double>(out.runs.size());
                line = c.leader == 0 ? 5000.0 + 10.0 * runs : users[static_cast<std::size_t>(turn)] == static_cast<std::uint64_t>(c.leader) ? 9000.0 - runs : 5000.0 - runs;
                challenge_sequence_complete(rt, ctx, turn, line, false);
            }
            if (out.runs.size() > 60) fault("no end");
            if (++since_run > 2000) fault("no turn for 2000 ticks, in " + state);
            if (next_event < c.events.size()) settled = out.runs.size() + 2 * users.size() + 3;
            out.over = game.finished() || state == "challenge_finished" || state == "complete" || (ch.one_up && c.leader == 0 && out.runs.size() >= settled);
        }
        if (!handed) break;
        // the server loads it again: the players still in it, a joiner in the lowest free place
        std::vector<std::uint64_t> next;
        for (std::size_t i = 0; i < users.size(); ++i) {
            if (!gone.contains(static_cast<int>(i))) next.push_back(users[i]);
            else if (!waiting.empty()) { next.push_back(waiting.front()); waiting.erase(waiting.begin()); }
        }
        next.insert(next.end(), waiting.begin(), waiting.end());
        waiting.clear();
        for (const auto user : next) out.from.try_emplace(user, out.ticks);
        users = next;
        carried = *handed;
        out.text += " [loaded again]";
    }
    return out;
}

// the rule (top of this file) over the turns a game gave
std::string unfair(const Game& g, bool one_up) {
    if (!g.problem.empty()) return g.problem;
    const auto there = [&](std::uint64_t user, int a, int b) { return g.from.at(user) <= a && (!g.to.contains(user) || g.to.at(user) > b); };
    for (std::size_t i = 0; i < g.runs.size(); ++i)
        for (std::size_t j = i; j-- > 0;) {
            if (g.runs[j].user != g.runs[i].user) continue;
            if (g.from.at(g.runs[i].user) > 0) break; // (a joiner goes before the round's leader, then in their own place: once out of step)
            if (!g.runs[j].counts) break;
            for (const auto& [user, _] : g.from)
                if (user != g.runs[i].user && there(user, g.runs[j].began, g.runs[i].began) &&
                    std::none_of(g.runs.begin() + static_cast<std::ptrdiff_t>(j), g.runs.begin() + static_cast<std::ptrdiff_t>(i), [&](const Run& r) { return r.user == user; }))
                    return std::to_string(g.runs[i].user) + " goes again before " + std::to_string(user);
            break;
        }
    if (!one_up && g.over && !g.runs.back().last && std::none_of(g.to.begin(), g.to.end(), [&](const auto& left) { return left.second >= g.runs.back().began; }))
        return "the battle does not know its last run";
    if (!one_up && g.over)
        for (int round = 1; round <= g.runs.back().round; ++round) {
            const int last = g.ended.contains(round) ? g.ended.at(round) : g.ticks;
            std::map<std::uint64_t, int> turns;
            for (const auto& r : g.runs)
                if (r.round == round) ++turns[r.user];
            for (const auto& [user, from] : g.from)
                if (from < last && !(g.to.contains(user) && g.to.at(user) <= last) && turns[user] != 1) return std::to_string(user) + " has " + std::to_string(turns[user]) + " turns in round " + std::to_string(round);
        }
    return {};
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 2) { std::cerr << "usage: skate3_online_turns_tests <db.big> [step in ticks] [first tick]\n"; return 2; }
    const int step = argc > 2 ? std::max(1, std::atoi(argv[2])) : 97, start = argc > 3 ? std::atoi(argv[3]) : 1;
    const ChallengeDatabase db(argv[1], {});
    int bad = 0;
    for (const char* name : {"1up_univ_01", "ots_univ_01_ol"}) {
        const auto record = db.challenge(name);
        if (!record) { std::cout << "ONLINE_TURNS FAIL no challenge " << name << '\n'; return 1; }
        const bool one_up = record->type == 32;
        const auto graph = one_up ? one_up_online_graph(db.graph(*record)) : spot_battle_online_graph(db.graph(*record));
        if (!graph) { std::cout << "ONLINE_TURNS FAIL no online graph for " << name << '\n'; return 1; }
        const Challenge ch{*record, *graph, db.data(*record), one_up};
        for (const bool keep : {true, false}) {
            int games = 0, faults = 0, shown = 0;
            const auto check = [&](const Case& c) {
                const Game g = play(ch, c);
                ++games;
                const std::string why = unfair(g, one_up);
                if (why.empty()) return;
                ++faults;
                if (keep && shown++ < 12) std::cout << "  " << name << " (" << c.players << " players, first " << c.first << (c.leader ? ", nobody beats " + std::to_string(c.leader) : std::string()) << "): " << why << ":" << g.text << std::endl;
            };
            for (const int players : {3, 4})
                for (int variant = 1; variant <= (one_up ? 3 : players); ++variant) { // 1-Up: who leads; Spot Battle: the first player
                    Case base{.players = players, .first = one_up ? 1 : variant, .leader = one_up ? variant - 1 : 0, .keep = keep};
                    check(base);
                    const Game plain = play(ch, base);
                    const int until = plain.runs[std::min(plain.runs.size() - 1, static_cast<std::size_t>(players) + 1)].began; // past the first round
                    for (int tick = start; tick < until; tick += step) {
                        Case c = base;
                        c.events = {{tick, 9, true}};
                        check(c);
                        for (int user = 2; user <= players; ++user) { // (player 1 is this console's own)
                            c.events = {{tick, static_cast<std::uint64_t>(user), false}};
                            check(c);
                            c.events = {{tick, static_cast<std::uint64_t>(user), false}, {tick + 40, 9, true}};
                            check(c);
                            if (players == 4) { // a second one soon after
                                c.events.insert(c.events.begin() + 1, {tick + tick % 90, static_cast<std::uint64_t>(user == 4 ? 2 : user + 1), false});
                                std::stable_sort(c.events.begin(), c.events.end(), [](const Event& a, const Event& e) { return a.tick < e.tick; });
                                check(c);
                            }
                        }
                    }
                }
            std::cout << "ONLINE_TURNS " << name << (keep ? "" : ", an older game in the round") << ": " << games << " games, " << faults << " unfair" << std::endl;
            if (keep ? faults != 0 : faults == 0) ++bad;
        }
    }
    std::cout << "ONLINE_TURNS " << (bad ? "FAILED" : "OK") << '\n';
    return bad ? 1 : 0;
}
