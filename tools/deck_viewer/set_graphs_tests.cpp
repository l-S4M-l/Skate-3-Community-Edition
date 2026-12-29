// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 / 2 physics ==== The joined Skate 2 graphs from the player's own files (set_graphs.hpp): they bind, every transition has
// a target, both hosts know every operation on the board, and a few of Skate 2's own values are there. Skips without the files.
// Usage: skate3_set_graphs_tests ASSET_ROOT GAME_DATA_DIR
#include "riding_reference.hpp"
#include "set_graphs.hpp"
#include "skate1_ground.hpp"
#include "skate3/anim/motion/gesture.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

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
// How often each operation stands in the states on the board: nothing of Skate 3's may slip into the older game's. Two states that nothing
// leads to on Skate 1's set are Skate 3's whole.
std::map<std::string, int> on_board_operations(const graph::StateGraph& g, bool skate1 = false) {
    std::map<std::string, int> out;
    const auto name = [&](std::size_t i) { return std::string(graph::Attributes(g.elements[i].attributes).text("name").value_or("")); };
    const auto count = [&](const auto& self, std::size_t i) -> void {
        for (const auto c : g.elements[i].children) {
            if (g.elements[c].tag == "behaviour") ++out[name(c)];
            if (g.elements[c].tag == "state" && !(skate1 && (name(c) == "ToOffBoard" || name(c) == "DroppingIn"))) self(self, c);
        }
    };
    for (const auto c : g.elements[0].children)
        if (g.elements[c].tag == "state" && name(c) == "OnBoard") count(count, c);
    return out;
}
// The states that note whether the player gives no input: what counts towards rolling out and the brake after ten seconds.
std::string notes_no_input(const graph::LoadedGraph& g) {
    std::string out;
    for (const auto& s : g.binding.states)
        for (const auto id : s.behaviors)
            if (graph::Attributes(g.source.elements[g.binding.operations[id].element].attributes).text("attr") == "NoInput") out += s.name + " ";
    return out;
}
// How many transitions lead from a state on the board (riding, tricks, falls, the way back after one) to one off it.
int ways_off_the_board(const graph::LoadedGraph& g) {
    const auto on_foot = [&](std::size_t at) {
        std::string path;
        for (std::optional<std::size_t> s = at; g.binding.states[*s].parent; s = g.binding.states[*s].parent) path = g.binding.states[*s].name + "." + path;
        return std::ranges::any_of(std::array{"Mount.", "Dismount.", "OffBoard.", "DebugAnimations.", "OnBoardGeneral.T"}, [&](const char* off) { return path.starts_with(off); });
    };
    return static_cast<int>(std::ranges::count_if(g.binding.transitions, [&](const auto& t) {
        // The action graph's OnBoardGeneral only follows the physics, which has already left the board.
        return t.target && t.enabled && !on_foot(t.owner) && g.binding.states[t.owner].name != "OnBoardGeneral" && on_foot(*t.target);
    }));
}
// The action states ("Action.OnBoardGeneral.OnBoard...") a skater rolling at 8 m/s without input is in, `idle` seconds after his last one. The tick's
// producers stand at their resets, as in animation/host/tests/skater_animation_smoke.cpp.
std::string rolling_state(const std::shared_ptr<const StockAnimation>& source, const StockGraphs& graphs, const StockCollections& data, float idle) {
    SkaterAnimation skater(source, graphs, data, motion::load_motion_settings(data, source->metadata()), "");
    skater.evaluate_initial_pose();
    AdditionalResetFields reset{};
    for (int tick = 0; tick < 30; ++tick) {
        auto& m = skater.motion;
        m.score_packet = {};
        m.manual_exit = false;
        m.deck_yaw_pitch = std::array<float, 2>{};
        m.offboard_cadence_phase = 0.f;
        m.offboard_locomotion_state = 0u;
        m.ground_slope_type = 0u;
        m.biped_ground_thin = false;
        skater.action.dropping_in = false;
        m.toggle_board_physical.emplace();
        m.runout_physical.emplace();
        m.wipeout_physical.emplace();
        m.landing_physical.emplace();
        m.prelanding_physical.emplace();
        m.air_leg_physical.emplace();
        skater.action.physical_conditions.emplace();
        skater.action.physical_conditions->state = 100;
        m.gameplay_conditions.emplace();
        m.gameplay_conditions->state = 100;
        m.gameplay_conditions->wheel_contact = true;
        m.gameplay_conditions->time_to_skitch = 1000.f;
        skater.action.gameplay_conditions = m.gameplay_conditions;
        m.native_physical.emplace();
        m.bump_acceleration = std::array<float, 4>{};
        m.gesture_physical.emplace();
        m.shove_physical.emplace();
        m.grind_physical.emplace();
        m.grind_conditions.emplace();
        m.riding_conditions.emplace();
        AnimationPhysical physical{};
        physical.conditions.speeds.emplace();
        physical.conditions.speeds->speed = physical.conditions.speeds->forward_speed = 8.f;
        physical.conditions.physical_state.emplace();
        physical.conditions.physical_state->category = 1;
        physical.body_tilt.filtered_category = 1;
        physical.fakie.category = 1;
        physical.fakie.grind_state = 100;
        physical.conditions.time_since_last_input = idle;
        physical.conditions.mirrored = skater.state.mirrored();
        physical.conditions.riding_fakie = skater.state.fakie();
        physical.conditions.push_brake.emplace();
        physical.board_present = true;
        skater.advance(graphs, 1.f / 60.f, {}, physical, reset);
    }
    std::string path;
    for (auto at = skater.action_controller.frame.current; at; at = graphs.action.binding.states[*at].parent)
        path = graphs.action.binding.states[*at].name + "." + path;
    return path;
}
// Up a wall that gets 2 degrees steeper every tick, at 5 m/s, the body straight over the board: how far the skater leans (degrees) after 20 ticks.
// `skater`: the body's place over the board turns with the skater's own frame of the tick before (Skate 2 829A0380), else with the deck.
float lean_up_a_wall(const StockCollections& data, bool skater) {
    namespace ref = viewer::reference;
    const auto settings = ref::GroundOrientationSettings::load(data);
    ref::GroundOrientation reckoning(settings);
    ref::ReckoningFrames frames;
    for (int tick = 1; tick <= 20; ++tick) {
        const float angle = 0.0349066f * static_cast<float>(tick);
        ref::GroundOrientationInput in;
        in.ground_normal = in.dynamic_up = in.board_up = {0.f, std::cos(angle), -std::sin(angle), 0.f};
        in.board_forward = in.effective_board_forward = frames.heading = {0.f, std::sin(angle), std::cos(angle), 0.f};
        in.com_to_deck = skater ? viewer::skate1::com_to_deck(frames.system, {0.f, 0.8f, 0.f, 0.f}, {}) : ref::scale(in.board_up, 0.8f);
        in.speed = in.deck_angle_curve_input = 5.f;
        in.wheel_contact_count = 4;
        in.previous_reckoning_right = frames.system[0];
        reckoning.update(settings, in);
        frames.calculate_transform(reckoning.up, reckoning.ground_normal);
    }
    return std::atan2(-reckoning.up[2], reckoning.up[1]) * 57.29578f;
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
        // Skate 2 has the first two below OffBoard, and nobody drops in from the coping.
        for (const char* gone : {"Mount", "Dismount", "OnBoard.Grinding.DroppingIn"}) check(!state(motion, gone), gone);
        for (const char* there : {"WipeOut.PushOff", "OnBoard.InAir.GrabsTweaks.FSGrab.Dismount.ToSuperman", "OffBoard.OBGround.Locomotion.RunAround.LocoNew",
                                  "OffBoard.OBGround.Dismount.RunDismount", "OffBoard.OBGround.Mount"})
            check(state(motion, there).has_value(), there);
        // One of Skate 2's own numbers per kind of change.
        check(number(motion, "OnBoard.OnGround.RidingIdle.Riding.KickTurn.Left", "PlayAnimation", "playBackSpeed") == 1.3f, "kickturn at 1.3");
        check(number(motion, "OffBoard.OBGround.Locomotion.Idle.StepBackLeft", "PlayAnimation", "playBackSpeed") == 1.5f, "side steps, from the last update");
        check(number(motion, "OnBoard.Land.Normal.Sketchy", "ChooseRandomLanding", "numlandings") == 5.0f, "sketchy landings: one of 5");
        auto own = on_board_operations(viewer::with_skate2_archive("miscload.big", [](const auto& read) {
            return graph::StateGraph::decode(read("data/state/MotionGraph_OnBoard.stategraph"));
        }));
        own["ChooseRandomLanding"] = std::exchange(own["ChooseRandomSketchyLanding"], 0); // under Skate 3's name
        std::erase_if(own, [](const auto& x) { return x.second == 0; });
        check(own.size() > 50 && on_board_operations(motion.source) == own, "on the board only Skate 2's own operations");
        check(notes_no_input(motion) == "ForceBrake OnBoard " && notes_no_input(stock.motion) == "Motion ", "no input is counted on the board, in Skate 3 everywhere");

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

        // The clips' root motion: a push of Skate 2 starts along another curve and ends in the same place; nothing else of a pose changes.
        check(!viewer::load_set_roots(PhysicsSet::skate3, source->metadata()), "skate3 keeps its clips' own root");
        const auto roots = viewer::load_set_roots(PhysicsSet::skate2, source->metadata());
        check(roots && roots->clips.size() > 1000, "Skate 2's roots");
        PoseEvaluator plain(*source), older(*source);
        older.roots = roots;
        const auto on_rest_pose = [](const PoseEvaluator& e, const std::string& clip, float from, float to) {
            std::array<PoseCommand, 3> c;
            c[0].kind = PoseCommand::Kind::Clip;
            c[0].name = clip;
            c[0].previous_time = from / 60.f;
            c[0].time = to / 60.f;
            c[1].kind = PoseCommand::Kind::Pose;
            c[1].name = "RIG_TPOSE";
            c[2].kind = PoseCommand::Kind::Add;
            c[2].flag = true;
            return e.evaluate(c);
        };
        const auto step = [&](const PoseEvaluator& e, float from, float to) { return on_rest_pose(e, "R_PUSHLSP_HSTR_MONGO_0_CYC1", from, to); };
        const auto stock_first = step(plain, 0.f, 1.f), older_first = step(older, 0.f, 1.f);
        check(older_first[0].translation[2] > 4.f * stock_first[0].translation[2], "the push starts at once");
        const auto parents = source->parents();
        // Skate 3's riding clips keep the root at the board's height, Skate 2's on the ground like all others: what hangs on the root lies
        // that much higher over it. The hippy jump's are the same in both.
        const auto lifted = [&](const Pose& from, const Pose& to, float up) {
            for (std::size_t b = 1; b < from.size(); ++b)
                for (std::size_t i = 0; i < 4; ++i)
                    if (from[b].rotation[i] != to[b].rotation[i] || from[b].scale[i] != to[b].scale[i] ||
                        std::abs(from[b].translation[i] + (i == 1 && parents[b] == 0 ? up : 0.f) - to[b].translation[i]) > 1e-5f) return false;
            return true;
        };
        const auto first_pose = [&](const PoseEvaluator& e, const std::string& name) { return on_rest_pose(e, name, 0.f, 0.f); };
        check(lifted(stock_first, older_first, .089f), "a push's other bones stay, over a root on the ground");
        for (const char* name : {"T_HIPPYJUMP_HIGH_N_0_INTO", "T_HIPPYJUMP_LOW_N_0_ANTIC"})
            check(lifted(first_pose(plain, name), first_pose(older, name), 0.f), "a hippy jump lies as it is");
        check(std::abs(step(older, 0.f, 8.f)[0].translation[2] - step(plain, 0.f, 8.f)[0].translation[2]) < 0.02f, "the push is as long as before");

        // Skate 2's running, on its own clips: two rounds of six steps, each picked from 14 kinds; Skate 3's names stay Skate 3's.
        viewer::add_set_clips(PhysicsSet::skate2, *source);
        const std::string in_air = std::string(kOlderClips) + "OFB_MOUNT_AIR_JRF_BS";
        check(lifted(first_pose(plain, in_air), first_pose(older, in_air), 0.f), "Skate 2's own clip lies as it is");
        std::size_t off_board = 0;
        for (const auto& element : motion.source.elements)
            for (const char* key : {"anim", "noBoardAnim"})
                if (const auto clip = graph::Attributes(element.attributes).text(key); clip && clip->starts_with(kOlderClips)) {
                    ++off_board;
                    try {
                        (void)source->tree_factory()(std::string(*clip), {});
                    } catch (const std::exception& e) {
                        ++failures;
                        std::printf("FAIL %s: %s\n", std::string(*clip).c_str(), e.what());
                    }
                }
        check(off_board > 60, "the off-board states play Skate 2's clips");
        auto running = source->tree_factory()(std::string(kOlderClips) + "RunSequence", {});
        const auto* steps = std::get_if<SequenceNode>(&running.node);
        check(steps && steps->children.size() == 12 && steps->window == 7, "RunSequence is Skate 2's");
        for (const auto& child : steps->children) {
            const auto* kinds = std::get_if<SelectorNode>(&child.node);
            check(kinds && kinds->children.size() == 14 && kinds->names[0] == encode_name("RUN"), "a step has 14 kinds");
        }
        int turns = 0;
        std::size_t last = 0;
        for (int tick = 0; tick < 180; ++tick) {
            const SettableAttribute speed{encode_name("Speed"), 3.f, false, -1};
            running.set_attributes(std::span(&speed, 1));
            AdvanceResult result;
            running.advance(1.f / 60.f, 0.f, result);
            std::vector<PoseCommand> commands;
            check(running.evaluate({.update_history = true}, true, commands), "a pose");
            for (const auto& bone : plain.evaluate(commands)) {
                float length = 0.f;
                for (const float v : bone.rotation) length += v * v;
                check(std::abs(length - 1.f) < 1e-3f, "a sound pose");
            }
            turns += steps->selected != last;
            last = steps->selected;
        }
        check(turns > 6, "three seconds are more than a round");
        const char* both_have = "MVOBJ_HANDSOFF_CRCH";
        const auto name_of = [&](const std::string& name) { return std::get<ClipNode>(source->tree_factory()(name, {}).node).name; };
        check(name_of(both_have) == both_have && name_of(std::string(kOlderClips) + both_have) == std::string(kOlderClips) + both_have, "a name of both games is two clips");
        check(&source->clip(both_have) != &source->clip(std::string(kOlderClips) + both_have), "with a motion each");

        // On the board: a clip both games name is Skate 2's own on its set (384 of the 1,778 are another animation there), and Skate 3's stays
        // on Skate 3's. Every clip the joined graph plays is there.
        const auto first_clip = [&](PhysicsSet set, const std::string& name) {
            auto tree = source->tree_factory(set)(name, {});
            const auto find = [](const auto& self, const PlaybackTree& t) -> std::string {
                if (const auto* clip = std::get_if<ClipNode>(&t.node)) return clip->name;
                if (const auto* bind = std::get_if<BindPose>(&t.node)) return self(self, *bind->motion);
                return "";
            };
            return find(find, tree);
        };
        const std::string grind = "G_50_BS_HI_0_CYC";
        check(first_clip(PhysicsSet::skate2, grind) == std::string(kOlderClips) + grind, "a grind on Skate 2's set is Skate 2's");
        check(first_clip(PhysicsSet::skate3, grind) == grind && first_clip(PhysicsSet::skate1, grind) == grind, "and Skate 3's on the others");
        check(source->clip(grind).frames.size() != source->clip(std::string(kOlderClips) + grind).frames.size(), "with another length");
        std::size_t on_board = 0, of_skate2 = 0;
        for (const auto& element : motion.source.elements)
            for (const char* key : {"anim", "noBoardAnim"})
                // (a condition's "anim" is a stage of a handplant. Skate 2 has no B_NOCOMPLY_L_G either: its pad never asks for a no comply)
                if (const auto clip = graph::Attributes(element.attributes).text(key);
                    element.tag == "behaviour" && clip && !clip->empty() && !clip->starts_with(kOlderClips) && *clip != "B_NOCOMPLY_L_G") {
                    ++on_board;
                    try {
                        (void)source->tree_factory(PhysicsSet::skate2)(std::string(*clip), {});
                        of_skate2 += first_clip(PhysicsSet::skate2, std::string(*clip)).starts_with(kOlderClips);
                    } catch (const std::exception& e) {
                        ++failures;
                        std::printf("FAIL %s: %s\n", std::string(*clip).c_str(), e.what());
                    }
                }
        check(of_skate2 > 200, "the states on the board play Skate 2's clips");
        std::printf("skate 2 set: %zu clips named on the board, %zu single ones are Skate 2's\n", on_board, of_skate2);
        // Its gestures: each move with both hands and with either, in sound poses over any riding clip (the arms, the head, half the chest).
        for (std::uint32_t move = 0; move < motion::gesture::skate2::kMoves; ++move)
            for (const auto hands : {motion::gesture::skate2::Hands::Both, motion::gesture::skate2::Hands::Left, motion::gesture::skate2::Hands::Right}) {
                const auto name = motion::gesture::skate2::clip_name(move, hands);
                try {
                    auto tree = source->tree_factory()(name, {});
                    const SettableAttribute low{encode_name("GstrDistToCog"), .6f, false, -1};
                    tree.set_attributes(std::span(&low, 1));
                    std::vector<PoseCommand> commands;
                    check(tree.evaluate({.update_history = true}, true, commands) && !commands.empty(), name.c_str());
                } catch (const std::exception& e) {
                    ++failures;
                    std::printf("FAIL %s: %s\n", name.c_str(), e.what());
                }
            }

        // A limp body settles into the pose nearest by lean and twist alike; Skate 3 counts the lean three times.
        const auto settles = [&](PhysicsSet set) {
            auto tree = source->tree_factory(set)("SS_WIPEOUT_RECOVER", {});
            const std::array lying{SettableAttribute{encode_name("Twist"), -1.85f, false, -1}, SettableAttribute{encode_name("Lean"), 1.65f, false, -1}};
            tree.set_attributes(lying);
            return std::get<ClipNode>(std::get<SelectionSpace>(tree.node).current()->node).name;
        };
        check(settles(PhysicsSet::skate2) == "W_RECOVERY_ONLEFT_N_0_N" && settles(PhysicsSet::skate3) == "W_RECOVERY_ONBACKLGUT_N_0_N", "the pose after a fall");
        const auto settle_time = [](const graph::LoadedGraph& g) { return number(g, "WipeOut.RestAndRecover", "PlayAnimation", "time"); };
        check(settle_time(motion) == 1.f && settle_time(stock.motion) == 0.4f, "it takes a second, in Skate 3 0.4");

        const float with_skater = lean_up_a_wall(collections, true), with_deck = lean_up_a_wall(collections, false);
        check(with_skater > with_deck + 2.f && with_skater < 40.f, "the skater leans into a wall sooner by his own frame than by the deck's");
        // Ten seconds without input: he brakes by himself.
        const auto before_ten = rolling_state(source, skate2, collections, 9.9f), after_ten = rolling_state(source, skate2, collections, 10.1f);
        check(before_ten.find(".OnBoard.") != std::string::npos, before_ten.c_str());
        check(after_ten.find(".NoInputBrake.") != std::string::npos, after_ten.c_str());
        if (assets::find_skate1_data()) {
            const auto skate1 = viewer::load_set_graphs(PhysicsSet::skate1, root);
            for (const char* gone : {"OnBoard.DarkSlideTrick", "OnBoard.InAir.DarkLateflip", "OnBoard.OnGroundDark"}) check(!state(skate1.motion, gone), gone);
            check(state(skate1.motion, "WipeOut").has_value(), "Skate 1 falls in Skate 3's state");
            check(ways_off_the_board(skate1.motion) == 0 && ways_off_the_board(skate1.action) == 0, "Skate 1's skater cannot leave his board");
            check(ways_off_the_board(skate2.motion) > 0 && ways_off_the_board(skate2.action) > 0, "Skate 2's can");
            check(number(skate1.motion, "WipeOut", "Wipeout", "blendLean") == 0.075f, "and follows the body as fast as its own");
            check(settle_time(skate1.motion) == 1.f, "and settles as slowly");
            auto own1 = on_board_operations(graph::graph_from_xml("MotionGraph_OnBoard.xml", viewer::skate1_states()));
            own1["ChooseRandomLanding"] = std::exchange(own1["ChooseRandomSketchyLanding"], 0);
            own1["DisallowPumping"] = std::exchange(own1["EndPumping"], 0);
            own1["AttachIntent"] += 4; // the stick in a grind and a spin
            std::erase_if(own1, [](const auto& x) { return x.second == 0; });
            check(own1.size() > 40 && on_board_operations(skate1.motion.source, true) == own1, "on the board only Skate 1's own operations");
            check(notes_no_input(skate1.motion) == "ForceBrake OnBoard ", "Skate 1 counts no input on the board too");
            for (const auto& name : unknown(skate1))
                if (std::ranges::find(before, name) == before.end()) {
                    ++failures;
                    std::printf("FAIL no code for Skate 1's %s\n", name.c_str());
                }
            const auto brakes = rolling_state(source, skate1, collections, 10.1f);
            check(brakes.find(".NoInputBrake.") != std::string::npos, brakes.c_str());

            // Its roots: this push speeds up by the same amount every frame; the packing of the later games bent it.
            const auto first_roots = viewer::load_set_roots(PhysicsSet::skate1, source->metadata());
            check(first_roots && first_roots->clips.size() > 800, "Skate 1's roots");
            PoseEvaluator first(*source);
            first.roots = first_roots;
            const auto way = [&](const PoseEvaluator& e, float from, float to) { return step(e, from, to)[0].translation[2]; };
            const float gain = way(first, 1.f, 2.f) - way(first, 0.f, 1.f);
            for (float f = 2.f; f < 8.f; ++f)
                check(gain > 0.f && std::abs(way(first, f, f + 1.f) - way(first, f - 1.f, f) - gain) < 1e-4f, "Skate 1's push speeds up evenly");
            check(way(plain, 5.f, 6.f) < way(plain, 4.f, 5.f), "Skate 3's does not");
            check(lifted(stock_first, step(first, 0.f, 1.f), 0.f), "the other bones stay with Skate 1's roots");
            check(std::abs(way(first, 0.f, 8.f) - way(plain, 0.f, 8.f)) < 0.02f, "Skate 1's push is as long");
            // 7 to 8 is the edge of a block of the later games' packing, which holds the second key; Skate 1 blends there too.
            check(way(first, 7.f, 8.f) > 0.01f && std::abs(2.f * way(first, 7.f, 7.5f) - way(first, 7.f, 8.f)) < 1e-4f, "Skate 1 blends every two frames");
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
