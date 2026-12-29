// ==== skate 1 / 2 physics ==== see older_graph.hpp. Which parts stay Skate 3's and why: research/SKATE2_PHYSICS.md section 1.
#include "skate3/anim/older_graph.hpp"

#include <algorithm>
#include <bit>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace skate3::anim::graph {
namespace {

bool is(const GraphElement& e, std::string_view tag) { return key_hash(e.tag) == key_hash(tag); }
// Attributes::text without building its map: the first record of a name wins there too. "" when there is none.
std::string_view text(const GraphElement& e, std::string_view key) {
    const auto at = std::ranges::find(e.attributes, key_hash(key), [](const GraphAttribute& a) { return key_hash(a.name); });
    return at == e.attributes.end() ? std::string_view{} : std::string_view(at->text);
}
bool one_of(std::string_view value, std::initializer_list<std::string_view> list) { return std::ranges::find(list, value) != list.end(); }

void set(GraphElement& e, std::string_view key, std::string value, float number = 0.0f, bool flag = false) {
    const auto at = std::ranges::find(e.attributes, key_hash(key), [](const GraphAttribute& a) { return key_hash(a.name); });
    auto& a = at != e.attributes.end() ? *at : e.attributes.emplace_back();
    a = {std::string(key), std::move(value), std::bit_cast<std::uint32_t>(number), static_cast<std::uint8_t>(flag)};
}

// The first name of a transition's target says where it leads: these leave the board, in Skate 3 and in Skate 2.
bool leaves_board(const GraphElement& transition, bool stock) {
    const auto target = text(transition, "target");
    const auto first = target.substr(0, target.find('.'));
    return stock ? one_of(first, {"Dismount", "OffBoard"}) : one_of(first, {"OffBoard", "Motion"});
}

// Skate 2 calls the way between two no-hands airs "Dismount", which Skate 3 has as a state of the whole graph.
void rename_dismount(GraphElement& e, std::string_view key) {
    const std::string path(text(e, key));
    std::string out;
    for (std::size_t from = 0; from <= path.size();) {
        const auto end = std::min(path.find('.', from), path.size());
        const auto name = path.substr(from, end - from);
        if (from) out += '.';
        out += name == "Dismount" ? "BoardDismount" : name;
        from = end + 1;
    }
    if (out != path) set(e, key, out);
}

// States that are part of getting off or on the board, so Skate 3's whole.
bool stays_stock(std::string_view state) { return one_of(state, {"ToOffBoard", "DroppingIn"}); }

// All an older state gets from Skate 3's: the stick in a grind and a spin, which the physics here reads and Skate 1's graph does not hand on.
bool stick_input(const GraphElement& behaviour) {
    return one_of(text(behaviour, "attr"), {"PhysGrindTranslation", "PhysGrindStabilityNudge", "PhysGrindUpDown", "PhysBodySpin"});
}

// Clips of Skate 2's OffBoard bank go by their own prefix (kOlderClips): Skate 3 has some of the names with other motion.
bool off_board_clip(std::string_view name) {
    return (name.starts_with("OFB_") && !name.starts_with("OFB_FOOTPLANT_")) || name.starts_with("B_OFB_") || name.starts_with("MVOBJ_") ||
           one_of(name, {"AIR_LF", "AIR_RF", "ONB_AIR_TO_OFB_AIR", "RunSequence"});
}

struct Join {
    const StateGraph& stock;
    const StateGraph& older;
    bool off_board{};
    StateGraph out;

    std::size_t add(const GraphElement& e) {
        out.elements.push_back({e.source_offset, e.tag, e.attributes, {}});
        return out.elements.size() - 1;
    }
    void child(std::size_t parent, std::size_t id) { out.elements[parent].children.push_back(id); }

    std::size_t copy(const StateGraph& from, std::size_t i) {
        const auto id = add(from.elements[i]);
        if (off_board && &from == &older && is(from.elements[i], "behaviour") && text(from.elements[i], "name") == "PlayAnimation")
            for (const auto* key : {"anim", "noBoardAnim"})
                if (const auto clip = text(from.elements[i], key); off_board_clip(clip)) set(out.elements[id], key, "2:" + std::string(clip));
        for (const auto c : from.elements[i].children) child(id, copy(from, c));
        return id;
    }

    static std::optional<std::size_t> find(const StateGraph& graph, std::optional<std::size_t> parent, std::string_view tag, std::string_view name) {
        if (parent)
            for (const auto c : graph.elements[*parent].children)
                if (is(graph.elements[c], tag) && text(graph.elements[c], "name") == name) return c;
        return std::nullopt;
    }

    std::size_t behaviour(std::size_t o, std::optional<std::size_t> s) {
        const auto id = copy(older, o);
        auto& e = out.elements[id];
        const auto name = text(older.elements[o], "name");
        if (name == "ChooseRandomSketchyLanding") { // S2 82AB2250 takes a random number modulo 5
            set(e, "name", "ChooseRandomLanding");
            set(e, "numlandings", "5", 5.0f);
        } else if (name == "PlayAnimation") {
            // Postures are Skate 3's: a state both games have keeps Skate 3's answer, one only the older game has gets none.
            const auto play = find(stock, s, "behaviour", name);
            if (!play) set(e, "applyPosture", "false");
            else if (const auto* a = Attributes(stock.elements[*play].attributes).get("applyPosture")) set(e, "applyPosture", a->text, 0.0f, a->boolean_byte != 0);
        }
        return id;
    }

    std::size_t on_board(std::size_t o, std::optional<std::size_t> s) {
        const auto id = add(older.elements[o]);
        if (!off_board) rename_dismount(out.elements[id], "name");
        bool left = off_board; // its own ways off the board stay
        const auto leave = [&] {
            if (s && !left)
                for (const auto c : stock.elements[*s].children)
                    if (is(stock.elements[c], "transition") && leaves_board(stock.elements[c], true)) child(id, copy(stock, c));
            left = true;
        };
        for (const auto c : older.elements[o].children) {
            const auto& e = older.elements[c];
            if (is(e, "state")) {
                const auto name = text(e, "name");
                const auto same = find(stock, s, "state", name);
                child(id, same && stays_stock(name) && !off_board ? copy(stock, *same) : on_board(c, same));
            } else if (is(e, "transition") && leaves_board(e, false) && !off_board) {
                leave();
            } else if (is(e, "transition")) {
                const auto t = copy(older, c);
                if (!off_board) rename_dismount(out.elements[t], "target");
                child(id, t);
            } else {
                child(id, is(e, "behaviour") ? behaviour(c, s) : copy(older, c));
            }
        }
        leave();
        if (!s) return id;
        for (const auto c : stock.elements[*s].children) {
            const auto& e = stock.elements[c];
            const auto name = text(e, "name");
            const auto same = [&](std::size_t mine) { return text(older.elements[mine], "attr") == text(e, "attr"); };
            if (is(e, "behaviour") ? stick_input(e) && std::ranges::none_of(older.elements[o].children, same)
                                   : is(e, "state") && stays_stock(name) && !off_board && !find(older, o, "state", name))
                child(id, copy(stock, c));
        }
        return id;
    }

    // Skate 3's graph down to its OnBoard state. `o`: the older graph's state that `i` is in both.
    std::size_t whole(std::size_t i, std::size_t stock_root, std::size_t older_root, std::optional<std::size_t> o) {
        if (i == stock_root) return on_board(older_root, stock_root);
        const auto id = add(stock.elements[i]);
        // Skate 3 leaves OnBoardGeneral for the air as soon as he is off his board there, Skate 2 only when he runs out of a fall.
        const bool their_ways = off_board && text(stock.elements[i], "name") == "OnBoardGeneral";
        if (their_ways)
            for (const auto c : older.elements[o.value()].children)
                if (is(older.elements[c], "transition")) child(id, copy(older, c));
        for (const auto c : stock.elements[i].children) {
            if (their_ways && is(stock.elements[c], "transition")) continue;
            // The time without input: Skate 3 counts it everywhere, the older games only on the board and in their own ForceBrake.
            if (i == 0 && text(stock.elements[c], "attr") == "NoInput") continue;
            const auto name = is(stock.elements[c], "state") ? text(stock.elements[c], "name") : std::string_view{};
            const auto same = find(older, o, "state", name);
            if (off_board && one_of(name, {"Mount", "Dismount"})) continue; // Skate 2 has these below OffBoard
            const bool theirs = (i == 0 && name == "ForceBrake") ||
                                (off_board && one_of(name, {"OffBoard", "TeleportOffBoard", "TransToOffBoard", "TransitioningToOffBoard",
                                                            "TransToOnBoard", "TransitioningToOnBoard"}));
            if (theirs && !same) throw GraphError("a graph has no " + std::string(name) + " state");
            child(id, theirs ? copy(older, *same) : whole(c, stock_root, older_root, same));
        }
        return id;
    }
};

std::size_t on_board_root(const StateGraph& graph) {
    if (graph.elements.empty()) throw GraphError("a graph is empty");
    // MotionGraph: OnBoard. ActionGraph: OnBoardGeneral.OnBoard.
    const auto found = Join::find(graph, 0, "state", "OnBoard");
    const auto inner = found ? found : Join::find(graph, Join::find(graph, 0, "state", "OnBoardGeneral"), "state", "OnBoard");
    if (!inner) throw GraphError("a graph has no OnBoard state");
    return *inner;
}

} // namespace

StateGraph with_older_on_board(const StateGraph& stock, const StateGraph& older, bool off_board) {
    Join join{stock, older, off_board, {}};
    join.out.elements.reserve(stock.elements.size());
    (void)join.whole(0, on_board_root(stock), on_board_root(older), 0);
    // After a fall the limp body settles into its pose as slowly as the older game says; the clips are the same.
    for (const auto& e : older.elements)
        if (text(e, "name") == "PlayWipeoutRecoverAnim")
            if (const auto* time = Attributes(e.attributes).get("transTime"))
                for (auto& mine : join.out.elements)
                    if (text(mine, "anim") == "SS_WIPEOUT_RECOVER") set(mine, "time", time->text, std::bit_cast<float>(time->float_bits));
    return std::move(join.out);
}

} // namespace skate3::anim::graph
