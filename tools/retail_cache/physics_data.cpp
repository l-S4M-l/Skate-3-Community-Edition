// SPDX-License-Identifier: GPL-3.0-only
// ==== skate 1 / 2 physics ==== skate3/physics_data.hpp.
// Every value both games have goes into Skate 3's record of the same class, record and field (same 64-bit names in all three games).
// Everything else is one row of kDecisions, with its evidence: "S1" = Skate 1's source, "S2" = the Skate 2 port's own logic.
#include "skate3/physics_data.hpp"

#include "skate3/assets/attrib_vlt.hpp"
#include "skate3/assets/game_data.hpp"
#include "skate3/assets/skate1_world.hpp"
#include "skate3/assets/skate2_data.hpp"
#include "skate3/assets/skate2_world.hpp"
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <numbers>
#include <optional>
#include <ostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace skate3::physics_data {
namespace fs = std::filesystem;
using assets::AttribCollection;
using assets::AttribDatabase;
using assets::AttribFieldDef;
using Bytes = std::vector<std::uint8_t>;

namespace {
// Bump when an older set's numbers land differently, so its cached profiles are rebuilt.
constexpr const char* kVersion = "physics-data 3";
constexpr float kNever = 1.0e6f; // far above any speed (m/s) or drop (m) the game has, small enough to square

// The classes the skating reads (section 5 of the research file). Camera: Skate 2 only, Skate 1's camera has no camera_shots at all.
constexpr const char* kClasses[]{"anim_carving", "anim_handplant", "anim_motion", "anim_moveobjects", "anim_skitching", "anim_wipeout",
    "animation", "animation_drives", "ballspring", "inputlistener", "physics", "physics_ai", "physics_airstates", "physics_animation",
    "physics_biped", "physics_bodyspin", "physics_brakes", "physics_camera", "physics_collision", "physics_deck_wobble", "physics_feet",
    "physics_feetik", "physics_footplantmanager", "physics_friction", "physics_grinds", "physics_grinds_air", "physics_handplantmanager",
    "physics_handplantpositionselector", "physics_handplanttrajectory", "physics_hat", "physics_heading", "physics_headtracking",
    "physics_jump", "physics_landingondeck", "physics_manual", "physics_mode", "physics_pumping", "physics_push", "physics_reckoning",
    "physics_revert", "physics_rider", "physics_skatecontroller", "physics_skaterik", "physics_skeleton", "physics_skeleton_bones",
    "physics_skeleton_drives", "physics_skeleton_joints", "physics_skeletonik", "physics_slide", "physics_speed_conservation",
    "physics_speed_wobble", "physics_state_boneless", "physics_state_offboard", "physics_state_offboard_air",
    "physics_state_offboard_jump", "physics_state_offboard_pushing", "physics_state_skitching", "physics_steering", "physics_surfaces",
    "physics_trajectory", "physics_wipeout", "physics_wipeout_control", "physics_world", "physicsdeck", "physicstrucks",
    "physicstrucks_drives", "physicswheels", "recognizer", "skater_breadcrumbs", "slowmotion_controller", "state_controller",
    "scoring2_general", "scoring2_states", "scoring_trick"};
constexpr const char* kCameraClasses[]{"camera_shots", "camera", "camera_tracker", "camera_lag_profile", "camera_compass",
    "camera_positioner", "camera_droppredictor", "camera_shake"};

constexpr const char *kOffBoard = "Skate 1 never leaves the board", *kNotRead = "nothing in CE reads it", *kCloth = "cloth, not skating",
    *kBailControl = "the stick in a bail is Skate 3's; the older logic leaves it off",
    *kLip = "Skate 1 has no hand plants, foot plants or bonelesses", *kSkitch = "Skate 1's physics has no skitching state",
    *kNoScore = "Skate 1's scorer has no such thing (src/scoring.cpp)", *kGuide = "the trick guide and menus, not the score",
    *kHippy = "Skate 1 has no hippy jump", *kNoFactor = "S1 CheckForGroundWipeout / CheckForAirWipeout: only the skater and flip factors";
constexpr bool S2 = true, S1 = true, no = false;
constexpr Decision kDecisions[]{
    // ---- Easy / Normal / Hardcore: the older games have one set, so every mode gets it
    {S2, S1, "physics_mode", "JumpMinHeight", Take::from, "physics_jump/default.MinHeight", "same role"},
    {S2, S1, "physics_mode", "Hash_BE3F74F978D777E5", Take::from, "physics_jump/default.MinHeight", "one lowest pop, out of a manual too"},
    {S2, S1, "physics_mode", "JumpMaxHeight", Take::from, "physics_jump/default.MaxHeight", "same role"},
    {S2, S1, "physics_mode", "MaxPushDVStart", Take::from, "physics_push/default.MaxHumanPushDV", "S1, S2: one limit at every speed"},
    {S2, S1, "physics_mode", "MaxPushDVEnd", Take::from, "physics_push/default.MaxHumanPushDV", "S1, S2: one limit at every speed"},
    {S2, S1, "physics_mode", "GrindLockDist", Take::from, "physics_trajectory/default.GrindLockToCentreDist", "same role"},
    {S2, S1, "physics_mode", "MaxAutoBodySpinSpeed", Take::from, "physics_airstates/default.MaxAutoBodySpinSpeed", "S1, S2 known air"},
    {S2, S1, "physics_mode", "PumpEffectFactor", Take::from, "physics_pumping/default.PumpEffectFactor", "S1, S2 pumping"},
    {S2, S1, "physics_mode", "PumpEffectFactorAbsorption", Take::from, "physics_pumping/default.PumpEffectFactorAbsorption", "S1, S2 pumping"},
    {S2, S1, "physics_mode", "Hash_D77AFD320B6241C5", Take::from, "physics_pumping/default.MaxAcceleration", "S1, S2 pumping"},
    {S2, S1, "physics_mode", "Hash_09D1AEE3D7D8A4A7", Take::from, "physics_pumping/default.MaxDeceleration", "S1, S2 pumping"},
    {S2, no, "physics_mode", "UnintentionalPumpScalar", Take::from, "physics_pumping/default.UnintentionalPumpScalar", "S2 pumping forces"},
    {no, S1, "physics_mode", "UnintentionalPumpScalar", Take::one, nullptr, "S1 physicspumping.cpp has no such factor"},
    {S2, S1, "physics_mode", "Wipeout_GroundXZAcceleration", Take::from, "physics_wipeout/default.Wipeout_GroundXZAcceleration", "S1, S2 bails"},
    {S2, S1, "physics_mode", "Hash_77AFCE78FE1206CA", Take::from, "physics_speed_wobble/default.SpeedStart", "S2 speed wobble"},
    {S2, S1, "physics_mode", "Hash_5B57F2CCCCEEF430", Take::one, nullptr, "no such factor on the wobble"},
    {S2, S1, "physics_mode", "Hash_D978550D6DB4E6F7", Take::one, nullptr, "S1, S2: no such factor on the landing limit"},
    {S2, S1, "physics_mode", "WipeoutCheckForBadLanding", Take::one, nullptr, "S1, S2: always checked"},
    {S2, S1, "physics_mode", "Hash_2B913C786BEFF4CD", Take::one, nullptr, "S1, S2 known air: always checked"},
    {no, S1, "physics_mode", "Hash_CC890A3BDCF6290A", Take::one, nullptr, "S1 kWipeoutSkeletonSquashedEnabled is true"},
    {S2, no, "physics_mode", "Hash_CC890A3BDCF6290A", Take::one, nullptr, "S2 ground wipeout leaves: always checked"},
    {S2, S1, "physics_mode", "AutoPushEnabled", Take::zero, nullptr, "Easy's help, not in the older games"},
    {S2, S1, "physics_mode", "EasyBodySpins", Take::zero, nullptr, "Easy's help, not in the older games"},
    {S2, S1, "physics_mode", "PerfectBodyFlips", Take::zero, nullptr, "Easy's help, not in the older games"},
    {S2, S1, "physics_mode", "Hash_5548109D7B0CB70C", Take::zero, nullptr, "Easy's better surfaces, not in the older games"},
    {S2, S1, "physics_mode", "Hash_3097A69281990652", Take::mode_default, nullptr, "S1, S2 constant kGrindCommonJumpVert, the same number"},
    {S2, S1, "physics_mode", "Hash_FA4CDBAE0DFD1FAD", Take::mode_default, nullptr, "S1, S2 constant kGrindCommonJumpVert, the same number"},
    {S2, S1, "physics_mode", "Hash_B2B1170AFFC8AC69", Take::mode_default, nullptr, "S1, S2 constant kBoardslideJumpVert, the same number"},
    {S2, S1, "physics_mode", "Hash_1B3E9F9C836D287D", Take::mode_default, nullptr, "S1, S2 constant kBoardslideJumpVert, the same number"},
    {S2, S1, "physics_mode", "Hash_703829BD711E54DE", Take::mode_default, nullptr, "S1, S2 constant kTipslideJumpVert, the same number"},
    {S2, S1, "physics_mode", "Hash_0F2473E9125079F0", Take::mode_default, nullptr, "S1, S2 constant kTipslideJumpVert, the same number"},
    {S2, S1, "physics_mode", "JumpHeightOverrideEnabled", Take::zero, nullptr, "S1, S2 SetTrickHeight: the stick's speed never raises the pop"},
    {S2, S1, "physics_mode", "Hash_84CB2F459F3FC811", Take::never, nullptr, "S1 CalcManualEffect, S2 manual effect: no correcting force at any speed"},
    {S2, S1, "physics_mode", "Hash_F8CBC0F5FEF2240E", Take::one, nullptr, "off, Skate 3 ends the manual instead (PhysicsWantsManualExit), and the older games do not"},
    {S2, S1, "physics_mode", "MotorEnabled", Take::keep, nullptr, "Skate 3's Motorized mode stays one"},
    {S2, S1, "physics_mode", "MotorTopSpeed", Take::keep, nullptr, "Skate 3's Motorized mode stays one"},

    // ---- both older games, the same way
    {S2, S1, "physics_airstates", "Hash_AA79C93673533C5B", Take::from, "physics_airstates/default.MinAirTimeForBodyFlip",
     "S1 knownair.cpp CalculateBodyFlipSpeed, S2 known air state: one time on every slope"},
    {S2, S1, "physics_manual", "BrakeTiltAngle", Take::from, "physics_manual/default.MaxTiltAngle", "S1 CalcManualEffect, S2 manual effect: braking keeps the angle"},
    {S2, S1, "physics_slide", "Hash_DE162591FD9D91D7", Take::zero, nullptr, "S1 slideground.cpp, S2 slide ground: the stick turns the slide as it is"},
    {S2, S1, "physics_slide", "Hash_91282E2CC4252731", Take::zero, nullptr, "S1 toolkit.cpp, S2 slide ground: no second slide force"},
    {S2, S1, "physics_slide", "Hash_02AD93E5ABA231D2", Take::zero, nullptr, "S1 toolkit.cpp, S2 slide ground: no second slide force"},
    {S2, S1, "physics_wipeout", "Hash_4F08D9BAE6831524", Take::landing_curve, nullptr, "S1 physicswipeout.cpp, S2 air bad landing"},
    {S2, S1, "physics_wipeout", "Hash_472174920C68FBE3", Take::keep, nullptr, "only off the board"},
    {S2, S1, "physics_push", "Hash_501D5581043D7D3C", Take::keep, nullptr, "auto push only, and that is off"},
    {S2, S1, "physics_wipeout_control", "*", Take::keep, nullptr, kBailControl},
    {S2, S1, "physics_skeleton_drives", "Hash_138976EAF99DF926", Take::keep, nullptr, kBailControl},
    {S2, S1, "physics_skeleton_drives", "Hash_14A2DDDD0A35C267", Take::keep, nullptr, kBailControl},
    {S2, S1, "physics_skeleton_drives", "Hash_1E6BDF62043784FC", Take::keep, nullptr, kBailControl},
    {S2, S1, "physics_skeleton_drives", "Hash_24D5AA7F214A901C", Take::keep, nullptr, kBailControl},
    {S2, S1, "physics_skeleton_drives", "Hash_28446A9E25DCC04C", Take::keep, nullptr, kBailControl},
    {S2, S1, "physics_skeleton_drives", "Hash_6C6CCD16A0A438AD", Take::keep, nullptr, kBailControl},
    {S2, S1, "physics_skeleton_drives", "Hash_7379F8AB250BF611", Take::keep, nullptr, kBailControl},
    {S2, S1, "physics_skeleton_drives", "Hash_B59D493B3DB372C8", Take::keep, nullptr, kBailControl},
    {S2, S1, "physics_skeleton_drives", "Hash_BD3E4F132848A588", Take::keep, nullptr, kBailControl},
    {S2, S1, "physics_skeleton_drives", "Hash_C313093118C7A83F", Take::keep, nullptr, kBailControl},
    {S2, S1, "physics_skeleton_drives", "Hash_C4B564DFD233CF04", Take::keep, nullptr, kBailControl},
    {S2, S1, "physics_skeleton_drives", "Hash_D7652B4B19BB4747", Take::keep, nullptr, kBailControl},
    {S2, S1, "physics_skeleton_drives", "Hash_E1B89BB09D725EEC", Take::keep, nullptr, kBailControl},
    {S2, S1, "animation", "+", Take::keep, nullptr, kCloth},
    {S2, S1, "animation", "Hash_6A2709ED5063AB39", Take::keep, nullptr, kCloth}, {S2, S1, "animation", "Hash_0A3B2EE493FE9C21", Take::keep, nullptr, kCloth},
    {S2, S1, "animation", "Hash_87DA9498F88CBDE0", Take::keep, nullptr, kCloth}, {S2, S1, "animation", "Hash_E54A3DD80D673D46", Take::keep, nullptr, kCloth},
    {S2, S1, "animation", "Hash_5097AF14045764C0", Take::keep, nullptr, kCloth}, {S2, S1, "animation", "Hash_B6D35F12FEC8984A", Take::keep, nullptr, kCloth},
    {S2, S1, "animation", "Hash_2B2ED5CA1C21E528", Take::keep, nullptr, kCloth}, {S2, S1, "animation", "Hash_5A3F7C021FA0FEBB", Take::keep, nullptr, kCloth},
    {S2, S1, "animation", "Hash_9DA21350E4748C53", Take::keep, nullptr, kCloth}, {S2, S1, "animation", "Hash_5C0C9C42432E8436", Take::keep, nullptr, kCloth},
    {S2, S1, "animation", "Hash_DC43643062B754D3", Take::keep, nullptr, kCloth}, {S2, S1, "animation", "Hash_B81E6D35A7EA3218", Take::keep, nullptr, kCloth},
    {S2, S1, "animation", "Hash_E89D3AAAC26C6692", Take::keep, nullptr, kCloth}, {S2, S1, "animation", "Hash_28517BF2B4E09667", Take::keep, nullptr, kCloth},
    {S2, S1, "animation", "Hash_E001F01F3D4407F5", Take::keep, nullptr, kCloth}, {S2, S1, "animation", "Hash_0421308BAA2EC185", Take::keep, nullptr, kCloth},
    {S2, S1, "animation", "Hash_4E2ABF4BFAAF14F8", Take::keep, nullptr, kCloth}, {S2, S1, "animation", "Hash_048D1BCB54E0B1CE", Take::keep, nullptr, kCloth},

    // ---- Skate 2 only
    {S2, no, "physics_bodyspin", "Hash_3974F0228331EB22", Take::keep, nullptr, "EasyBodySpins' curve, and that is off"},
    {S2, no, "physics_bodyspin", "Hash_BEA30B5DC6AFF26A", Take::keep, nullptr, "EasyBodySpins' curve, and that is off"},
    {S2, no, "physics_bodyspin", "Hash_D7C6855B7814D048", Take::keep, nullptr, "EasyBodySpins' curve, and that is off"},
    {S2, no, "physics_footplantmanager", "Hash_8EFBEFBEA4F7E70E", Take::keep, nullptr, kNotRead},
    {S2, no, "physics_skatecontroller", "Hash_5DD7F2ABBCFD9C78", Take::keep, nullptr, kNotRead},
    {S2, no, "physics_biped", "*", Take::keep, nullptr, "Skate 3's walking code, not used on this set (skate2_offboard_*.hpp); Skate 2 has no such class"},
    {S2, no, "physics_state_offboard", "TurnVsStickAngle", Take::keep, nullptr, "Skate 3's walking code, not used on this set (skate2_offboard_*.hpp); Skate 2 has no such number"},
    {S2, no, "physics_state_offboard", "Hash_DF759B46440F16E9", Take::keep, nullptr, "Skate 3's walking code, not used on this set (skate2_offboard_*.hpp); Skate 2 has no such number"},
    {S2, no, "physics_state_offboard_air", "Hash_AB0D9EAEBFC584E9", Take::keep, nullptr, "Skate 3's walking code, not used on this set (skate2_offboard_*.hpp); Skate 2 has no such number"},
    {S2, no, "camera_shots", "Hash_D70C95EDC16A7DFC", Take::zero, nullptr, "S2 WriteToShot reads nine reference weights, not this tenth"},
    {S2, no, "camera_shots", "OptionAvoidanceOverride", Take::zero, nullptr, "S2 WriteToShot: no shot of its own turns the avoidance off"},
    {S2, no, "camera_shots", "+", Take::keep, nullptr, "shots Skate 2's camera graphs never name"},
    {S2, no, "camera_tracker", "FastSpeedClamp", Take::keep, nullptr, kNotRead},
    {S2, no, "camera_tracker", "Hash_E2D9D0FAAB8CB7F3", Take::keep, nullptr, kNotRead},
    {S2, no, "camera_tracker", "FastAccelerationClampMax", Take::keep, nullptr, kNotRead},

    // ---- the score (SKATE1_PHYSICS.md / SKATE2_PHYSICS.md, "Scoring")
    {S2, S1, "scoring2_states", "AirToCleanLandingPointScale", Take::one, nullptr, "S1 827A3508, S2 82BAFCA0: no factor for a clean landing"},
    {S2, S1, "scoring_trick", "+", Take::keep, nullptr, "past the end of the older game's trick table, never scored"},
    {S2, no, "scoring_trick", "Hash_227643980ACFAEA6", Take::keep, nullptr, kNotRead},
    {S2, no, "scoring_trick", "Hash_79C3B974BE9C1E20", Take::keep, nullptr, kNotRead},
    {S2, no, "scoring_trick", "Hash_F53ACA6D07A92115", Take::keep, nullptr, kNotRead},
    // ---- Skate 1 only: what the game does not have
    {no, S1, "physics_biped", "*", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_state_offboard", "*", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_state_offboard_air", "*", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_state_offboard_jump", "*", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_state_offboard_pushing", "*", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_skatecontroller", "*", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_landingondeck", "*", Take::keep, nullptr, kOffBoard},
    {no, S1, "anim_moveobjects", "*", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_footplantmanager", "*", Take::keep, nullptr, kLip},
    {no, S1, "physics_handplantmanager", "*", Take::keep, nullptr, kLip},
    {no, S1, "physics_handplantpositionselector", "*", Take::keep, nullptr, kLip},
    {no, S1, "physics_handplanttrajectory", "*", Take::keep, nullptr, kLip},
    {no, S1, "physics_state_boneless", "*", Take::keep, nullptr, kLip},
    {no, S1, "anim_handplant", "*", Take::keep, nullptr, kLip},
    {no, S1, "physics_state_skitching", "*", Take::keep, nullptr, kSkitch},
    {no, S1, "anim_skitching", "*", Take::keep, nullptr, kSkitch},
    {no, S1, "physics_skaterik", "*", Take::keep, nullptr, kNotRead},
    {no, S1, "anim_wipeout", "*", Take::keep, nullptr, kBailControl},
    {no, S1, "anim_motion", "+", Take::keep, nullptr, "finger flips, hippy flips, walking: not in Skate 1"},
    {no, S1, "anim_motion", "Hash_3153BF8F1D1BD2E3", Take::keep, nullptr, kNotRead},
    {no, S1, "anim_motion", "Hash_320F3450E99AB013", Take::keep, nullptr, kNotRead},
    {no, S1, "anim_motion", "Hash_F2CDCA4243861327", Take::keep, nullptr, kNotRead},
    {no, S1, "anim_motion", "Hash_E0C1407B688858AD", Take::keep, nullptr, kHippy},
    {no, S1, "anim_motion", "antic_length_to_hippy_height", Take::keep, nullptr, kHippy},
    {no, S1, "anim_motion", "offboard_preland_disttocom_vel_multiplier", Take::keep, nullptr, kOffBoard},
    {no, S1, "anim_motion", "landingondeck_disttocog", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_jump", "HippyJumpMinHeight", Take::keep, nullptr, kHippy},
    {no, S1, "physics_jump", "Hash_7461BF1DEF2599D0", Take::keep, nullptr, kNotRead},
    {no, S1, "physics_animation", "LandingOnDeckBLendVsTime", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_animation", "Hash_67E37E9B7D679C93", Take::keep, nullptr, kNotRead},
    {no, S1, "physics_animation", "Hash_57DE6FA1C14EE909", Take::keep, nullptr, kNotRead},
    {no, S1, "physics_airstates", "Hash_136FA41A2878E71E", Take::keep, nullptr, kNotRead},
    {no, S1, "physics_airstates", "Hash_0E3C6CBCE1494428", Take::keep, nullptr, kNotRead},
    {no, S1, "physics_airstates", "Hash_BAC43A7A1C428AAF", Take::keep, nullptr, kNotRead},
    {no, S1, "physics_airstates", "Hash_F92BFCF1F71C9361", Take::keep, nullptr, kNotRead},
    {no, S1, "physics_feet", "LandingOnDeckOffset", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_feet", "LandingOnDeckEffectScalar", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_skeleton", "SkateRootYOffset", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_skeleton", "SkateRootCapsuleRadius", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_skeleton", "SkateRootCapsuleLength", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_skeleton", "Hash_7D9DA127EDF84236", Take::keep, nullptr, kNotRead},
    {no, S1, "physics_skeleton", "TruckTiltWobbleScalar", Take::keep, nullptr, "scales the deck wobble, and that is 0"},
    {no, S1, "physics_wipeout", "Hash_F784AC3BA4422FFD", Take::keep, nullptr, kNotRead},
    {no, S1, "physics_wipeout", "MaxSpeedLandingOnBoard", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_wipeout", "Wipeout_OB_VehicleScalar", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_wipeout", "Wipeout_OB_VehicleContact", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_wipeout", "Wipeout_OB_SkeletonMaxDisp", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_wipeout", "Wipeout_OB_SkeletonMaxContactArms", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_wipeout", "Wipeout_OB_SkeletonMaxContact", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_wipeout", "Wipeout_OB_MinSpeed", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_wipeout", "Wipeout_OB_MaxSquash", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_wipeout", "Wipeout_OB_Air_SkelMaxDisp", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_wipeout", "Wipeout_OB_Air_SkelMaxContact", Take::keep, nullptr, kOffBoard},
    {no, S1, "physics_wipeout", "Wipeout_OB_Air_MinSpeed", Take::keep, nullptr, kOffBoard},
    {no, S1, "scoring2_general", "Hash_29393DF3CCC7DD23", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_general", "Hash_420081C3A296242D", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_general", "Hash_5B1D5B4F677CAE0D", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_general", "Hash_63FEBE7C89F629D0", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_general", "Hash_9739773F95059C11", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_general", "Hash_B19D46D63A0E40B6", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_general", "Hash_BFA1EF35275B3327", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_general", "Hash_D588009EC03AA21A", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_general", "Hash_DBCBF5C18A92F66C", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_general", "Hash_E4F1A7B85E6528E3", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_general", "Hash_ED96AA62C183874E", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_general", "Hash_FBFCD022A138FD8D", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_states", "Hash_004A238881254FB5", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_states", "HandplantMomentumCountdown", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_states", "Hash_092D5E5FDE988D1B", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_states", "Hash_0BA6F149F1462EB0", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_states", "Hash_16CB3F5D3D560676", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_states", "HippyFlipBonusScale", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_states", "Hash_1F647002596E4157", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_states", "Hash_2B55A2C725912CBF", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_states", "Hash_2BE55EDC393F3D9B", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_states", "Hash_2D52116C69E3E1BE", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_states", "OffboardMomentumCountdown", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_states", "Hash_3BD67FAE1E671F26", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_states", "Hash_44746535286E1613", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_states", "Hash_67EBCA6DBB3EE9F1", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_states", "Hash_7E17CC5298BBA36E", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_states", "Hash_91529F3BD9F4DD25", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_states", "HandplantTimeScore", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_states", "HandplantLineCountdown", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_states", "OffboardLineCountdown", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_states", "Hash_BA0B9725B1F7ABA7", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_states", "Hash_C5BEC05471041171", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_states", "Hash_E5897F067B3C4F77", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring2_states", "Hash_F1F451420D10D2C5", Take::keep, nullptr, kNoScore}, {no, S1, "scoring2_states", "Hash_F577378023AADAA2", Take::keep, nullptr, kNoScore},
    {no, S1, "scoring_trick", "MenuCategory", Take::keep, nullptr, kGuide}, {no, S1, "scoring_trick", "Hash_2702723D1A7F0ABF", Take::keep, nullptr, kGuide},
    {no, S1, "scoring_trick", "Hash_3B71EA27D53D7C4F", Take::keep, nullptr, kGuide}, {no, S1, "scoring_trick", "Hash_3D3A79F16DCB54BB", Take::keep, nullptr, kGuide},
    {no, S1, "scoring_trick", "Hash_603E2BA77B355EB5", Take::keep, nullptr, kGuide}, {no, S1, "scoring_trick", "Hash_7B9298C7883E2FA2", Take::keep, nullptr, kGuide},
    {no, S1, "scoring_trick", "Hash_7D720D4151F968EA", Take::keep, nullptr, kGuide}, {no, S1, "scoring_trick", "Hash_821ABE0B4B9D67D4", Take::keep, nullptr, kGuide},
    {no, S1, "scoring_trick", "Hash_8C3025DB4D1761AF", Take::keep, nullptr, kGuide}, {no, S1, "scoring_trick", "Hash_A2C5C22C5BE725F8", Take::keep, nullptr, kGuide},
    {no, S1, "scoring_trick", "Hash_B415B189CFA427F7", Take::keep, nullptr, kGuide}, {no, S1, "scoring_trick", "Hash_B91DF5222FE184E3", Take::keep, nullptr, kGuide},
    {no, S1, "scoring_trick", "Hash_F0A9EB2C4BAFA529", Take::keep, nullptr, kGuide}, {no, S1, "scoring_trick", "Hash_F216FED54DCBEB50", Take::keep, nullptr, kGuide},
    {no, S1, "scoring_trick", "Hash_227643980ACFAEA6", Take::keep, nullptr, kGuide}, {no, S1, "scoring_trick", "Hash_79C3B974BE9C1E20", Take::keep, nullptr, kGuide},
    {no, S1, "scoring_trick", "Hash_F53ACA6D07A92115", Take::keep, nullptr, kGuide},
    // ---- Skate 1 only: where it keeps the number, or what its code does instead
    {no, S1, "physics_airstates", "MaxHeadingAdjustVsUpY", Take::from, "physics_airstates/default.MaxHeadingAdjustAngle", "S1 knownair.cpp: one limit on every slope"},
    {no, S1, "physics_animation", "HookSoftDmp", Take::hook_damping, nullptr, "S1 physicsskeletondrives.cpp HookSetLinearSoftHips"},
    {no, S1, "physics_animation", "ScaleQuicknessAtSpeed", Take::one, nullptr, "no such curve in the class (INFERRED)"},
    {no, S1, "physics_pumping", "PumpVsVel", Take::one, nullptr, "S1 physicspumping.cpp has no such curve"},
    {no, S1, "physics_pumping", "PumpVsTime", Take::one, nullptr, "S1 physicspumping.cpp has no such curve"},
    {no, S1, "physics_trajectory", "TrajectoryMaxDrop", Take::never, nullptr, "S1 SetupFakeBodyPrediction is given TrajectoryMaxTime only"},
    {no, S1, "physics_wipeout", "Wipeout_GrindXZDeck", Take::never, nullptr, "S1 CheckForGrindWipeout has no such test"},
    {no, S1, "physics_wipeout", "Wipeout_GroundVehicleScalar", Take::one, nullptr, kNoFactor},
    {no, S1, "physics_wipeout", "WipeoutGroundLightDMOScalar", Take::one, nullptr, kNoFactor},
    {no, S1, "physics_wipeout", "WipeoutAirLightDMOScalar", Take::one, nullptr, kNoFactor},
    {no, S1, "physics_wipeout", "Wipeout_GroundSkitchingScalar", Take::one, nullptr, kNoFactor},
    {no, S1, "physics_wipeout", "Wipeout_GroundSkitchingScalarArms", Take::one, nullptr, kNoFactor},
    {no, S1, "physics_wipeout", "DeckAccSkitchScalar", Take::one, nullptr, kNoFactor},
    {no, S1, "physics_wipeout", "Wipeout_GroundSkitchingContact", Take::from, "physics_wipeout/default.Wipeout_GroundVehicleContact", "S1 CheckForVehicleWipeout: one limit"},
    {no, S1, "physics_wipeout", "LinearDrag", Take::zero, nullptr, "S1 wipeoutground.cpp: linear drag only once the bail is over"},
    {no, S1, "physics_skeleton", "SmallObjectMassThreshold", Take::zero, nullptr, "S1 physicsskeletoncollision.cpp weighs no objects"},
    {no, S1, "physics_deck_wobble", "*", Take::zero, nullptr, "no such class: the deck does not wobble by itself"},
    {no, S1, "physics_skeletonik", "FootOnDeckPadding", Take::from, "physics_skeleton/default.FootOnDeckPadding", "same field, other class"},
    {no, S1, "physics_skeletonik", "PostIKPadding", Take::from, "physics_skeleton/default.PostIKPadding", "same field, other class"},
    {no, S1, "physics_skeletonik", "IKOnPadding", Take::from, "physics_skeleton/default.IKOnPadding", "same field, other class"},
    {no, S1, "physics_skeletonik", "IKOffPadding", Take::from, "physics_skeleton/default.IKOffPadding", "same field, other class"},
    {no, S1, "physics_skeletonik", "WipeoutFeetOffset", Take::from, "physics_skeleton/default.WipeoutFeetOffset", "same field, other class"},
    {no, S1, "physics_skeletonik", "FeetIKMaxBlendDelta", Take::from, "physics_skeleton/default.FeetIKMaxBlendDelta", "same field, other class"},
    {no, S1, "physics_skeletonik", "FeetIKMaxBlendDeltaOut", Take::from, "physics_skeleton/default.FeetIKMaxBlendDelta", "one rate, in and out (INFERRED)"},
    {no, S1, "physics_skeletonik", "IKBoneOnDeckBBox", Take::from, "physics_feetiK/postphysicsik.IKBoneOnDeckBBox", "same field, other class"},
    // ---- Skate 1 only: not known yet (s12-skate1)
    {no, S1, "physics_bodyspin", "*", Take::keep, nullptr, "OPEN: Skate 1 spins by MaxSpinSpeed and BodySpinInputFilter, logic of its own"},
    {no, S1, "inputlistener", "*", Take::keep, nullptr, "OPEN: stick limits, no such class"},
    {no, S1, "anim_carving", "slowMagMap", Take::keep, nullptr, "OPEN: Skate 1 has no stick map for turning"},
    {no, S1, "anim_carving", "slowAngleMap", Take::keep, nullptr, "OPEN: Skate 1 has no stick map for turning"},
    {no, S1, "anim_carving", "slowAngleOffset", Take::keep, nullptr, "OPEN: Skate 1 has no stick map for turning"},
    {no, S1, "anim_carving", "quickMagMap", Take::keep, nullptr, "OPEN: Skate 1 has no stick map for turning"},
    {no, S1, "anim_carving", "quickAngleMap", Take::keep, nullptr, "OPEN: Skate 1 has no stick map for turning"},
    {no, S1, "anim_carving", "quickAngleOffset", Take::keep, nullptr, "OPEN: Skate 1 has no stick map for turning"},
    {no, S1, "physics_feet", "AbsorptionFootForceScalar", Take::keep, nullptr, "OPEN: Skate 1's states pass the factor themselves"},
    {no, S1, "physics_feet", "AbsorptionFootForceRearScalar", Take::keep, nullptr, "OPEN: Skate 1's states pass the factor themselves"},
    {no, S1, "physics_trajectory", "RequiredAngleVsHeight", Take::keep, nullptr, "OPEN: when a grind may take you by its height"},
    {no, S1, "physics_skeleton_drives", "root_drive_start_scalar", Take::keep, nullptr, "OPEN: the bail's root drives"},
    {no, S1, "physics_skeleton_drives", "root_drive_scalar", Take::keep, nullptr, "OPEN: the bail's root drives"},
    {no, S1, "physics_skeleton_drives", "root_drive_controlled_scalar", Take::keep, nullptr, "OPEN: the bail's root drives"},
    {no, S1, "physics_skeleton_drives", "root_drive_end_scalar", Take::keep, nullptr, "OPEN: the bail's root drives"},
    {no, S1, "physics_skeleton_drives", "CollisionSoftDisp", Take::keep, nullptr, "OPEN: constants in S1 physicsbonedrives.cpp"},
    {no, S1, "physics_skeleton_drives", "CollisionSoftStrength", Take::keep, nullptr, "OPEN: constants in S1 physicsbonedrives.cpp"},
    {no, S1, "physics_skeleton_drives", "RagdollSoftDisp", Take::keep, nullptr, "OPEN: constants in S1 physicsbonedrives.cpp"},
    {no, S1, "physics_skeleton_drives", "RagdollSoftStrength", Take::keep, nullptr, "OPEN: constants in S1 physicsbonedrives.cpp"},
    {no, S1, "physics_wipeout", "DynamicDriveWeightVelControlled", Take::keep, nullptr, "OPEN: how the bail's drives fade"},
    {no, S1, "physics_wipeout", "DynamicDriveWeightVelCollision", Take::keep, nullptr, "OPEN: how the bail's drives fade"},
    {no, S1, "physics_wipeout", "TeleportMinTimeForAutoReset", Take::keep, nullptr, "OPEN: getting up by itself after a bail"},
    {no, S1, "physics_wipeout", "TeleportMinTimeAfterSettlingForAutoReset", Take::keep, nullptr, "OPEN: getting up by itself after a bail"},
    {no, S1, "physics_wipeout", "TeleportAutoResetFadeOutTime", Take::keep, nullptr, "OPEN: getting up by itself after a bail"},
};

std::string game(PhysicsSet set) { return set == PhysicsSet::skate2 ? "Skate 2" : "Skate 1"; }

// "Hash_X" is the hash itself, anything else hashes (anim::numeric_name, which lives above this library).
std::uint64_t key(std::string_view name) {
    return name.starts_with("Hash_") ? std::strtoull(std::string(name.substr(5)).c_str(), nullptr, 16) : assets::attrib_hash64(name);
}

float number(std::span<const std::uint8_t> b, std::size_t word) {
    if (b.size() < word * 4 + 4) throw std::runtime_error("a number is cut short");
    return std::bit_cast<float>(std::uint32_t{b[word * 4]} << 24 | std::uint32_t{b[word * 4 + 1]} << 16 | std::uint32_t{b[word * 4 + 2]} << 8 | b[word * 4 + 3]);
}
void put(Bytes& b, std::size_t word, float v) {
    const auto u = std::bit_cast<std::uint32_t>(v);
    for (std::size_t i = 0; i < 4; ++i) b.at(word * 4 + i) = static_cast<std::uint8_t>(u >> (24 - 8 * i));
}
// Curves: N x then N y, after four words of editor range in the PointNeg ones (N is a multiple of 4, so 16 odd bytes tell).
bool is_curve(const AttribDatabase& db, const AttribFieldDef& f) { return db.name(f.type).find("GraphData") != std::string::npos; }
struct Curve { std::size_t x, y, count; };
Curve curve_words(std::size_t bytes) {
    const std::size_t head = bytes % 32 ? 4 : 0, n = (bytes / 4 - head) / 2;
    return {head, head + n, n};
}
// `like` with its number, or all its curve's y, replaced.
Bytes filled(Bytes like, bool curve, float v) {
    if (!curve) put(like, 0, v);
    else for (std::size_t i = 0, y = curve_words(like.size()).y, n = curve_words(like.size()).count; i < n; ++i) put(like, y + i, v);
    return like;
}

// Both files of the older vault, for the cache manifest.
struct Older { std::shared_ptr<const AttribDatabase> db; std::string stamp; };
Older older(PhysicsSet set) {
    const auto name = game(set);
    std::optional<fs::path> data;
    try {
        data = set == PhysicsSet::skate2 ? assets::find_skate2_data() : assets::find_skate1_data();
    } catch (const std::exception&) {}
    if (!data) throw std::runtime_error(name + " physics needs your own copy of " + name + ". Set its folder or disc image in the settings.");
    Older out;
    try {
        if (set == PhysicsSet::skate2) {
            out.db = assets::skate2_vault(*data);
            out.stamp = retail_cache::stamp(*data / "db" / "db.big");
        } else {
            const auto read = [&](const char* file) {
                skate3::io::ifstream in(*data / "db" / file, std::ios::binary);
                Bytes b{std::istreambuf_iterator<char>(in), {}};
                if (b.empty()) throw std::runtime_error(std::string("no db/") + file);
                out.stamp += retail_cache::stamp(*data / "db" / file) + " ";
                return b;
            };
            const auto vlt = read("skater.vlt"), bin = read("skater.bin");
            out.db = std::make_shared<const AttribDatabase>(AttribDatabase::load(vlt, bin, vlt, bin));
        }
    } catch (const std::exception& e) {
        throw std::runtime_error("Your copy of " + name + " is damaged or incomplete (" + e.what() + ").");
    }
    // Skate 3 alone has physics_mode, Skate 1 alone has no physics_bodyspin.
    const auto has = [&](const char* cls) { return out.db->find_class(assets::attrib_hash64(cls)) != nullptr; };
    if (!has("physics_jump") || has("physics_mode") || has("physics_bodyspin") != (set == PhysicsSet::skate2))
        throw std::runtime_error("The " + name + " folder in the settings holds another game.");
    return out;
}

struct Overlay {
    const AttribDatabase& now; // Skate 3's, untouched
    const AttribDatabase& old;
    PhysicsSet set;

    const Decision* decision(const char* cls, std::uint64_t field) const {
        for (const auto& d : kDecisions)
            if ((set == PhysicsSet::skate2 ? d.skate2 : d.skate1) && std::string_view(d.cls) == cls && key(d.field) == field) return &d;
        return nullptr;
    }
    // The older game's bytes of one of its fields; an attribute nobody set reads as zeros (Attrib::DefaultDataArea).
    Bytes older_bytes(const AttribCollection& c, const AttribFieldDef& f) const {
        const auto v = old.resolve_field(c, f.key);
        if (!v) return Bytes(f.size, 0);
        return Bytes(v->value->raw.begin(), v->value->raw.begin() + std::min<std::ptrdiff_t>(f.size, static_cast<std::ptrdiff_t>(v->value->raw.size())));
    }
    Bytes older_bytes(std::string_view source) const { // "class/record.field"
        const auto slash = source.find('/'), dot = source.find('.');
        const auto cls = source.substr(0, slash), record = source.substr(slash + 1, dot - slash - 1), field = source.substr(dot + 1);
        const auto* c = old.find_collection(cls, record);
        const auto* def = c ? old.find_class(c->class_key)->field(key(field)) : nullptr;
        if (!def) throw std::runtime_error("no " + std::string(source));
        return older_bytes(*c, *def);
    }
    float older_number(std::string_view source) const { return number(older_bytes(source), 0); }

    // `raw` = the older game's bytes for a field of the same name, `like` = Skate 3's.
    Bytes converted(const Bytes& raw, Bytes like, bool curve, std::string_view cls) const {
        if (cls == "physics_skeleton_drives" && like.size() == 36 && raw.size() != 4) {
            // SkeletonDriveData. Skate 3: start, bail, steered, end, ONE MORE (the steered limbs', Skate 3's own: stays), collision
            // local, collision root, compliant, priority. Skate 2: the same without that one. Skate 1: bail, start, then from
            // collision local on; it has no steered and end strength, so both are the bail's (INFERRED).
            constexpr int two[]{0, 1, 2, 3, -1, 4, 5, 6, 7}, first[]{1, 0, 0, 0, -1, 2, 3, 4, 5};
            const auto& from = raw.size() == 32 ? two : first;
            if (raw.size() != 32 && raw.size() != 24) throw std::runtime_error("unknown drive record");
            for (std::size_t w = 0; w < 9; ++w)
                if (from[w] >= 0) std::copy_n(raw.begin() + from[w] * 4, 4, like.begin() + static_cast<std::ptrdiff_t>(w * 4));
            return like;
        }
        for (std::size_t w = 0; curve && w < raw.size() / 4; ++w)
            if (!std::isfinite(number(raw, w))) throw std::runtime_error("not a number");
        if (curve && raw.size() == 4) return filled(std::move(like), true, number(raw, 0)); // one number in Skate 1, a curve since
        if (raw.size() > like.size() || (raw.size() < like.size() && raw.size() >= 4)) throw std::runtime_error("a value of another size");
        std::fill(like.begin(), like.end(), std::uint8_t{0}); // a bool is one byte, in four when stored on its own
        std::copy(raw.begin(), raw.end(), like.begin());
        return like;
    }
    Bytes decided(const Decision& d, const AttribFieldDef& f, Bytes like) const {
        const bool curve = is_curve(now, f), flag = f.size == 1;
        const auto fill = [&](float v) {
            if (flag) { std::fill(like.begin(), like.end(), std::uint8_t{0}); like[0] = v != 0.f; return like; }
            if (!curve && f.size != 4) throw std::runtime_error("not a number");
            return filled(std::move(like), curve, v);
        };
        switch (d.take) {
        case Take::keep: return like;
        case Take::zero: return fill(0.f);
        case Take::one: return fill(1.f);
        case Take::never: return fill(kNever);
        case Take::from: return converted(older_bytes(d.source), std::move(like), curve, {});
        case Take::mode_default: {
            const auto* c = now.find_collection("physics_mode", "default");
            const auto v = c ? now.resolve_field(*c, f.key) : std::nullopt;
            if (!v) throw std::runtime_error("no physics_mode/default");
            return converted(Bytes(v->value->raw.begin(), v->value->raw.end()), std::move(like), curve, {});
        }
        case Take::hook_damping: { // 2 * sqrt(spring) - spring * 0.016
            const float spring = older_number("physics_animation/default.HookSoftDsp");
            return fill(2.f * std::sqrt(spring) - spring * 0.016f);
        }
        case Take::landing_curve: {
            // bail when |angle| > good + graph((speed - from) / (to - from)) * (pi / 2 - good). Below `from` the older games do not
            // look at all; this curve is flat there (nearly a right angle), so the logic has to skip the test itself.
            const float from = older_number("physics_wipeout/default.MinSpeedBeforeCaringAboutLandingWipeout"),
                        to = older_number("physics_wipeout/default.MaxSpeedForLandingWipeout"),
                        good = older_number("physics_wipeout/default.MaxAngleForGoodLandingAtMaxSpeed");
            const auto graph = older_bytes("physics_wipeout/default.MaxLandingAngleForWipeoutGraph");
            const auto in = curve_words(graph.size()), out = curve_words(like.size());
            if (in.count != out.count || !(to > from)) throw std::runtime_error("unknown landing graph");
            for (std::size_t i = 0; i < in.count; ++i) {
                put(like, out.x + i, from + number(graph, in.x + i) * (to - from));
                put(like, out.y + i, good + number(graph, in.y + i) * (std::numbers::pi_v<float> / 2.f - good));
            }
            return like;
        }
        }
        throw std::logic_error("Take");
    }

    struct Value { std::uint64_t cls, record, field; Bytes raw; };
    void add(const char* cls, std::vector<Value>& out, std::string& undecided) const {
        const auto id = assets::attrib_hash64(cls);
        const auto* def = now.find_class(id);
        if (!def) throw std::runtime_error(std::string("db.big has no class ") + cls);
        const auto old_id = set == PhysicsSet::skate1 && std::string_view(cls) == "physics_feetik" ? assets::attrib_hash64("physics_feetiK") : id;
        const auto* old_def = old.find_class(old_id);
        for (const auto& c : now.collections()) {
            if (c.class_key != id) continue;
            const auto* old_c = old_def ? old.find_collection(old_id, c.key) : nullptr;
            for (const auto& f : def->fields) {
                if (f.is_array() || f.type == assets::attrib_hash64("EA::Reflection::Text")) continue;
                const auto v = now.resolve_field(c, f.key);
                const auto* old_f = old_c ? old_def->field(f.key) : nullptr;
                const auto name = [&] { return std::string(cls) + "/" + now.name(c.key) + "." + now.name(f.key); };
                if (!v) { // Skate 3 leaves it at 0, and so must the older game: there is no value to replace
                    if (old_f) for (const auto b : older_bytes(*old_c, *old_f)) if (b) { undecided += " " + name(); break; }
                    continue;
                }
                const Bytes like(v->value->raw.begin(), v->value->raw.end());
                try {
                    if (old_f) { out.push_back({id, c.key, f.key, converted(older_bytes(*old_c, *old_f), like, is_curve(now, f), cls)}); continue; }
                    const auto* d = decision(cls, f.key);
                    if (!d && !old_def) d = decision(cls, key("*"));
                    if (!d && old_def && !old_c) d = decision(cls, key("+"));
                    if (!d) { undecided += " " + name(); continue; }
                    out.push_back({id, c.key, f.key, decided(*d, f, like)});
                } catch (const std::exception& e) { throw std::runtime_error(name() + ": " + e.what()); }
            }
        }
    }
};

AttribDatabase overlay(PhysicsSet set, const fs::path& db_big, const AttribDatabase& old) {
    auto db = assets::load_attrib_database(db_big);
    std::vector<Overlay::Value> values;
    std::string undecided;
    try {
        const Overlay o{db, old, set};
        for (const auto* cls : kClasses) o.add(cls, values, undecided);
        if (set == PhysicsSet::skate2) for (const auto* cls : kCameraClasses) o.add(cls, values, undecided);
        if (!undecided.empty()) throw std::runtime_error("no value for" + undecided.substr(0, 400));
    } catch (const std::exception& e) {
        throw std::runtime_error("Your copy of " + game(set) + " is damaged or incomplete (" + e.what() + ").");
    }
    // Every record gets its own copy, so one that keeps Skate 3's value never inherits the older game's from its parent.
    for (auto& v : values) db.override_value(v.cls, v.record, v.field, std::move(v.raw));
    return db;
}
} // namespace

std::span<const Decision> decisions() { return kDecisions; }

std::string problem(PhysicsSet set) {
    if (set != PhysicsSet::skate3) try { (void)older(set); } catch (const std::exception& e) { return e.what(); }
    return {};
}

PhysicsData load(PhysicsSet set, const fs::path& db_big) {
    if (set == PhysicsSet::skate3) return {std::make_shared<const AttribDatabase>(assets::load_attrib_database(db_big)), nullptr};
    const auto old = older(set);
    return {std::make_shared<const AttribDatabase>(overlay(set, db_big, *old.db)), old.db};
}

retail_cache::Paths ensure(PhysicsSet set, const fs::path& game_big_dir, const fs::path& root, std::ostream& log) {
    auto stock = retail_cache::ensure(game_big_dir, root, log);
    if (set == PhysicsSet::skate3) return stock;
    const auto old = older(set);
    const auto db_big = game_big_dir / "db.big";
    const auto own = root.parent_path() / (root.filename().string() + "-" + std::string(to_text(set)));
    retail_cache::build_folder(own, std::string(kVersion) + "\n" + retail_cache::version() + "\ndb " + retail_cache::stamp(db_big) + "\n" +
                                        std::string(to_text(set)) + " " + old.stamp + "\n", [&](const fs::path& work) {
        const auto p = retail_cache::paths(work);
        auto db = overlay(set, db_big, *old.db);
        skate3::io::ifstream tpose(stock.phys_tpose, std::ios::binary); // Skate 3's skater and rig, on the older game's numbers
        retail_cache::write_skater_profile(db, std::string(std::istreambuf_iterator<char>(tpose), {}), p.skater_profile);
        retail_cache::write_board_profile(db, retail_cache::deck_seed(), p.board_profile, nullptr, set == PhysicsSet::skate1);
        retail_cache::write_camera_profile(db, p.camera_profile);
    }, log);
    const auto p = retail_cache::paths(own);
    stock.skater_profile = p.skater_profile;
    stock.board_profile = p.board_profile;
    stock.camera_profile = p.camera_profile;
    return stock;
}

} // namespace skate3::physics_data
