#include "shellshock/physics/physics_world.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace shellshock::physics {
namespace {

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

[[nodiscard]] bool finite(const geometry::Quaternion& value) noexcept {
    return std::isfinite(value.w) && std::isfinite(value.x) &&
           std::isfinite(value.y) && std::isfinite(value.z);
}

[[nodiscard]] bool all_zero(const geometry::Vec3& value) noexcept {
    return value.x == 0.0F && value.y == 0.0F && value.z == 0.0F;
}

[[nodiscard]] geometry::Vec3 divide_components(
    const geometry::Vec3& numerator,
    const geometry::Vec3& denominator) noexcept {
    return {
        numerator.x / denominator.x,
        numerator.y / denominator.y,
        numerator.z / denominator.z
    };
}

[[nodiscard]] geometry::Vec3 angular_acceleration(
    const geometry::Quaternion& orientation,
    const geometry::Vec3& world_torque,
    const geometry::Vec3& local_inertia) noexcept {
    const geometry::Vec3 local_torque = orientation.conjugate().rotate(world_torque);
    const geometry::Vec3 local_acceleration = divide_components(local_torque, local_inertia);
    return orientation.rotate(local_acceleration);
}

void validate_settings(const PhysicsSettings& settings) {
    if (!finite(settings.gravity) ||
        !std::isfinite(settings.fixed_delta_seconds) ||
        settings.fixed_delta_seconds <= 0.0F ||
        !std::isfinite(settings.ground_height) ||
        !std::isfinite(settings.ground_friction) ||
        settings.ground_friction < 0.0F ||
        !std::isfinite(settings.max_frame_delta_seconds) ||
        settings.max_frame_delta_seconds < settings.fixed_delta_seconds ||
        settings.max_substeps == 0U) {
        throw std::invalid_argument("Invalid physics world settings");
    }
}

void validate_body(const RigidBodyDesc& description) {
    const bool valid_inertia = all_zero(description.principal_inertia) ||
        (finite(description.principal_inertia) &&
         description.principal_inertia.x > 0.0F &&
         description.principal_inertia.y > 0.0F &&
         description.principal_inertia.z > 0.0F);

    if (!finite(description.position) ||
        !finite(description.linear_velocity) ||
        !finite(description.orientation) ||
        description.orientation.length_squared() <= 1.0e-14F ||
        !finite(description.angular_velocity) ||
        !valid_inertia ||
        !std::isfinite(description.mass) ||
        description.mass <= 0.0F ||
        !std::isfinite(description.collision_radius) ||
        description.collision_radius <= 0.0F ||
        !std::isfinite(description.restitution) ||
        description.restitution < 0.0F ||
        description.restitution > 1.0F ||
        !std::isfinite(description.linear_damping) ||
        description.linear_damping < 0.0F ||
        !std::isfinite(description.angular_damping) ||
        description.angular_damping < 0.0F ||
        !std::isfinite(description.drag_coefficient) ||
        description.drag_coefficient < 0.0F ||
        !std::isfinite(description.frontal_area) ||
        description.frontal_area < 0.0F ||
        !std::isfinite(description.air_density) ||
        description.air_density < 0.0F) {
        throw std::invalid_argument("Invalid rigid body description");
    }
}

} // namespace

RigidBody::RigidBody(const RigidBodyDesc& description)
    : position_(description.position),
      linear_velocity_(description.linear_velocity),
      orientation_(description.orientation.normalized()),
      angular_velocity_(description.angular_velocity),
      principal_inertia_(all_zero(description.principal_inertia)
          ? geometry::Vec3{
                0.4F * description.mass * description.collision_radius * description.collision_radius,
                0.4F * description.mass * description.collision_radius * description.collision_radius,
                0.4F * description.mass * description.collision_radius * description.collision_radius
            }
          : description.principal_inertia),
      inverse_mass_(1.0F / description.mass),
      collision_radius_(description.collision_radius),
      restitution_(description.restitution),
      linear_damping_(description.linear_damping),
      angular_damping_(description.angular_damping),
      drag_coefficient_(description.drag_coefficient),
      frontal_area_(description.frontal_area),
      air_density_(description.air_density),
      affected_by_gravity_(description.affected_by_gravity) {}

PhysicsWorld::PhysicsWorld(PhysicsSettings settings)
    : settings_(settings) {
    validate_settings(settings_);
}

BodyId PhysicsWorld::add_body(const RigidBodyDesc& description) {
    validate_body(description);
    if (bodies_.size() >= static_cast<std::size_t>(std::numeric_limits<BodyId>::max())) {
        throw std::length_error("Physics world has reached its body limit");
    }

    const auto id = static_cast<BodyId>(bodies_.size());
    bodies_.push_back(RigidBody{description});
    return id;
}

RigidBody& PhysicsWorld::body(BodyId id) {
    const auto index = static_cast<std::size_t>(id);
    if (index >= bodies_.size()) {
        throw std::out_of_range("Rigid body ID is out of range");
    }
    return bodies_[index];
}

const RigidBody& PhysicsWorld::body(BodyId id) const {
    const auto index = static_cast<std::size_t>(id);
    if (index >= bodies_.size()) {
        throw std::out_of_range("Rigid body ID is out of range");
    }
    return bodies_[index];
}

void PhysicsWorld::apply_force(BodyId id, const geometry::Vec3& force) {
    if (!finite(force)) {
        throw std::invalid_argument("Force must contain finite values");
    }
    auto& target = body(id);
    target.accumulated_force_ = target.accumulated_force_ + force;
}

void PhysicsWorld::apply_force_at_point(
    BodyId id,
    const geometry::Vec3& force,
    const geometry::Vec3& world_offset_from_center) {
    if (!finite(force) || !finite(world_offset_from_center)) {
        throw std::invalid_argument("Force and offset must contain finite values");
    }
    auto& target = body(id);
    target.accumulated_force_ = target.accumulated_force_ + force;
    target.accumulated_torque_ =
        target.accumulated_torque_ + world_offset_from_center.cross(force);
}

void PhysicsWorld::apply_torque(BodyId id, const geometry::Vec3& torque) {
    if (!finite(torque)) {
        throw std::invalid_argument("Torque must contain finite values");
    }
    auto& target = body(id);
    target.accumulated_torque_ = target.accumulated_torque_ + torque;
}

void PhysicsWorld::apply_impulse(BodyId id, const geometry::Vec3& impulse) {
    if (!finite(impulse)) {
        throw std::invalid_argument("Impulse must contain finite values");
    }
    auto& target = body(id);
    target.linear_velocity_ = target.linear_velocity_ + impulse * target.inverse_mass_;
}

void PhysicsWorld::apply_angular_impulse(BodyId id, const geometry::Vec3& angular_impulse) {
    if (!finite(angular_impulse)) {
        throw std::invalid_argument("Angular impulse must contain finite values");
    }
    auto& target = body(id);
    target.angular_velocity_ = target.angular_velocity_ +
        angular_acceleration(target.orientation_, angular_impulse, target.principal_inertia_);
}

std::uint32_t PhysicsWorld::step(float frame_delta_seconds) {
    if (!std::isfinite(frame_delta_seconds) || frame_delta_seconds < 0.0F) {
        throw std::invalid_argument("Frame delta must be finite and non-negative");
    }
    if (frame_delta_seconds == 0.0F) {
        return 0U;
    }

    accumulator_ += std::min(frame_delta_seconds, settings_.max_frame_delta_seconds);

    std::uint32_t steps = 0U;
    while (accumulator_ >= settings_.fixed_delta_seconds && steps < settings_.max_substeps) {
        simulate_fixed_step(settings_.fixed_delta_seconds);
        accumulator_ -= settings_.fixed_delta_seconds;
        ++steps;
    }

    if (steps == settings_.max_substeps &&
        accumulator_ >= settings_.fixed_delta_seconds) {
        accumulator_ = std::fmod(accumulator_, settings_.fixed_delta_seconds);
    }

    return steps;
}

float PhysicsWorld::interpolation_alpha() const noexcept {
    return std::clamp(accumulator_ / settings_.fixed_delta_seconds, 0.0F, 1.0F);
}

void PhysicsWorld::simulate_fixed_step(float delta_seconds) {
    const float ground_friction_factor = std::exp(-settings_.ground_friction * delta_seconds);

    for (auto& rigid_body : bodies_) {
        rigid_body.grounded_ = false;

        geometry::Vec3 acceleration = rigid_body.affected_by_gravity_
            ? settings_.gravity
            : geometry::Vec3{};

        acceleration = acceleration +
            rigid_body.accumulated_force_ * rigid_body.inverse_mass_;

        const float speed = rigid_body.linear_velocity_.length();
        if (speed > 1.0e-6F &&
            rigid_body.drag_coefficient_ > 0.0F &&
            rigid_body.frontal_area_ > 0.0F &&
            rigid_body.air_density_ > 0.0F) {
            const float drag_scale = 0.5F *
                rigid_body.air_density_ *
                rigid_body.drag_coefficient_ *
                rigid_body.frontal_area_ *
                speed *
                rigid_body.inverse_mass_;
            acceleration = acceleration - rigid_body.linear_velocity_ * drag_scale;
        }

        rigid_body.linear_velocity_ = rigid_body.linear_velocity_ + acceleration * delta_seconds;
        rigid_body.linear_velocity_ =
            rigid_body.linear_velocity_ * std::exp(-rigid_body.linear_damping_ * delta_seconds);
        rigid_body.position_ =
            rigid_body.position_ + rigid_body.linear_velocity_ * delta_seconds;

        const geometry::Vec3 angular_accel = angular_acceleration(
            rigid_body.orientation_,
            rigid_body.accumulated_torque_,
            rigid_body.principal_inertia_);
        rigid_body.angular_velocity_ =
            rigid_body.angular_velocity_ + angular_accel * delta_seconds;
        rigid_body.angular_velocity_ =
            rigid_body.angular_velocity_ * std::exp(-rigid_body.angular_damping_ * delta_seconds);

        const float angular_speed = rigid_body.angular_velocity_.length();
        if (angular_speed > 1.0e-7F) {
            const geometry::Quaternion rotation_delta = geometry::Quaternion::from_axis_angle(
                rigid_body.angular_velocity_ * (1.0F / angular_speed),
                angular_speed * delta_seconds);
            rigid_body.orientation_ =
                (rotation_delta * rigid_body.orientation_).normalized();
        }

        const float floor_height = settings_.ground_height + rigid_body.collision_radius_;
        if (rigid_body.position_.y < floor_height) {
            rigid_body.position_.y = floor_height;

            if (rigid_body.linear_velocity_.y < 0.0F) {
                rigid_body.linear_velocity_.y =
                    -rigid_body.linear_velocity_.y * rigid_body.restitution_;
            }

            if (std::fabs(rigid_body.linear_velocity_.y) < 0.15F) {
                rigid_body.linear_velocity_.y = 0.0F;
                rigid_body.grounded_ = true;
            }

            rigid_body.linear_velocity_.x *= ground_friction_factor;
            rigid_body.linear_velocity_.z *= ground_friction_factor;
        }

        rigid_body.accumulated_force_ = {};
        rigid_body.accumulated_torque_ = {};
    }
}

} // namespace shellshock::physics
