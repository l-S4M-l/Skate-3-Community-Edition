#pragma once
// ==== tournament ==== The Rust port server's tournaments (its docs/online/tournaments.md): a double elimination bracket of
// one-against-one matches a game's host runs with its members. The server holds the bracket's rules and sends every member the
// whole of it at each change; here are the host's commands and that state. Only on a connection granted
// items::FEATURE_TOURNAMENT (ce_items.hpp): an older server has none, and nothing here is ever sent to it.
#include "skate3/online/crypto.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::online {

class Reader;

namespace tournament {

inline constexpr std::uint8_t TAG = 0xB0, REFUSED_TAG = 0xB1;
inline constexpr std::size_t MAX_ENTRANTS = 32;
inline constexpr std::size_t GROUPS = 14; // a bracket's rounds: 0..4 the winners', 5..12 the losers', 13 the grand final
inline constexpr std::uint8_t LOSERS = 5, GRAND_FINAL = 13, EVERY_GROUP = 0xff;
inline constexpr std::uint8_t NONE = 0xff;    // a seat no one takes, no winner, no current match, no champion
inline constexpr std::uint8_t PENDING = 0xfe; // a seat whose player earlier matches have yet to decide
inline constexpr std::uint8_t MAX_BEST_OF = 7;

// Why the server did not do what the host asked.
namespace refusal {
inline constexpr std::uint8_t OLD_GAME = 0, NOT_NOW = 1, TOO_FEW = 2, NO_CHALLENGE = 3, FULL = 4, MISSING = 5;
}

// What a match plays: the challenge (key 0 until the host picks one), the most games (odd), and the round every round of a 1-Up starts at
// (option::ROUND_LOCK; 0: each at its own).
struct Setting {
    std::uint8_t challenge_type = 4; // challenge::ONE_UP
    std::uint64_t challenge_key = 0;
    std::uint8_t best_of = 1;
    std::uint8_t round_lock = 0;
    bool operator==(const Setting&) const = default;
};
enum class Role : std::uint8_t { Player, Commentator, Watcher };
enum class Phase : std::uint8_t { Setup, Running, Done };
enum class Stage : std::uint8_t { Idle, Break, Waiting, Playing };

struct Person { // a member, or an entrant who has left the game (user id 0)
    std::uint8_t id = 0;
    std::uint64_t user_id = 0;
    Role role = Role::Watcher;
    std::string name;
};
struct Match {
    std::uint8_t group = 0;
    std::array<std::uint8_t, 2> seats{NONE, NONE}, wins{}; // seats: a person's id, NONE or PENDING
    std::uint8_t winner = NONE;                            // the seat
    bool forfeit = false;
    std::optional<Setting> setting; // its own instead of its round's
};
struct State {
    Phase phase = Phase::Setup;
    Stage stage = Stage::Idle;
    bool hold = false;
    std::uint32_t remaining = 0; // of the stage, in milliseconds, when it was sent
    std::uint8_t current = NONE, champion = NONE;
    std::vector<Person> people;
    std::vector<std::uint8_t> seeds; // the first round's seats
    std::array<Setting, GROUPS> settings{};
    std::vector<Match> matches;      // in the order they are played

    const Person* person(std::uint8_t id) const;
    const Person* user(std::uint64_t user_id) const;
    const Match* playing() const { return current < matches.size() ? &matches[current] : nullptr; }
    const Setting& setting(const Match& match) const { return match.setting ? *match.setting : settings[match.group]; }
    // A match no one plays: a player walks through it, or it has none.
    bool walkover(const Match& match) const { return match.winner == NONE && (match.seats[0] == NONE || match.seats[1] == NONE); }
    // "Winners Round 2", "Losers Final" ..., as this bracket's size has it.
    std::string round_name(std::uint8_t group) const;
};

// The state in a message's bytes after its tag (throws DecodeError).
State read_state(Reader& reader);

// The host's commands, each a whole client message.
Bytes open();
Bytes set_role(std::uint64_t user_id, Role role);
Bytes swap(std::uint8_t a, std::uint8_t b); // two seats of the first round
Bytes shuffle();
Bytes round(std::uint8_t group, const Setting& setting); // EVERY_GROUP: all of them
Bytes match(std::uint8_t index, const std::optional<Setting>& setting);
Bytes start(); // starts, goes on after a hold, or cuts a break short
Bytes hold();
Bytes award(std::uint8_t index, std::uint8_t side);
Bytes replay();
Bytes reset();

} // namespace tournament
} // namespace skate3::online
