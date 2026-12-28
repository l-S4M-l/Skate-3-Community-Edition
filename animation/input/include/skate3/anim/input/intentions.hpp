#pragma once
// Controller-derived ActionGraph intents published by the TU3
// ActionGraphInputListener::Fill 825999F0 and its helpers. Port of skate-core
// input/{riding,steering,trick,anticipation,manual,grind,wipeout,offboard}_
// intentions.rs and gameplay_gestures.rs. Each producer reads the already
// updated DerivedControllerInput once; emission order is the reference's.
// Provenance: RECOVERED per reference (addresses cited at each producer).
#include "skate3/anim/input/controller.hpp"
#include "skate3/anim/input/native_math.hpp"
#include "skate3/physics_set.hpp"
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace skate3::anim::input {

// One published intention. Names are static strings of the producer.
struct Intent {
    std::string_view name;
    float value{};
    bool operator==(const Intent&) const = default;
};

// riding_intentions.rs PushPreferences: profile component+52 byte58 and
// component+56 byte156. The host owns profile storage/selection.
struct PushPreferences {
    bool automatic_push_enabled{};
    bool automatic_push_right{};
};

// Push, brake, body-spin, kick-turn, steering, crouch, powerslide and world
// grab (825999F0). `actor_flags` is actor+1908.
// ==== skate 1 / 2 physics ==== Skate 1 (82419F18): only a new press is a new push, no push by itself, no actor flag holds push or brake back
std::vector<Intent> produce_riding(const DerivedControllerInput& controller, std::uint32_t actor_flags,
                                   PushPreferences preferences, PhysicsSet set = PhysicsSet::skate3);

// TU3 Fill 8259A6C0..A75C (NoInput, emitted 8259ADC8): true when nothing is held / deflected. `pushing` is any final
// NewPush or Pushing intent; `air_reckoning_active` is PhysOut bundle+8 byte452. Skate 2 does not count the board toggle, Skate 1 nor the right bumper.
bool no_input(const DerivedControllerInput& controller, bool pushing, bool air_reckoning_active,
              PhysicsSet set = PhysicsSet::skate3);

// steering_intentions.rs: local Turn/HardTurn/HardTurnCrouch dataflow of
// 825999F0. Absence is retained: native never emits a zero Turn.
struct SteeringIntentions {
    std::optional<float> turn, hard_turn, hard_turn_crouch;
    bool operator==(const SteeringIntentions&) const = default;
};
SteeringIntentions produce_steering(std::array<float, 2> left, std::uint32_t actor_flags_1908);

// trick_intentions.rs: grabs, dismount, dark catch, board adjust, tweaks,
// GrabWorld and hand-plant inputs (825FB4C8/825999F0 lineage).
// `actor_flags` is actor+1908 (bit 4 suppresses DarkCatch / NewDarkCatch, 8259AE50).
// `rust_reference` reproduces the Rust reference's rules for the parity harness only (see InputListener).
// Skate 2 has no dark catch: the two names are not published.
std::vector<Intent> produce_trick(const DerivedControllerInput& controller, std::uint32_t actor_flags = 0,
                                  bool rust_reference = false, PhysicsSet set = PhysicsSet::skate3);

// anticipation_intentions.rs: AnticMag/AnticAngle (82599AD0..9C4C,
// emissions 8259AD0C..AD40); no actor gate.
std::vector<Intent> produce_anticipation(const DerivedControllerInput& controller);

// manual_intentions.rs: Manual/ManualBrake (producer 8259BA28); actor bit 9
// suppresses both. VERIFIED against the 8259BA28 listing: 0.9 at 820997B8,
// scale 822F9274 (0x411ffffe), strict >, Y-sign fsel, bit-9 gate, Manual
// emitted before ManualBrake. The length itself (82599BC8..9C40) is RECOVERED.
std::vector<Intent> produce_manual(const DerivedControllerInput& controller, std::uint32_t actor_flags);

// gameplay_gestures.rs: D-pad emote intents, Fill helper 8259BF50.
// VERIFIED against the 8259BF50 listing: bumper bits 29/28 gate everything;
// rises Down(26), Left(25), Right(24), Up(27), then helds in the same order;
// value 1.0 from 8231A844.
std::vector<Intent> produce_gameplay_gestures(const DerivedControllerInput& controller);

// grind_intentions.rs: emissions 8259ACF0..8259AD94 (Skate 3 sums both X axes, the older games take the right one).
std::vector<Intent> produce_grind(const DerivedControllerInput& controller, PhysicsSet set = PhysicsSet::skate3);

// wipeout_intentions.rs: helper 8259BC28 called at 8259AA6C. In Skate 2 the triggers move the bail pose too.
std::vector<Intent> produce_wipeout(const DerivedControllerInput& controller, std::uint32_t actor_flags_1908,
                                    std::uint32_t physical_flags_204, PhysicsSet set = PhysicsSet::skate3);

// The object-pushing stick curves of inputlistener/default (RECOVERED keys, read by 8259C4B0 through the input listener's
// attribute collection; the Skate 2 port's OBJECT_ROTATE / OBJECT_X / OBJECT_Z). A missing collection or key reads TU3's
// zeroed default instance 830D0850, i.e. curves that evaluate to 0.
struct ObjectMoveCurves {
    PointGraph<16> rotate; // 0x9ADFC2E222938C1E
    PointGraph<8> x;       // 0x1A1A7AC37A72DF87
    PointGraph<8> z;       // 0x05BA8B52C23B3481
};
// TU3 8259C4B0, called from Fill at 8259AAA0 right after 8259C260: OB_ObjectMvZ, OB_ObjectMvX, OB_ObjectMvRot, always all
// three (RECOVERED from the listing). The left-stick angle wrapped to [-pi, pi] picks the curve input |angle| / pi; Z and X
// scale the curves by the stick axes, Rot by the stick magnitude and the angle's sign, plus right stick X, clamped to [-1, 1].
// With the left stick centred Z and X are 0 and Rot is clamp(right X).
std::array<Intent, 3> produce_object_move(const DerivedControllerInput& controller, const ObjectMoveCurves& curves);

// offboard_intentions.rs: discrete inputs (8259C260 and the toggle/sprint
// publications). `air_reckoning_active` is PhysOut bundle+8 byte452.
// With `object_move`, the 8259C4B0 intents are emitted between 8259C260's and the toggle / sprint publications, as Fill
// orders them. Without it (the Rust reference, which has no 8259C4B0) nothing is emitted for them.
std::vector<Intent> produce_offboard_discrete(const DerivedControllerInput& controller, std::uint32_t actor_flags,
                                              bool air_reckoning_active, const ObjectMoveCurves* object_move = nullptr);

// ==== skate 1 / 2 physics ==== Skate 2's left stick on foot, as its last update (1.02) reads it: where the camera sees it pointing, in the
// skater's own frame (skate2_walk_stick, controller.hpp). The disc's version steered by curves from the skater and had no side steps.
struct Skate2Walk {
    bool stands{}, runs{};                 // Skate 2's states 500 and 504, of the last tick
    std::array<float, 4> effective_z{};    // the way he faces (PhysOutSkeleton+0)
};
struct WalkTurn { // a turn on the spot goes on to where the stick pointed, until he faces it
    std::array<float, 3> to{};
    bool on{};
};
// 824E6314..68F4: OB_Steer, OBL_Steer, OB_Mag, OBL_Mag and OB_MagHeld. Standing with B held: one of eight steps instead of a turn.
std::vector<Intent> produce_walk(const DerivedControllerInput& controller, const Skate2Walk& walk, WalkTurn& turn);

// Completed physical publication read by 825999F0 for the analog off-board
// movement inputs.
struct OffboardAnalogObservation {
    // PhysOutSkeleton+0: effective animation root Z (processed 2476 bit 2).
    std::array<float, 4> effective_skeleton_z{};
    // OffBoard 288 iff OffBoard 333 is nonzero; not normalised here.
    std::optional<std::array<float, 4>> biped_correction;
};
// 8259A7A8..A9BC calculation and 8259AFFC..B088 ordered publications:
// OB_Mag, OB_BipedWorldZ, OB_BipedWorldX, OB_BipedStickMag.
std::array<Intent, 4> produce_offboard_analog(const DerivedControllerInput& controller,
                                              const OffboardAnalogObservation& observation);

} // namespace skate3::anim::input
