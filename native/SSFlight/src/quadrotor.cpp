#include "shellshock/flight/quadrotor.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace shellshock::flight {
namespace {

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

void validate_config(const QuadrotorConfig& config) {
    if (!std::isfinite(config.motor_spool_seconds) ||
        config.motor_spool_seconds <= 0.0F ||
        !std::isfinite(config.control_mix) ||
        config.control_mix < 0.0F ||
        config.control_mix > 1.0F) {
        throw std::invalid_argument("Motor spool time must be finite and positive");
    }

    for (const auto& rotor : config.rotors) {
        if (!finite(rotor.local_position) ||
            !std::isfinite(rotor.spin_direction) ||
            (rotor.spin_direction != -1.0F && rotor.spin_direction != 1.0F) ||
            !std::isfinite(rotor.max_thrust) ||
            rotor.max_thrust < 0.0F ||
            !std::isfinite(rotor.max_reaction_torque) ||
            rotor.max_reaction_torque < 0.0F) {
            throw std::invalid_argument("Invalid virtual rotor configuration");
        }
    }
}

} // namespace

Quadrotor::Quadrotor(
    physics::PhysicsWorld& world,
    physics::BodyId body_id,
    QuadrotorConfig config)
    : world_(&world),
      body_id_(body_id),
      config_(config) {
    validate_config(config_);
    if (world_->body(body_id_).is_static()) {
        throw std::invalid_argument("A virtual quadrotor requires a dynamic rigid body");
    }
}

void Quadrotor::set_motor_commands(
    const std::array<float, rotor_count>& commands) {
    for (const float command : commands) {
        if (!std::isfinite(command) || command < 0.0F || command > 1.0F) {
            throw std::invalid_argument("Virtual motor commands must be within [0, 1]");
        }
    }
    motor_commands_ = commands;
}

void Quadrotor::set_control_inputs(const FlightControlInput& input) {
    if (!std::isfinite(input.throttle) ||
        !std::isfinite(input.roll) ||
        !std::isfinite(input.pitch) ||
        !std::isfinite(input.yaw) ||
        input.throttle < 0.0F || input.throttle > 1.0F ||
        std::fabs(input.roll) > 1.0F ||
        std::fabs(input.pitch) > 1.0F ||
        std::fabs(input.yaw) > 1.0F) {
        throw std::invalid_argument("Flight control inputs are outside their normalized ranges");
    }

    float max_x = 0.0F;
    float max_z = 0.0F;
    for (const auto& rotor : config_.rotors) {
        max_x = std::max(max_x, std::fabs(rotor.local_position.x));
        max_z = std::max(max_z, std::fabs(rotor.local_position.z));
    }

    std::array<float, rotor_count> mixed_commands{};
    for (std::size_t index = 0U; index < rotor_count; ++index) {
        const auto& rotor = config_.rotors[index];
        const float roll_term = max_x > 1.0e-6F
            ? input.roll * rotor.local_position.x / max_x
            : 0.0F;
        const float pitch_term = max_z > 1.0e-6F
            ? -input.pitch * rotor.local_position.z / max_z
            : 0.0F;
        const float yaw_term = -input.yaw * rotor.spin_direction;
        const float correction = config_.control_mix *
            (roll_term + pitch_term + yaw_term);
        mixed_commands[index] = std::clamp(input.throttle + correction, 0.0F, 1.0F);
    }

    set_motor_commands(mixed_commands);
}

void Quadrotor::update_actuators(float delta_seconds) {
    if (!std::isfinite(delta_seconds) || delta_seconds <= 0.0F) {
        throw std::invalid_argument("Actuator delta must be finite and positive");
    }

    auto& body = world_->body(body_id_);
    const geometry::Quaternion orientation = body.orientation();
    const geometry::Vec3 world_up = orientation.rotate({0.0F, 1.0F, 0.0F});
    const float response = 1.0F - std::exp(-delta_seconds / config_.motor_spool_seconds);

    total_thrust_ = 0.0F;
    for (std::size_t index = 0U; index < rotor_count; ++index) {
        float& motor_speed = motor_speeds_[index];
        motor_speed += (motor_commands_[index] - motor_speed) * response;

        // Propeller thrust and reaction torque scale with squared normalized
        // rotor speed. These are game-simulation tuning values, not hardware data.
        const float speed_squared = motor_speed * motor_speed;
        const auto& rotor = config_.rotors[index];
        const float thrust = rotor.max_thrust * speed_squared;
        const geometry::Vec3 world_force = world_up * thrust;
        const geometry::Vec3 world_offset = orientation.rotate(rotor.local_position);

        world_->apply_force_at_point(body_id_, world_force, world_offset);
        world_->apply_torque(
            body_id_,
            world_up * (-rotor.spin_direction *
                        rotor.max_reaction_torque * speed_squared));

        total_thrust_ += thrust;
    }
}

} // namespace shellshock::flight
