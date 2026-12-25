// ==== skate 1 / 2 physics ==== see the header.
#include "skate3/anim/motion/skate2_walk.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <string>
#include <utility>

namespace skate3::anim::motion::skate2_walk {

namespace {
// A skater who cannot get off (a rider of the story has no off-board owner): nothing asked is so, nothing told is done.
struct Nobody final : Walker {
    bool ask(Ask, int) const override { return false; }
    bool how(How) const override { return false; }
    void set(How, bool) override {}
    void first_foot(int) override {}
    void start(bool) override {}
    void stop() override {}
    void mirrored(bool) override {}
    float landing_speed() const override { return 0.f; }
    float body_height_on_landing() const override { return 0.f; }
    bool step(MotionAnimation&, float) override { return false; }
    bool stepped(MotionAnimation&) override { return false; }
    void plan(MotionAnimation&, float) override {}
} nobody;
template <class W>
W& needed(W* walker) { return walker ? *walker : nobody; }
} // namespace

std::optional<Condition> parse_condition(const graph::Attributes& a) {
    static constexpr std::pair<std::string_view, Ask> names[] = {
        {"IsLocomotionFootDown", Ask::FootDown}, {"IsDismounting", Ask::Dismounting}, {"IsLanding", Ask::Landing}, {"IsRunningOut", Ask::RunningOut},
        {"IsLocomotionQuitNotAllowed", Ask::QuitNotAllowed}, {"IsInJumpAir", Ask::InJumpAir}, {"DoSprintMount", Ask::SprintMount},
        {"LocomotionValid", Ask::Valid}, {"IsAirMountRequested", Ask::AirMountRequested}, {"IsPastLocomotionApex", Ask::PastApex},
        {"IsTransitioning", Ask::Transitioning}, {"IsDoneAirDismount", Ask::DoneAirDismount}};
    const auto name = trim_name(a.text("name").value_or(""));
    for (const auto& [text, ask] : names)
        if (name == text) return Condition{ask, a.text("foot").value_or("Left") == "Right"};
    return std::nullopt;
}

std::optional<Operation> parse(const graph::Attributes& a) {
    using Kind = Operation::Kind;
    static constexpr std::pair<std::string_view, Kind> names[] = {
        {"Locomotion", Kind::Locomotion}, {"Dismount", Kind::Dismount}, {"OBAir", Kind::OBAir}, {"RunoutFront", Kind::RunoutFront},
        {"SteppingBoardNoBoard", Kind::SteppingBoardNoBoard}, {"LandingOffBoardAir", Kind::LandingOffBoardAir},
        {"StandingJumpLandingCOG", Kind::StandingJumpLandingCOG}, {"StandingJumpDescent", Kind::StandingJumpDescent}};
    const auto name = trim_name(a.text("name").value_or(""));
    for (const auto& [text, kind] : names)
        if (name == text) return Operation{kind};
    return std::nullopt;
}

std::optional<Hook> parse_hook(const graph::Attributes& a) {
    if (trim_name(a.text("name").value_or("")) != "InitializeLocomotion") return std::nullopt;
    const auto on = [&](const char* key) { return a.boolean_byte(key, 0) != 0; };
    return Hook{on("isLanding"), on("isRunningOutBack"), on("isRunningOutFront"), on("isDismounting"), saturating_i32(float_attribute(a, "startingFoot", 0.f))};
}

bool evaluate(const Condition& condition, const Walker* walker, const MotionAnimation& animation) {
    if (condition.ask == Ask::Transitioning) return animation.in_transition();
    if (condition.ask == Ask::DoneAirDismount) return !animation.last_attribute(encode_name("OB_AirDismounting"));
    return needed(walker).ask(condition.ask, condition.foot);
}

void execute(const Operation& operation, State& state, Walker* walker, MotionAnimation& animation, bool holding_board, float time_to_land, Phase phase) {
    using Kind = Operation::Kind;
    const auto flag = [&](How how) {
        if (phase != update_phase) needed(walker).set(how, phase == begin_phase);
    };
    switch (operation.kind) {
    case Kind::Dismount: return flag(How::Dismounting);
    case Kind::OBAir: return flag(How::Landing);
    case Kind::RunoutFront: return flag(How::RunoutFront);
    case Kind::Locomotion:
        if (phase == begin_phase) {
            const auto attribute = animation.last_attribute(encode_name("Impact"));
            const bool on_both = attribute && std::bit_cast<float>(attribute->payload[0].value_or(0u)) > 0.9f; // 820730B4
            Walker& walk = needed(walker);
            walk.mirrored((animation.skater_animation_flags.value_or(0u) & 0x4000'0000u) != 0);
            walk.start(on_both);
            const char* first = walk.how(How::Dismounting)   ? "Dismount"
                                : walk.how(How::RunoutFront) ? "RunoutFront"
                                : walk.how(How::RunoutBack)  ? "RunoutBack"
                                : walk.how(How::Landing)     ? (on_both ? "Land" : "Land1FT")
                                                             : nullptr;
            if (first) animation.set_construction_value(encode_name("StartSelected"), encode_name(first));
        } else if (phase == end_phase) {
            needed(walker).stop();
            for (const char* name : {"StartSequenceID", "StartSelected"})
                std::erase_if(animation.construction_values, [key = encode_name(name)](const auto& entry) { return entry.first == key; });
        }
        return;
    case Kind::SteppingBoardNoBoard:
        if (phase == update_phase) set_parameter(animation, encode_name(holding_board ? "Board" : "NoBoard"), 0.f);
        return;
    case Kind::LandingOffBoardAir:
        if (phase == begin_phase) {
            state.impact = state.close_to_land = state.time = 0.f;
            if (std::fabs(needed(walker).landing_speed()) > 5.f) state.impact_target = 1.f; // 822488A0
        } else if (phase == update_phase) {
            state.time += 1.f / 60.f;
            const float left = state.impact_target - state.impact;
            const float step = left > 0.f ? std::clamp(time_to_land / left, 0.02f, 0.05f) : 0.f; // 8227FD48, 8216BEEC
            if ((state.time > 0.5f || time_to_land < 0.5f) && state.impact < 1.f) state.impact += step;
            if (time_to_land < 0.2f && state.close_to_land < 1.f) state.close_to_land += 0.04f; // 8209F540, 8209B8A4
            animation.set_attribute({encode_name("Impact"), state.impact, true, -1});
            animation.set_attribute({encode_name("CloseToLand"), state.close_to_land, true, -1});
        }
        return;
    case Kind::StandingJumpLandingCOG:
        if (phase == begin_phase) set_parameter(animation, encode_name("DistToCogOnLanding"), needed(walker).body_height_on_landing());
        return;
    case Kind::StandingJumpDescent: // the clip ends when he lands
        if (phase == update_phase && time_to_land > 0.f)
            animation.set_speed(std::clamp((animation.current_length() - animation.current_time()) / time_to_land, 0.2f, 1.f));
        return;
    }
}

void execute(const Hook& hook, Walker* walker, MotionAnimation& animation) {
    Walker& walk = needed(walker);
    walk.set(How::Landing, hook.landing);
    walk.set(How::RunoutBack, hook.runout_back);
    walk.set(How::RunoutFront, hook.runout_front);
    walk.set(How::Dismounting, hook.dismounting);
    walk.first_foot(hook.foot);
    animation.set_construction_value(encode_name("StartSequenceID"), encode_name(std::to_string(hook.foot * 3)));
}

} // namespace skate3::anim::motion::skate2_walk
