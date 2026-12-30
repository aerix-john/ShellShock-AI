#include "shellshock/gameplay/vehicle_controller.hpp"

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

void validate_tuning(const VehicleTuning& tuning) {
    if (!std::isfinite(tuning.maximum_forward_force) ||
        tuning.maximum_forward_force < 0.0F ||
        !std::isfinite(tuning.maximum_reverse_force) ||
        tuning.maximum_reverse_force < 0.0F ||
        !std::isfinite(tuning.maximum_brake_force) ||
        tuning.maximum_brake_force < 0.0F ||
        !std::isfinite(tuning.lateral_grip_rate) ||
        tuning.lateral_grip_rate < 0.0F ||
        !std::isfinite(tuning.handbrake_grip_rate) ||
        tuning.handbrake_grip_rate < 0.0F ||
        !std::isfinite(tuning.maximum_steering_torque) ||
        tuning.maximum_steering_torque < 0.0F ||
        !std::isfinite(tuning.steering_reference_speed) ||
        tuning.steering_reference_speed <= 0.0F ||
        !std::isfinite(tuning.maximum_forward_speed) ||
        tuning.maximum_forward_speed <= 0.0F ||
        !std::isfinite(tuning.maximum_reverse_speed) ||
        tuning.maximum_reverse_speed <= 0.0F) {
        throw std::invalid_argument("Vehicle tuning is invalid");
    }
}

void validate_delta(float delta_seconds) {
    if (!std::isfinite(delta_seconds) || delta_seconds <= 0.0F) {
        throw std::invalid_argument("Vehicle update delta must be finite and positive");
    }
}

} // namespace

ArcadeVehicleController::ArcadeVehicleController(
    physics::PhysicsWorld& world,
    physics::BodyId body_id,
    VehicleTuning tuning)
    : world_(&world),
      body_id_(body_id),
      tuning_(tuning) {
    validate_tuning(tuning_);
    if (world_->body(body_id_).is_static()) {
        throw std::invalid_argument("Vehicle controller requires a dynamic rigid body");
    }
}

void ArcadeVehicleController::update(
    const VehicleInput& input,
    float fixed_delta_seconds) {
    validate_delta(fixed_delta_seconds);
    if (!std::isfinite(input.throttle) ||
        !std::isfinite(input.steering) ||
        !std::isfinite(input.brake) ||
        input.throttle < -1.0F || input.throttle > 1.0F ||
        input.steering < -1.0F || input.steering > 1.0F ||
        input.brake < 0.0F || input.brake > 1.0F) {
        throw std::invalid_argument("Vehicle input is outside normalized ranges");
    }

    const auto& body = world_->body(body_id_);
    const geometry::Vec3 forward_raw =
        body.orientation().rotate({0.0F, 0.0F, -1.0F});
    geometry::Vec3 forward{forward_raw.x, 0.0F, forward_raw.z};
    if (forward.length() <= 1.0e-6F) {
        throw std::domain_error("Vehicle forward vector is degenerate");
    }
    forward = forward.normalized();
    const geometry::Vec3 right = forward.cross({0.0F, 1.0F, 0.0F}).normalized();

    const geometry::Vec3 velocity{
        body.linear_velocity().x,
        0.0F,
        body.linear_velocity().z
    };
    const float forward_speed = velocity.dot(forward);
    const float mass = body.mass();

    if (input.throttle > 0.0F &&
        forward_speed < tuning_.maximum_forward_speed) {
        const float speed_fraction = std::clamp(
            1.0F - std::max(forward_speed, 0.0F) /
                tuning_.maximum_forward_speed,
            0.0F,
            1.0F);
        world_->apply_force(
            body_id_,
            forward * (input.throttle *
                       tuning_.maximum_forward_force *
                       speed_fraction));
    } else if (input.throttle < 0.0F &&
               forward_speed > -tuning_.maximum_reverse_speed) {
        const float speed_fraction = std::clamp(
            1.0F - std::max(-forward_speed, 0.0F) /
                tuning_.maximum_reverse_speed,
            0.0F,
            1.0F);
        world_->apply_force(
            body_id_,
            forward * (input.throttle *
                       tuning_.maximum_reverse_force *
                       speed_fraction));
    }

    const float speed = velocity.length();
    if (input.brake > 0.0F && speed > 1.0e-5F) {
        world_->apply_force(
            body_id_,
            velocity * (-tuning_.maximum_brake_force * input.brake / speed));
    }

    const float lateral_speed = velocity.dot(right);
    const float grip_rate = input.handbrake
        ? tuning_.handbrake_grip_rate
        : tuning_.lateral_grip_rate;
    if (std::fabs(lateral_speed) > 1.0e-5F) {
        world_->apply_force(
            body_id_,
            right * (-lateral_speed * mass * grip_rate));
    }

    const float steering_speed = std::clamp(
        std::fabs(forward_speed) / tuning_.steering_reference_speed,
        0.0F,
        1.0F);
    const float direction_sign = forward_speed < -0.1F ? -1.0F : 1.0F;
    const float steering_torque =
        input.steering *
        tuning_.maximum_steering_torque *
        steering_speed *
        direction_sign;
    if (steering_torque != 0.0F) {
        world_->apply_torque(body_id_, {0.0F, steering_torque, 0.0F});
    }
}

} // namespace shellshock::gameplay
