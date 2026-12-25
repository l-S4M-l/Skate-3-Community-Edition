#pragma once
// ==== skate 1 / 2 physics ==== What Skate 2's OffBoard states do that Skate 3's do not. Its walk plans footsteps instead of steering a
// body, so the graphs ask the walk (Walker, made in tools/deck_viewer/skate2_offboard_walk.hpp) and tell it how the next steps start.
// Skate 2, the player's version: ISkaterAnim vtable 82005FC8, Locomotion Begin 82AB7000, LandingOffBoardAir 82ABC578 / 82ABC608.
#include "skate3/anim/motion/common.hpp"

namespace skate3::anim::motion::skate2_walk {

enum class Ask : std::uint8_t {
    FootDown, Dismounting, Landing, RunningOut, QuitNotAllowed, InJumpAir, SprintMount, Valid, AirMountRequested, PastApex,
    Transitioning, DoneAirDismount // these two are the animation's own
};
enum class How : std::uint8_t { Dismounting, Landing, RunoutFront, RunoutBack }; // the next steps start

struct Walker {
    virtual ~Walker() = default;
    virtual bool ask(Ask what, int foot) const = 0; // foot: left 0, right 1
    virtual bool how(How which) const = 0;
    virtual void set(How which, bool on) = 0;
    virtual void first_foot(int foot) = 0;
    virtual void start(bool on_both_feet) = 0; // from where the body is; on_both_feet: how a landing comes down
    virtual void stop() = 0;
    virtual void mirrored(bool on) = 0; // the animation's own flag: Skate 2's walk asks for it live (82A94CF4), and his root then looks backwards
    virtual float landing_speed() const = 0;           // PhysOut OffBoard +44, the fall's
    virtual float body_height_on_landing() const = 0;  // PhysOut OffBoard +40
    // The animation's tick (Actor::UpdatePhase1..3). A walk moves its clip before the graphs run, everything else after them.
    virtual bool step(MotionAnimation& animation, float dt) = 0; // before the graphs; true: walking, the clip has its speed
    virtual bool stepped(MotionAnimation& animation) = 0;        // after them; true: still walking on the clip that has moved
    virtual void plan(MotionAnimation& animation, float dt) = 0; // last: where the feet go next
};

struct Condition {
    Ask ask{};
    int foot{};
    bool operator==(const Condition&) const = default;
};
struct Operation {
    enum class Kind : std::uint8_t { Locomotion, Dismount, OBAir, RunoutFront, SteppingBoardNoBoard, LandingOffBoardAir, StandingJumpLandingCOG, StandingJumpDescent };
    Kind kind{};
    bool operator==(const Operation&) const = default;
};
struct Hook { // InitializeLocomotion
    bool landing{}, runout_back{}, runout_front{}, dismounting{};
    int foot{};
    bool operator==(const Hook&) const = default;
};
struct State { float impact{}, impact_target{}, close_to_land{}, time{}; }; // LandingOffBoardAir

std::optional<Condition> parse_condition(const graph::Attributes& a);
std::optional<Operation> parse(const graph::Attributes& a);
std::optional<Hook> parse_hook(const graph::Attributes& a);

bool evaluate(const Condition& condition, const Walker* walker, const MotionAnimation& animation);
void execute(const Operation& operation, State& state, Walker* walker, MotionAnimation& animation, bool holding_board, float time_to_land, Phase phase);
void execute(const Hook& hook, Walker* walker, MotionAnimation& animation);

} // namespace skate3::anim::motion::skate2_walk
