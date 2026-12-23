// ==== tournament ==== See tournament.hpp.
#include "skate3/online/tournament.hpp"

#include "skate3/online/codec.hpp"
#include "skate3/online/protocol.hpp"

#include <algorithm>

namespace skate3::online::tournament {

namespace {

constexpr std::size_t max_people = MAX_MEMBERS + MAX_ENTRANTS, max_matches = 2 * MAX_ENTRANTS;

Setting read_setting(Reader& r) {
    Setting s;
    s.challenge_type = r.u8();
    s.challenge_key = r.u64();
    s.best_of = r.u8();
    s.round_lock = r.u8();
    if (s.challenge_type >= challenge::COUNT || s.best_of % 2 == 0 || s.best_of > MAX_BEST_OF || s.round_lock > option::MAX_ROUND_LOCK) throw DecodeError("tournament setting");
    return s;
}

void write_setting(Writer& w, const Setting& s) {
    w.u8(s.challenge_type);
    w.u64(s.challenge_key);
    w.u8(s.best_of);
    w.u8(s.round_lock);
}

template <class E>
E read_enum(Reader& r, E last) {
    const std::uint8_t code = r.u8();
    if (code > static_cast<std::uint8_t>(last)) throw DecodeError("tournament state");
    return static_cast<E>(code);
}

Writer command(std::uint8_t code) {
    Writer w;
    w.u8(TAG);
    w.u8(code);
    return w;
}

} // namespace

const Person* State::person(std::uint8_t id) const {
    const auto at = std::ranges::find(people, id, &Person::id);
    return at == people.end() ? nullptr : &*at;
}
const Person* State::user(std::uint64_t user_id) const {
    const auto at = std::ranges::find(people, user_id, &Person::user_id);
    return at == people.end() || !user_id ? nullptr : &*at;
}

std::string State::round_name(std::uint8_t group) const {
    if (group == GRAND_FINAL) return "Grand Final";
    const auto last = [&](std::uint8_t from, std::uint8_t to) { // the side's last round in this bracket
        std::uint8_t found = from;
        for (const Match& m : matches)
            if (m.group >= from && m.group < to) found = std::max(found, m.group);
        return found;
    };
    const bool losers = group >= LOSERS;
    const std::uint8_t from = losers ? LOSERS : 0, end = last(from, losers ? GRAND_FINAL : LOSERS);
    const std::string side = losers ? "Losers " : "Winners ";
    return group == end ? side + "Final" : side + "Round " + std::to_string(group - from + 1);
}

State read_state(Reader& r) {
    State s;
    s.phase = read_enum(r, Phase::Done);
    s.stage = read_enum(r, Stage::Playing);
    s.hold = r.boolean();
    s.remaining = r.u32();
    s.current = r.u8();
    s.champion = r.u8();
    for (std::size_t n = r.len(max_people); n > 0; --n) {
        Person p;
        p.id = r.u8();
        p.user_id = r.u64();
        p.role = read_enum(r, Role::Watcher);
        p.name = r.string(MAX_NAME);
        s.people.push_back(std::move(p));
    }
    const auto seeds = r.bytes(MAX_ENTRANTS);
    s.seeds.assign(seeds.begin(), seeds.end());
    for (Setting& setting : s.settings) setting = read_setting(r);
    for (std::size_t n = r.len(max_matches); n > 0; --n) {
        Match m;
        m.group = r.u8();
        if (m.group >= GROUPS) throw DecodeError("tournament round");
        for (auto& seat : m.seats) seat = r.u8();
        for (auto& wins : m.wins) wins = r.u8();
        m.winner = r.u8();
        if (m.winner > 1 && m.winner != NONE) throw DecodeError("tournament winner");
        m.forfeit = r.boolean();
        if (r.boolean()) m.setting = read_setting(r);
        s.matches.push_back(std::move(m));
    }
    return s;
}

Bytes open() { return command(0).take(); }
Bytes set_role(std::uint64_t user_id, Role role) {
    Writer w = command(1);
    w.u64(user_id);
    w.u8(static_cast<std::uint8_t>(role));
    return w.take();
}
Bytes swap(std::uint8_t a, std::uint8_t b) {
    Writer w = command(2);
    w.u8(a);
    w.u8(b);
    return w.take();
}
Bytes shuffle() { return command(3).take(); }
Bytes round(std::uint8_t group, const Setting& setting) {
    Writer w = command(4);
    w.u8(group);
    write_setting(w, setting);
    return w.take();
}
Bytes match(std::uint8_t index, const std::optional<Setting>& setting) {
    Writer w = command(5);
    w.u8(index);
    w.boolean(setting.has_value());
    if (setting) write_setting(w, *setting);
    return w.take();
}
Bytes start() { return command(6).take(); }
Bytes hold() { return command(7).take(); }
Bytes award(std::uint8_t index, std::uint8_t side) {
    Writer w = command(8);
    w.u8(index);
    w.u8(side);
    return w.take();
}
Bytes replay() { return command(9).take(); }
Bytes reset() { return command(10).take(); }

} // namespace skate3::online::tournament
