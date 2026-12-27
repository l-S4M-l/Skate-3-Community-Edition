// SPDX-License-Identifier: GPL-3.0-only
// ==== Classic Look ==== the older games' gameplay cameras on Skate 3's rig (CameraRig::set_style), and CameraStyle, the switch.
// Skate 2's, Low and High, from the player's own Skate 2 (research/CAMERA.md "Skate 2's camera"): its Default_cameragraph.stategraph
// runs on the stock graph runtime (animation/graph) and picks the shots of its own camera classes. Skate 1's is camera_skate1.hpp.
// Header-only, as camera_road.hpp, so skate3_core does not link the graph library.
#pragma once
#include "skate3/anim/graph_host.hpp"
#include "skate3/anim/graph_intents.hpp"
#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/classic_load.hpp"
#include "skate3/assets/hud_style.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/skate2_data.hpp"
#include "skate3/assets/skate2_world.hpp"
#include "camera_skate1.hpp"
#include "skate3/camera_rig.hpp"
#include "skate3/retail_cache.hpp"

#include <bit>
#include <cctype>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace deck_camera_graph {

namespace ag = skate3::anim::graph;
using skate3::research::CameraPick;

struct GraphCamera {
    CameraProfile profile;
    ag::LoadedGraph graph;
};

// One running copy of the graph.
struct GraphRun {
    std::shared_ptr<const GraphCamera> camera;
    const CameraFacts* facts = nullptr;
    CameraChoice choice{"Default", "bl_chase"}; // the last state entered
    std::unique_ptr<ag::RegisteredGraph> graph;
};

using Test = std::function<bool(const CameraFacts&)>;

class Condition final : public ag::ConditionNode {
public:
    Condition(const GraphRun& run, Test test) : run_(run), test_(std::move(test)) {}
    std::uint32_t activation(const ag::Frame&) override { return test_(*run_.facts) ? 1u : 0u; }

private:
    const GraphRun& run_;
    Test test_;
};

// CameraChooseShot: the state's shot when it is entered. Of two shots (the grinds' default) the game sets the first (its Begin
// 0x82BDDF58, RECOVERED). The other two behaviours, PrintText2D and SlowMotionController, do nothing here (no slow motion).
class Behaviour final : public ag::BehaviourNode {
public:
    Behaviour(GraphRun& run, std::optional<CameraChoice> choice) : run_(run), choice_(std::move(choice)) {}
    void allocate(std::uint32_t, const ag::Frame&) override {}
    void begin(const ag::Context&, const ag::Frame&) override { if (choice_) run_.choice = *choice_; }
    void update(const ag::Context&, const ag::Frame&) override {}
    void end(const ag::Context&, const ag::Frame&) override {}
    void release(std::uint32_t) override {}

private:
    GraphRun& run_;
    std::optional<CameraChoice> choice_;
};

// The graph's conditions on the rig's inputs, as choose() (camera_rig.cpp) reads the same ones for Skate 3's graph.
inline ag::OperationRegistry registry(GraphRun& run) {
    ag::OperationRegistry r;
    const auto test = [&](const char* name, Test t) {
        r.register_condition(name, [&run, t](const ag::OperationDefinition&) { return std::make_unique<Condition>(run, t); });
    };
    const auto number = [&](const char* name, float CameraFacts::* value) {
        r.register_condition(name, [&run, value](const ag::OperationDefinition& d) {
            return std::make_unique<Condition>(run, [n = ag::parse_numeric_condition(d.attributes), value](const CameraFacts& f) { return n.matches(f.*value); });
        });
    };
    number("CameraSubjectSpeed", &CameraFacts::speed);
    number("FrontsideAngle", &CameraFacts::frontside_angle);
    number("GrindInclineAngle", &CameraFacts::grind_incline);
    number("LaunchInclineAngle", &CameraFacts::launch_incline);
    number("PredictedAirTime", &CameraFacts::air_time);
    number("PredictedHeightDistanceRatio", &CameraFacts::height_distance_ratio);
    number("PredictedLandingHeight", &CameraFacts::landing_height);
    number("PredictedMaxHeight", &CameraFacts::max_height);
    number("TransferAngle", &CameraFacts::transfer_angle);
    number("TurningCentredTime", &CameraFacts::turning_centred_time);
    test("IsReentry", [](const CameraFacts& f) { return f.reentry; });
    test("IsGrindLedgeLeft", [](const CameraFacts& f) { return f.grind_ledge_left; });
    test("IsGrindLedgeRight", [](const CameraFacts& f) { return f.grind_ledge_right; });
    test("SkaterIsGrinding", [](const CameraFacts& f) { return f.grinding; });
    test("SkaterWasGrinding", [](const CameraFacts& f) { return f.was_grinding; });
    test("IsPlayerSkateboardOnGround", [](const CameraFacts& f) { return f.board_on_ground; });
    test("IsInManual", [](const CameraFacts& f) { return f.host.manual; });
    test("IsPreparingToJump", [](const CameraFacts& f) { return f.host.preparing_to_jump; });
    test("SkaterIsOnRoad", [](const CameraFacts& f) { return f.host.on_road; });
    // the host publishes these only with its graph subject (CameraSubject::graph_branches)
    test("IsWipingOut", [](const CameraFacts& f) { return f.host.graph_branches && f.host.wipeout_branch && f.host.wiping_out; });
    test("IsOffboard", [](const CameraFacts& f) { return f.host.graph_branches && (f.host.off_board || f.host.running_out); });
    test("IsAirOffboard", [](const CameraFacts& f) { return f.host.graph_branches && f.host.offboard_air; });
    test("SkaterIsRunningOut", [](const CameraFacts& f) { return f.host.graph_branches && f.host.running_out; });
    test("SkaterIsMovingObject", [](const CameraFacts& f) { return f.host.graph_branches && f.host.moving_object; });
    test("SkaterIsSkitching", [](const CameraFacts& f) { return f.host.graph_branches && f.host.skitching; });
    test("SkaterIsPerformingBoneless", [](const CameraFacts& f) { return f.host.graph_branches && f.host.boneless; });
    test("SkaterIsPerformingFootPlant", [](const CameraFacts& f) { return f.host.graph_branches && f.host.footplant; });
    test("SkaterIsPerformingHandPlant", [](const CameraFacts& f) { return f.host.graph_branches && f.host.handplant; });
    test("SkaterIsPerformingHippyJump", [](const CameraFacts& f) { return f.host.graph_branches && f.host.hippy_jump; });
    // nothing here has camera volumes, painted camera regions or security guards
    for (const char* name : {"IsInVolume", "IsInWorldPainterRegion", "SkaterIsUnderThreat"}) test(name, [](const CameraFacts&) { return false; });
    r.register_condition("IsCameraTypeActive", [&run](const ag::OperationDefinition& d) { // type 0 Low, 1 High: the Camera Angle setting
        const bool high = d.attributes.text("type").value_or("0") == "1";
        return std::make_unique<Condition>(run, [high](const CameraFacts& f) { return (f.host.camera_type == 1) == high; });
    });
    r.register_condition("IsPreviousShot", [&run](const ag::OperationDefinition& d) {
        std::set<std::string> shots;
        for (int i = 1; const auto shot = d.attributes.text("shot" + std::to_string(i)); ++i) shots.insert(lower(*shot));
        return std::make_unique<Condition>(run, [shots](const CameraFacts& f) { return shots.count(f.previous_shot) != 0; });
    });
    r.register_behaviour("CameraChooseShot", [&run](const ag::OperationDefinition& d) {
        const auto seconds = [&](const char* name) { return std::bit_cast<float>(d.attributes.float_bits(name, std::bit_cast<std::uint32_t>(-1.f))); };
        CameraChoice c{"", lower(d.attributes.text("shot1").value_or("")), seconds("transitionIn"), seconds("transitionOut")};
        for (auto i = d.containing_state; i && d.binding.states[*i].parent; i = d.binding.states[*i].parent)
            c.state = c.state.empty() ? d.binding.states[*i].name : d.binding.states[*i].name + "." + c.state;
        return std::make_unique<Behaviour>(run, std::move(c));
    });
    for (const char* name : {"PrintText2D", "SlowMotionController"})
        r.register_behaviour(name, [&run](const ag::OperationDefinition&) { return std::make_unique<Behaviour>(run, std::nullopt); });
    return r;
}

// The rig's pick from a graph, with a fresh run of it.
inline CameraPick pick(std::shared_ptr<const GraphCamera> camera) {
    auto run = std::make_shared<GraphRun>();
    run->camera = std::move(camera);
    run->graph = std::make_unique<ag::RegisteredGraph>(run->camera->graph, registry(*run));
    return [run](const CameraFacts& facts) -> std::optional<CameraChoice> {
        run->facts = &facts;
        run->graph->update(facts.dt);
        return run->choice;
    };
}

// `data`: <Skate 2 data>/data (find_skate2_data). Throws std::runtime_error when a piece is missing or does not fit.
inline std::shared_ptr<const GraphCamera> load_skate2(const std::filesystem::path& data, const std::filesystem::path& cache_dir) {
    using namespace skate3::assets;
    auto out = std::make_shared<GraphCamera>();
    { // its camera classes, written the way Skate 3's are (retail_cache.hpp) into the game's own cache and read back
        const Skate2Big db(data / "db" / "db.big");
        const auto vlt = db.read("data/db/skater.vlt"), bin = db.read("data/db/skater.bin");
        if (!vlt || !bin) throw std::runtime_error("no data/db/skater.vlt + .bin in db.big");
        auto vault = AttribDatabase::load(*vlt, *bin, *vlt, *bin);
        const auto file = cache_dir / "camera-skate2.s3cam";
        auto part = file; // written and read under this run's own name, then renamed: no game ever reads a half-written file
        part += "." + std::to_string(std::random_device{}()) + ".part";
        std::error_code ec;
        try {
            skate3::retail_cache::write_camera_profile(vault, part);
            out->profile = CameraProfile::read(part);
            out->profile.code = skate3::research::CameraCode::skate2;
        } catch (...) {
            skate3::io::remove(part, ec);
            throw;
        }
        skate3::io::rename(part, file, ec);
        if (ec) skate3::io::remove(part, ec);
    }
    const auto bytes = Skate2Big(data / "big" / "miscload.big").read("data/script/camera/Default_cameragraph.stategraph");
    if (!bytes) throw std::runtime_error("no Default_cameragraph.stategraph in miscload.big");
    out->graph.source = ag::StateGraph::decode(*bytes);
    out->graph.binding = ag::Binding::from_graph(out->graph.source);
    out->graph.runtime = ag::CompiledGraph::from_binding(out->graph.binding, out->graph.source);
    // a shot the graph can pick, or one it blends, that the data lacks would throw in the middle of play: find it now
    std::vector<std::string> open;
    for (const auto& op : out->graph.binding.operations)
        if (op.name == "CameraChooseShot")
            open.push_back(lower(ag::Attributes(out->graph.source.elements.at(op.element).attributes).text("shot1").value_or("")));
    std::set<std::string> seen;
    while (!open.empty()) {
        const std::string name = std::move(open.back());
        open.pop_back();
        if (!seen.insert(name).second) continue;
        const auto shot = out->profile.shots.find(name);
        if (shot == out->profile.shots.end()) throw std::runtime_error("no camera shot " + name);
        for (const auto& child : shot->second.children) {
            if (child.empty()) break;
            open.push_back(child);
        }
    }
    (void)pick(out); // every condition and behaviour of the graph is one known here
    return out;
}

// Both older cameras, read off the game's thread (half a second of unpacking); the game keeps one of these from world to world.
struct CameraLoads {
    skate3::assets::ClassicLoad<GraphCamera> skate2;
    skate3::assets::ClassicLoad<CameraProfile> skate1;
    void wait() const { skate2.wait(), skate1.wait(); }
};

// The host's switch, one beside each CameraRig: use() every camera tick, before the rig's update.
class CameraStyle {
public:
    // `skate3`: the profile the rig was built with. `cache_dir`: where Skate 2's is written. `speed_shake`: config.ini [dev]
    // speed_camera_shake. `data` / `skate1_data`: Skate 2's / Skate 1's data folder when it is not the set-up one (tests).
    CameraStyle(CameraProfile skate3, std::filesystem::path cache_dir, CameraLoads& loads, float speed_shake = 1.f,
                std::optional<std::filesystem::path> data = {}, std::optional<std::filesystem::path> skate1_data = {})
        : loads_(loads), skate3_(std::make_shared<const CameraProfile>(std::move(skate3))), cache_(std::move(cache_dir)), data_(std::move(data)), skate1_data_(std::move(skate1_data)), speed_shake_(speed_shake) {}

    ~CameraStyle() { loads_.wait(); } // (what they use may not outlive the game)
    CameraStyle(const CameraStyle&) = delete;
    CameraStyle& operator=(const CameraStyle&) = delete;

    // A game whose camera cannot be read gets Skate 3's, and so does one still on its way.
    void use(skate3::research::CameraRig& rig, skate3::assets::HudGame game) {
        using skate3::assets::HudGame;
        if (game == on_) return;
        std::shared_ptr<const GraphCamera> skate2;
        std::shared_ptr<const CameraProfile> skate1;
        if (game == HudGame::skate2 && !(skate2 = load2())) game = HudGame::skate3;
        if (game == HudGame::skate1 && !(skate1 = load1())) game = HudGame::skate3;
        if (game == on_) return;
        on_ = game;
        if (game == HudGame::skate3) {
            rig.set_style(*skate3_);
            std::cout << "Camera: Skate 3's\n";
            return;
        }
        const bool two = game == HudGame::skate2;
        CameraProfile profile = two ? skate2->profile : *skate1;
        profile.settings.shake_amplitude_min *= speed_shake_;
        profile.settings.shake_amplitude_max *= speed_shake_;
        rig.set_style(std::move(profile), two ? pick(skate2) : CameraPick(pick_skate1));
        std::cout << (two ? "Camera: Skate 2's (Low / High)\n" : "Camera: Skate 1's\n");
    }

private:
    std::shared_ptr<const GraphCamera> load2() {
        return loads_.skate2.get([given = data_, cache = cache_]() -> std::shared_ptr<const GraphCamera> {
            const auto data = given ? given : skate3::assets::find_skate2_data();
            if (!data) throw std::runtime_error("Skate 2's camera: no Skate 2 game files set up");
            return load_skate2(*data, cache);
        });
    }
    std::shared_ptr<const CameraProfile> load1() {
        return loads_.skate1.get([given = skate1_data_, stock = skate3_]() -> std::shared_ptr<const CameraProfile> {
            const auto data = given ? given : skate3::assets::find_skate1_data();
            if (!data) throw std::runtime_error("Skate 1's camera: no Skate 1 game files set up");
            return load_skate1(*data, *stock);
        });
    }
    CameraLoads& loads_;
    std::shared_ptr<const CameraProfile> skate3_;
    std::filesystem::path cache_;
    std::optional<std::filesystem::path> data_, skate1_data_;
    float speed_shake_;
    skate3::assets::HudGame on_ = skate3::assets::HudGame::skate3;
};

} // namespace deck_camera_graph
