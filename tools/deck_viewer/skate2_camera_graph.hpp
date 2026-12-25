// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 / 2 physics ==== Skate 2's camera graph, read from the player's own files (Default_cameragraph.stategraph, both camera angles):
// which shot a situation gets. Every tick starts at the root: a state whose expression holds answers with its first child that has an
// answer; when none has one, neither has the state, and its next sibling is asked (research/SKATE2_PHYSICS.md "Camera").
#pragma once
#include "set_graphs.hpp"
#include "skate3/anim/graph_intents.hpp"
#include "skate3/anim/state_graph.hpp"
#include "skate3/camera_rig.hpp"

#include <algorithm>
#include <functional>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace skate3::viewer {

class Skate2CameraGraph {
public:
    using Facts = research::CameraGraphFacts;
    using Choice = research::CameraGraphChoice;

    // Throws std::runtime_error on a condition or behaviour this port does not know.
    explicit Skate2CameraGraph(std::span<const std::uint8_t> file) : graph_(anim::graph::StateGraph::decode(file)), root_(state(0, "")) { graph_ = {}; }

    Choice operator()(const Facts& facts) const {
        const State* found = find(root_, facts);
        return found ? found->choice : Choice{};
    }
    // Every shot the graph can ask for.
    std::vector<std::string> shots() const {
        std::vector<std::string> names;
        const std::function<void(const State&)> walk = [&](const State& s) {
            if (s.children.empty()) names.push_back(s.choice.shot);
            for (const State& child : s.children) walk(child);
        };
        walk(root_);
        return names;
    }

private:
    using Test = std::function<bool(const Facts&)>;
    struct State {
        std::vector<Test> tests;
        std::vector<State> children;
        Choice choice;
    };
    anim::graph::StateGraph graph_; // only while reading
    State root_;

    static const State* find(const State& s, const Facts& facts) {
        if (!std::ranges::all_of(s.tests, [&](const Test& test) { return test(facts); })) return nullptr;
        if (s.children.empty()) return &s;
        for (const State& child : s.children)
            if (const State* found = find(child, facts)) return found;
        return nullptr;
    }
    static std::string lower(std::string_view text) {
        std::string out(text);
        std::ranges::transform(out, out.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; });
        return out;
    }
    State state(std::size_t index, const std::string& parent) const {
        const auto& element = graph_.elements.at(index);
        State s;
        s.choice.state = parent + std::string(anim::graph::Attributes(element.attributes).text("name").value_or(""));
        for (const std::size_t child : element.children) {
            const auto& e = graph_.elements.at(child);
            const anim::graph::Attributes a(e.attributes);
            if (e.tag == "state") s.children.push_back(state(child, s.choice.state + "."));
            else if (e.tag == "expression") s.tests.push_back(expression(child));
            else if (e.tag == "behaviour" && a.text("name") == "CameraChooseShot") { // shot2 is never read: 82E46EE0 takes the first
                s.choice.shot = lower(a.text("shot1").value_or(""));
                if (a.get("transitionIn")) s.choice.in = std::bit_cast<float>(a.float_bits("transitionIn", 0));
                if (a.get("transitionOut")) s.choice.out = std::bit_cast<float>(a.float_bits("transitionOut", 0));
            } else if (e.tag != "behaviour" || (a.text("name") != "SlowMotionController" && a.text("name") != "PrintText2D")) // no slow motion in CE
                throw std::runtime_error("unknown camera behaviour " + std::string(a.text("name").value_or(e.tag)));
        }
        if (s.children.empty() && s.choice.shot.empty()) throw std::runtime_error("no camera shot in " + s.choice.state);
        return s;
    }
    Test expression(std::size_t index) const {
        const auto& element = graph_.elements.at(index);
        if (element.tag == "condition") return condition(anim::graph::Attributes(element.attributes));
        std::vector<Test> parts;
        for (const std::size_t child : element.children) parts.push_back(expression(child));
        const auto op = anim::graph::Attributes(element.attributes).text("op").value_or("and");
        const auto holds = [](const Facts& f) { return [&f](const Test& t) { return t(f); }; };
        if (op == "and") return [parts, holds](const Facts& f) { return std::ranges::all_of(parts, holds(f)); };
        if (op == "or") return [parts, holds](const Facts& f) { return std::ranges::any_of(parts, holds(f)); };
        if (op == "not" && parts.size() == 1) return [part = parts[0]](const Facts& f) { return !part(f); };
        throw std::runtime_error("unknown camera expression " + std::string(op));
    }
    static Test condition(const anim::graph::Attributes& a) {
        static const std::map<std::string, bool Facts::*, std::less<>> flags = {
            {"IsWipingOut", &Facts::wiping_out}, {"SkaterIsRunningOut", &Facts::running_out}, {"IsAirOffboard", &Facts::air_offboard}, {"IsReentry", &Facts::reentry},
            {"SkaterIsPerformingHippyJump", &Facts::hippy_jump}, {"IsOffboard", &Facts::offboard}, {"SkaterIsSkitching", &Facts::skitching},
            {"SkaterIsMovingObject", &Facts::moving_object}, {"SkaterWasGrinding", &Facts::was_grinding}, {"IsPlayerSkateboardOnGround", &Facts::on_ground},
            {"SkaterIsPerformingHandPlant", &Facts::handplant}, {"SkaterIsPerformingBoneless", &Facts::boneless}, {"SkaterIsPerformingFootPlant", &Facts::footplant},
            {"SkaterIsGrinding", &Facts::grinding}, {"IsGrindLedgeLeft", &Facts::ledge_left}, {"IsGrindLedgeRight", &Facts::ledge_right},
            {"SkaterIsOnRoad", &Facts::on_road}, {"IsInManual", &Facts::manual}, {"IsPreparingToJump", &Facts::preparing_to_jump}};
        static const std::map<std::string, float Facts::*, std::less<>> numbers = {
            {"PredictedHeightDistanceRatio", &Facts::height_distance_ratio}, {"PredictedMaxHeight", &Facts::max_height}, {"PredictedLandingHeight", &Facts::landing_height},
            {"PredictedAirTime", &Facts::air_time}, {"TransferAngle", &Facts::transfer_angle}, {"FrontsideAngle", &Facts::frontside_angle},
            {"LaunchInclineAngle", &Facts::launch_incline}, {"CameraSubjectSpeed", &Facts::subject_speed}, {"GrindInclineAngle", &Facts::grind_incline},
            {"TurningCentredTime", &Facts::centred_time}};
        const std::string name(a.text("name").value_or(""));
        if (const auto flag = flags.find(name); flag != flags.end()) return [field = flag->second](const Facts& f) { return f.*field; };
        if (const auto number = numbers.find(name); number != numbers.end())
            return [field = number->second, compare = anim::graph::parse_numeric_condition(a)](const Facts& f) { return compare.matches(f.*field); };
        if (name == "IsCameraTypeActive") return [high = a.text("type") == "1"](const Facts& f) { return (f.camera_type == 1u) == high; };
        if (name == "IsPreviousShot") {
            std::vector<std::string> shots;
            for (const char* key : {"shot1", "shot2", "shot3"}) if (const auto shot = a.text(key)) shots.push_back(lower(*shot));
            return [shots](const Facts& f) { return std::ranges::find(shots, f.previous_shot) != shots.end(); };
        }
        // Not in CE: Skate 2's security chase, its races' painted regions and camera volumes.
        if (name == "SkaterIsUnderThreat" || name == "IsInWorldPainterRegion" || name == "IsInVolume") return [](const Facts&) { return false; };
        throw std::runtime_error("unknown camera condition " + name);
    }
};

// Throws std::runtime_error with one sentence for the player when the Skate 2 copy is missing or damaged.
inline research::CameraGraphFn skate2_camera_graph() {
    return with_skate2_archive("miscload.big", [](auto read) { return research::CameraGraphFn(Skate2CameraGraph(read("data/script/camera/Default_cameragraph.stategraph"))); });
}

} // namespace skate3::viewer
