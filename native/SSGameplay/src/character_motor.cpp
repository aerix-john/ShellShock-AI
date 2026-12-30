#include "shellshock/gameplay/character_motor.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace shellshock::gameplay {
namespace {

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

void validate_delta(float delta_seconds) {
    if (!std::isfinite(delta_seconds) || delta_seconds <= 0.0F) {
        throw std::invalid_argument("Character update delta must be finite and positive");
    }
}

void validate_tuning(const CharacterTuning& tuning) {
    if (!std::isfinite(tuning.walk_speed) || tuning.walk_speed <= 0.0F ||
        !std::isfinite(tuning.sprint_speed) || tuning.sprint_speed < tuning.walk_speed ||
        !std::isfinite(tuning.ground_response) || tuning.ground_response <= 0.0F ||
        !std::isfinite(tuning.air_control) || tuning.air_control < 0.0F ||
        tuning.air_control > 1.0F ||
        !std::isfinite(tuning.jump_speed) || tuning.jump_speed < 0.0F) {
        throw std::invalid_argument("Character movement tuning is invalid");
    }
}

} // namespace

CharacterMotor::CharacterMotor(
    physics::PhysicsWorld& world,
    physics::BodyId body_id,
    CharacterTuning tuning)
    : world_(&world),
      body_id_(body_id),
      tuning_(tuning) {
    validate_tuning(tuning_);
    if (world_->body(body_id_).is_static()) {
        throw std::invalid_argument("Character motor requires a dynamic rigid body");
    }
}

void CharacterMotor::update(
    const CharacterInput& input,
    const geometry::Vec3& camera_forward,
    const geometry::Vec3& camera_right,
    float fixed_delta_seconds) {
    validate_delta(fixed_delta_seconds);
    if (!std::isfinite(input.move_forward) ||
        !std::isfinite(input.move_right) ||
        input.move_forward < -1.0F || input.move_forward > 1.0F ||
        input.move_right < -1.0F || input.move_right > 1.0F ||
        !finite(camera_forward) || !finite(camera_right)) {
        throw std::invalid_argument("Character input or camera basis is invalid");
    }

    geometry::Vec3 forward{camera_forward.x, 0.0F, camera_forward.z};
    geometry::Vec3 right{camera_right.x, 0.0F, camera_right.z};
    if (forward.length() <= 1.0e-6F || right.length() <= 1.0e-6F) {
        throw std::invalid_argument("Camera basis must have a horizontal direction");
    }
    forward = forward.normalized();
    right = right.normalized();

    geometry::Vec3 movement =
        forward * input.move_forward + right * input.move_right;
    const float input_magnitude = movement.length();
    if (input_magnitude > 1.0F) {
        movement = movement * (1.0F / input_magnitude);
    }

    auto& body = world_->body(body_id_);
    const float target_speed =
        input.sprint ? tuning_.sprint_speed : tuning_.walk_speed;
    const geometry::Vec3 target_velocity = movement * target_speed;
    const geometry::Vec3 current_velocity = body.linear_velocity();
    const geometry::Vec3 horizontal_velocity{
        current_velocity.x, 0.0F, current_velocity.z
    };

    const float control = body.is_grounded() ? 1.0F : tuning_.air_control;
    const geometry::Vec3 velocity_error = target_velocity - horizontal_velocity;
    const geometry::Vec3 control_force =
        velocity_error * (body.mass() * tuning_.ground_response * control);
    world_->apply_force(body_id_, control_force);

    if (input.jump_pressed && body.is_grounded() && tuning_.jump_speed > 0.0F) {
        world_->apply_impulse(
            body_id_,
            {0.0F, body.mass() * tuning_.jump_speed, 0.0F});
    }
}

} // namespace shellshock::gameplay
