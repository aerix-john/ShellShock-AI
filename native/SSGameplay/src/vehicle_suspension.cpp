#include "shellshock/gameplay/vehicle_suspension.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace shellshock::gameplay {
namespace {

constexpr float epsilon = 1.0e-5F;

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

void validate_wheel(const WheelDefinition& wheel) {
    if (!finite(wheel.local_hardpoint) ||
        !std::isfinite(wheel.radius) || wheel.radius <= 0.0F ||
        !std::isfinite(wheel.rest_length) || wheel.rest_length <= 0.0F ||
        !std::isfinite(wheel.maximum_droop) || wheel.maximum_droop < 0.0F ||
        !std::isfinite(wheel.spring_rate) || wheel.spring_rate <= 0.0F ||
        !std::isfinite(wheel.damper_rate) || wheel.damper_rate < 0.0F ||
        !std::isfinite(wheel.tire_friction) || wheel.tire_friction < 0.0F ||
        !std::isfinite(wheel.lateral_stiffness) ||
        wheel.lateral_stiffness < 0.0F ||
        !std::isfinite(wheel.maximum_drive_force) ||
        wheel.maximum_drive_force < 0.0F ||
        !std::isfinite(wheel.maximum_brake_force) ||
        wheel.maximum_brake_force < 0.0F) {
        throw std::invalid_argument("Vehicle wheel definition is invalid");
    }
}

void validate_delta(float delta_seconds) {
    if (!std::isfinite(delta_seconds) || delta_seconds <= 0.0F) {
        throw std::invalid_argument("Suspension update delta must be finite and positive");
    }
}

} // namespace

VehicleSuspensionController::VehicleSuspensionController(
    physics::PhysicsWorld& world,
    physics::BodyId body_id,
    std::vector<WheelDefinition> wheels,
    VehicleSuspensionSettings settings)
    : world_(&world),
      body_id_(body_id),
      wheels_(std::move(wheels)),
      wheel_states_(wheels_.size()),
      settings_(settings) {
    if (world_->body(body_id_).is_static()) {
        throw std::invalid_argument("Vehicle suspension requires a dynamic rigid body");
    }
    if (wheels_.size() < 2U ||
        !std::isfinite(settings_.maximum_steering_angle_radians) ||
        settings_.maximum_steering_angle_radians < 0.0F ||
        settings_.maximum_steering_angle_radians >= 1.5707963F ||
        !std::isfinite(settings_.minimum_ground_normal_dot) ||
        settings_.minimum_ground_normal_dot <= 0.0F ||
        settings_.minimum_ground_normal_dot > 1.0F) {
        throw std::invalid_argument("Vehicle suspension settings or wheel count are invalid");
    }
    for (const auto& wheel : wheels_) {
        validate_wheel(wheel);
    }
}

void VehicleSuspensionController::update(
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
    const float ground_height = world_->settings().ground_height;
    const geometry::Vec3 world_up{0.0F, 1.0F, 0.0F};
    const geometry::Vec3 body_up =
        body.orientation().rotate(world_up).normalized();
    const geometry::Vec3 suspension_down = body_up * -1.0F;

    if (suspension_down.y > -settings_.minimum_ground_normal_dot) {
        std::fill(wheel_states_.begin(), wheel_states_.end(), WheelContactState{});
        return;
    }

    const geometry::Vec3 base_forward =
        body.orientation().rotate({0.0F, 0.0F, -1.0F});
    const float steer_angle =
        input.steering * settings_.maximum_steering_angle_radians;

    for (std::size_t index = 0U; index < wheels_.size(); ++index) {
        const auto& wheel = wheels_[index];
        auto& state = wheel_states_[index];
        state = {};

        const geometry::Vec3 hardpoint_offset =
            body.orientation().rotate(wheel.local_hardpoint);
        const geometry::Vec3 hardpoint =
            body.position() + hardpoint_offset;

        const float ray_distance =
            (ground_height - hardpoint.y) / suspension_down.y;
        if (!std::isfinite(ray_distance) || ray_distance <= 0.0F) {
            continue;
        }

        const float suspension_length = ray_distance - wheel.radius;
        if (suspension_length < 0.0F ||
            suspension_length > wheel.rest_length + wheel.maximum_droop) {
            continue;
        }

        const float clamped_length =
            std::min(suspension_length, wheel.rest_length);
        const float compression = wheel.rest_length - clamped_length;
        const geometry::Vec3 wheel_center =
            hardpoint + suspension_down * clamped_length;
        const geometry::Vec3 contact_point =
            wheel_center + suspension_down * wheel.radius;
        const geometry::Vec3 contact_offset =
            contact_point - body.position();

        const geometry::Vec3 hardpoint_velocity =
            body.linear_velocity() +
            body.angular_velocity().cross(hardpoint_offset);
        const float normal_force = std::max(
            0.0F,
            wheel.spring_rate * compression -
                wheel.damper_rate * hardpoint_velocity.y);

        state.grounded = true;
        state.suspension_length = clamped_length;
        state.compression = compression;
        state.normal_force = normal_force;
        state.contact_point = contact_point;

        if (normal_force <= 0.0F) {
            continue;
        }

        world_->apply_force_at_point(
            body_id_,
            world_up * normal_force,
            hardpoint_offset);

        geometry::Vec3 forward = base_forward;
        forward.y = 0.0F;
        if (forward.length() <= epsilon) {
            continue;
        }
        forward = forward.normalized();
        if (wheel.steerable && std::fabs(steer_angle) > epsilon) {
            forward = geometry::Quaternion::from_axis_angle(
                world_up, steer_angle).rotate(forward);
        }
        forward.y = 0.0F;
        forward = forward.normalized();
        const geometry::Vec3 right =
            forward.cross(world_up).normalized();

        const geometry::Vec3 contact_velocity =
            body.linear_velocity() +
            body.angular_velocity().cross(contact_offset);
        state.contact_velocity = contact_velocity;

        const float longitudinal_speed = contact_velocity.dot(forward);
        const float lateral_speed = contact_velocity.dot(right);

        float longitudinal_force = wheel.driven
            ? input.throttle * wheel.maximum_drive_force
            : 0.0F;

        float brake_amount = input.brake;
        if (input.handbrake && wheel.handbrake_capable) {
            brake_amount = 1.0F;
        }
        if (brake_amount > 0.0F &&
            std::fabs(longitudinal_speed) > 0.1F) {
            longitudinal_force -=
                std::copysign(
                    wheel.maximum_brake_force * brake_amount,
                    longitudinal_speed);
        }

        const float lateral_force =
            -lateral_speed * wheel.lateral_stiffness;
        const float maximum_tire_force =
            wheel.tire_friction * normal_force;
        const float combined_force =
            std::sqrt(
                longitudinal_force * longitudinal_force +
                lateral_force * lateral_force);

        if (combined_force > maximum_tire_force && combined_force > epsilon) {
            const float grip_scale = maximum_tire_force / combined_force;
            longitudinal_force *= grip_scale;
        }

        const float recomputed_lateral_force =
            combined_force > maximum_tire_force && combined_force > epsilon
                ? lateral_force * (maximum_tire_force / combined_force)
                : lateral_force;

        const geometry::Vec3 tire_force =
            forward * longitudinal_force +
            right * recomputed_lateral_force;
        world_->apply_force_at_point(body_id_, tire_force, contact_offset);
    }
}

} // namespace shellshock::gameplay
