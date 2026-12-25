#pragma once
// Skate 1's own riding camera: retail GameCameraController 823B2630 with its shots, compass, anchors, rig, wall handling, framing and
// shake (823A2BF8 - 823CD8xx; research/SKATE1_PHYSICS.md, "Camera"). Its graph, shots, shake samples and settings are read from the
// player's own disc image at run time. It runs at the 60 steps a second Skate 1's code has built in.
#include "skate3/anim/stock_collections.hpp"
#include "skate3/camera_rig.hpp"

#include <array>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::viewer::skate1 {
using research::CamVec;

// The camera records of Skate 1 (`own`: physics_data::PhysicsData::own). Angles in radians.
struct CameraSettings {
    research::AngleSettings heading, elevation, pan, tilt; // camera_tracker
    research::CameraPointGraph8 push_curve, pump_curve, pan_curve;
    float push_duration{}, push_smoothing{}, pump_duration{}, pump_smoothing{}, pumping_minimum{};
    float height_offset{}, heading_response{}, turning_deadzone{}, roll_speed{};
    float lookahead{}, avoidance_smoothing{}, avoidance_ease_out{};
    float subject_speed{}, subject_acceleration{};
    float pan_umbra{}, pan_penumbra{}, pan_smoothing{};
    float lineup_time{}, lineup_speed{}, zone_minimum_speed{}, zone_maximum_speed{}, zone_size{}, zone_smoothing{};
    float distance_smoothing{};
    std::array<std::array<float, 4>, 4> amplitude_curve{}, frequency_curve{};
    float grind_shake{}, impulse{}, impulse_minimum{}, impulse_maximum{}, impulse_frequency{}, impulse_decay{};
    float amplitude_minimum{}, amplitude_maximum{}, amplitude_speed{}, frequency_minimum{}, frequency_maximum{}, frequency_speed{};
    float shake_rate{}, shake_translation{}, shake_rotation{}, shake_roll{};
    float deck_length{}, deck_width{}; // physicsdeck
    static CameraSettings load(const anim::StockCollections& own);
};

// The files of the player's own copy. read(): one sentence for the player in a std::runtime_error when they are missing or damaged.
struct CameraFiles {
    std::string graph; // data/script/camera/Default_cameragraph.xml
    std::string shots; // data/script/camera/Default_definitions.lua
    std::string shake; // data/camera/1.shk
    static CameraFiles read();
};

struct CameraShotValues {
    float arm_length{}, lens_length{};
    std::array<float, 4> smoothing{}; // direction, elevation, pan, tilt
    std::array<float, 7> weights{};   // head, hips, grind, centre of mass, board, trajectory, anchor
    float heading{}, elevation{}, dutch{}, framing_x{}, framing_y{};
    bool follow_in_air{}, mirror_for_stance{}, snap{}, use_previous{};
    unsigned collision{}, anchor{}, compass_north{};
    float world_heading{};                 // worked out each tick
    std::array<float, 4> arm{0, 0, 0, 1};
};
struct CameraShotDefinition {
    std::string name;
    unsigned type{}, blend_type{};
    float transition_time{}, blend_value{}, blend_smoothing{};
    CameraShotValues values;
    std::array<std::string, 5> children;
    std::array<float, 5> points{};
};
using CameraShots = std::map<std::string, CameraShotDefinition, std::less<>>;
CameraShots read_camera_shots(std::string_view text); // throws std::runtime_error

// A part of the skater's body as the camera feels for it: a ball, or a rod of half_length to either side of its middle.
struct CameraBodyPart {
    CamVec middle{}, axis{0, 0, 1};
    float half_length{}, radius{};
};

// What the physics and the animation publish for one tick (retail PhysOut), world space.
struct CameraInput {
    // The board: its frame as it rolls (Z the way it goes), its middle, velocity, turn rate.
    CamVec deck_x{1, 0, 0}, deck_y{0, 1, 0}, deck_z{0, 0, 1}, deck{}, velocity{}, angular_velocity{};
    CamVec up{0, 1, 0}, com{}, head{}, hips{}, hips_look{0, 0, 1}, root_y{0, 1, 0};
    CamVec ground_up{0, 1, 0}, last_ground_up{0, 1, 0}, last_ground{};
    bool airborne{}, starting_to_jump{}, preparing_to_jump{};
    // The predicted jump. collision_time is what is left of total_time.
    bool trajectory{};
    CamVec start{}, apex{}, landing{}, landing_normal{0, 1, 0}, air_heading{0, 0, 1};
    float air_time{}, total_time{}, collision_time{}, apex_time{};
    bool grinding{}, ledge{};
    unsigned grind_type{};
    CamVec grind_direction{0, 0, 1}, grind_position{}, grind_middle{}, ledge_high{};
    unsigned category{100}, state{};
    bool pushing{}, pushable_speed{}, manual{}, kickturning{}, wiping_out{}, teleported{}, on_road{};
    float pumping_acceleration{};
    float animation_turn{}, input_turn{}, input_kickturn{}, com_to_deck{};
    bool riding_fakie{}, mirrored{};
    CamVec gravity{0, -9.8f, 0};
    std::vector<CameraBodyPart> body;
};
// What Skate 3's camera is told as well; the caller adds the rest.
CameraInput camera_input(const research::CameraSubject& subject);

class Camera {
public:
    Camera(const CameraSettings& settings, const CameraFiles& files);
    ~Camera();
    Camera(Camera&&) noexcept;
    void set_collision(research::CameraCollisionFn line);
    void start_clean(); // as a new camera, for the start of a demo
    void tick(const CameraInput& input);   // what the viewer runs: one step, and a start or a return as one cut
    void update(const CameraInput& input); // one step of 1/60 s, as the game's
    const research::CameraView& view() const;
    const std::array<CamVec, 3>& basis() const; // x, up and the way it looks, as research::CameraRig::basis
    float fov_degrees() const;
    std::string shot() const;
    std::string describe() const; // for the log

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace skate3::viewer::skate1
