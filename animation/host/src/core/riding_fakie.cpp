// skate-core animation/riding_fakie.rs (UpdateRidingFakie 82BB2330).
#include "skate3/anim/core/riding_fakie.hpp"

namespace skate3::anim::core::riding_fakie {
namespace {
// native_arithmetic.rs dot3.
float dot3(const std::array<float, 4>& left, const std::array<float, 4>& right) {
    return left[0] * right[0] + left[1] * right[1] + left[2] * right[2];
}
} // namespace

std::optional<bool> State::update(const Physical& physical, float dt, const Settings& settings) {
    bool eligible;
    if (physical.category == 5) {
        after_teleport = 0.0f;
        eligible = false;
    } else {
        eligible = after_teleport > settings.after_teleport_seconds;
        after_teleport += dt;
    }
    if (!eligible) {
        slowly_backwards = 0.0f;
        return false;
    }
    if (physical.skate2) {
        // 82AB45A0: on the wheels, in a 50-50 (0) and in a 5-0 (3); anywhere else, in the air too, the stance stays as it was.
        const bool rolling = (physical.category == 1 && !physical.doing_trick) ||
                             (physical.category == 3 && (physical.grind_family == 0 || physical.grind_family == 3));
        if (!rolling || physical.forward_speed >= -settings.low_speed) {
            slowly_backwards = 0.0f;
            return rolling ? std::optional(false) : std::nullopt;
        }
        if (physical.forward_speed < -settings.high_speed) {
            slowly_backwards = 0.0f;
            return true;
        }
        slowly_backwards += dt;
        return slowly_backwards > settings.slowly_backwards_seconds;
    }
    const bool riding = physical.category == 1 || physical.category == 2;
    const bool allowed = (riding || (physical.category == 6 && physical.grind_state == 503)) && !physical.doing_trick;
    if (!allowed) {
        slowly_backwards = 0.0f;
        if (!riding) return false;
        return std::nullopt;
    }
    const auto& velocity = physical.category == 1 ? physical.deck_velocity : physical.external_velocity;
    const float projection = dot3(velocity, physical.board_axis);
    if (physical.ground_projected_speed > settings.high_speed && projection < -0.5f) {
        slowly_backwards = 0.0f;
        return true;
    }
    if (physical.ground_projected_speed > settings.low_speed && projection < -0.5f) {
        slowly_backwards = dt + slowly_backwards;
        return slowly_backwards > settings.slowly_backwards_seconds;
    }
    slowly_backwards = 0.0f;
    return false;
}

} // namespace skate3::anim::core::riding_fakie
