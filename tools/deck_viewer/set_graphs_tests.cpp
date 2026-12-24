// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 / 2 physics ==== The joined Skate 2 graphs from the player's own files (set_graphs.hpp): they bind, every transition has
// a target, both hosts know every operation on the board, and a few of Skate 2's own values are there. Skips without the files.
// Usage: skate3_set_graphs_tests ASSET_ROOT GAME_DATA_DIR
#include "set_graphs.hpp"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <optional>
#include <string_view>

using namespace skate3;
using namespace skate3::anim;

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (ok) return;
    ++failures;
    std::printf("FAIL %s\n", what);
}
// "OnBoard.InAir.Lateflip" from the root.
std::optional<std::size_t> state(const graph::LoadedGraph& g, std::string_view path) {
    std::size_t at = 0;
    while (!path.empty()) {
        const auto name = path.substr(0, path.find('.'));
        path.remove_prefix(std::min(path.size(), name.size() + 1));
        const auto& kids = g.binding.states[at].children;
        const auto found = std::ranges::find(kids, name, [&](std::size_t c) { return std::string_view(g.binding.states[c].name); });
        if (found == kids.end()) return std::nullopt;
        at = *found;
    }
    return at;
}
// The first number `key` an operation called `name` in the state has.
std::optional<float> number(const graph::LoadedGraph& g, std::string_view path, std::string_view name, std::string_view key) {
    if (const auto s = state(g, path))
        for (const auto id : g.binding.states[*s].behaviors)
            if (const auto& op = g.binding.operations[id]; op.name == name)
                if (const auto* a = graph::Attributes(g.source.elements[op.element].attributes).get(key)) return std::bit_cast<float>(a->float_bits);
    return std::nullopt;
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const std::filesystem::path root = argv[1], db = std::filesystem::path(argv[2]) / "big" / "db.big";
    if (!std::filesystem::exists(root / "private/stock/data/state/MotionGraph_OnBoard.stategraph") || !std::filesystem::exists(db) || !assets::find_skate2_data()) {
        std::printf("set graphs skipped: no stock graphs, db.big or Skate 2 copy\n");
        return 0;
    }
    try {
        const auto stock = StockGraphs::load(root), same = viewer::load_set_graphs(PhysicsSet::skate3, root);
        check(same.motion.source == stock.motion.source && same.action.source == stock.action.source, "skate3 is the stock graphs");

        const auto skate2 = viewer::load_set_graphs(PhysicsSet::skate2, root); // throws for a transition without a target
        const auto& motion = skate2.motion;
        check(motion.binding.states.size() < stock.motion.binding.states.size(), "fewer states than Skate 3");
        for (const char* gone : {"OnBoard.DarkSlideTrick", "OnBoard.InAir.DarkLateflip", "OnBoard.OnGroundDark"})
            check(!state(motion, gone), gone);
        for (const char* there : {"Mount", "Dismount", "WipeOut.PushOff", "OnBoard.Grinding.DroppingIn", "OnBoard.InAir.GrabsTweaks.FSGrab.BoardDismount.ToSuperman"})
            check(state(motion, there).has_value(), there);
        // One of Skate 2's own numbers per kind of change.
        check(number(motion, "OnBoard.OnGround.RidingIdle.Riding.KickTurn.Left", "PlayAnimation", "playBackSpeed") == 1.3f, "kickturn at 1.3");
        check(number(motion, "OnBoard.Land.Normal.Sketchy", "ChooseRandomLanding", "numlandings") == 5.0f, "sketchy landings: one of 5");

        const auto collections = StockCollections::load(db);
        const auto source = std::make_shared<const StockAnimation>(root);
        const auto unknown = [&](const StockGraphs& graphs) {
            SkaterAnimation skater(source, graphs, collections, motion::load_motion_settings(collections, source->metadata()), "",
                                   KeySampling::VbrBlockBoundary, graph::ControllerSemantics::Tu3Generated);
            auto list = skater.motion.capabilities.unsupported_operations;
            for (const auto& name : skater.action.capabilities.unsupported_operations) list.push_back(name);
            return list;
        };
        const auto before = unknown(stock);
        for (const auto& name : unknown(skate2))
            if (std::ranges::find(before, name) == before.end()) {
                ++failures;
                std::printf("FAIL no code for %s\n", name.c_str());
            }
        if (assets::find_skate1_data()) {
            const auto skate1 = viewer::load_set_graphs(PhysicsSet::skate1, root);
            for (const char* gone : {"OnBoard.DarkSlideTrick", "OnBoard.InAir.DarkLateflip", "OnBoard.OnGroundDark"}) check(!state(skate1.motion, gone), gone);
            check(state(skate1.motion, "WipeOut").has_value(), "Skate 1 falls in Skate 3's state");
            check(number(skate1.motion, "WipeOut", "Wipeout", "blendLean") == 0.075f, "and follows the body as fast as its own");
            for (const auto& name : unknown(skate1))
                if (std::ranges::find(before, name) == before.end()) {
                    ++failures;
                    std::printf("FAIL no code for Skate 1's %s\n", name.c_str());
                }
        } else std::printf("SKIP Skate 1's graphs: no copy (SKATE1_DATA)\n");
        std::printf("set graphs: %zu motion states (Skate 3 %zu), %zu action states (Skate 3 %zu)\n", motion.binding.states.size(),
                    stock.motion.binding.states.size(), skate2.action.binding.states.size(), stock.action.binding.states.size());
    } catch (const std::exception& e) {
        std::printf("FAIL %s\n", e.what());
        return 1;
    }
    std::printf(failures ? "set graphs: %d failures\n" : "set graphs: ok\n", failures);
    return failures ? 1 : 0;
}
