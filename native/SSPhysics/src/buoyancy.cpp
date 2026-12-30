#include "shellshock/physics/buoyancy.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace shellshock::physics {
namespace {

constexpr float pi = 3.14159265358979323846F;

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

void validate_delta(float delta_seconds) {
    if (!std::isfinite(delta_seconds) || delta_seconds <= 0.0F) {
        throw std::invalid_argument("Buoyancy update delta must be finite and positive");
    }
}

} // namespace

BuoyancyController::BuoyancyController(
    PhysicsWorld& world,
    BodyId body_id,
    WaterEnvironment water,
    geometry::Vec3 local_center_of_buoyancy)
    : world_(&world),
      body_id_(body_id),
      water_(water),
      local_center_of_buoyancy_(local_center_of_buoyancy) {
    if (world_->body(body_id_).is_static()) {
        throw std::invalid_argument("Buoyancy controller requires a dynamic rigid body");
    }
    validate_water(water_);
    if (!finite(local_center_of_buoyancy_)) {
        throw std::invalid_argument("Center of buoyancy must be finite");
    }
}

void BuoyancyController::validate_water(const WaterEnvironment& water) {
    if (!std::isfinite(water.surface_height) ||
        !std::isfinite(water.density) ||
        water.density <= 0.0F ||
        !finite(water.flow_velocity) ||
        !std::isfinite(water.linear_drag_coefficient) ||
        water.linear_drag_coefficient < 0.0F ||
        !std::isfinite(water.angular_drag_coefficient) ||
        water.angular_drag_coefficient < 0.0F) {
        throw std::invalid_argument("Water environment values are invalid");
    }
}

void BuoyancyController::set_water_environment(
    const WaterEnvironment& water) {
    validate_water(water);
    water_ = water;
}

void BuoyancyController::update(float fixed_delta_seconds) {
    validate_delta(fixed_delta_seconds);
    const auto& body = world_->body(body_id_);
    const float radius = body.collision_radius();
    const float sphere_bottom = body.position().y - radius;
    const float cap_height = std::clamp(
        water_.surface_height - sphere_bottom,
        0.0F,
        radius * 2.0F);

    if (cap_height <= 0.0F) {
        state_ = {};
        return;
    }

    const float displaced_volume =
        pi * cap_height * cap_height *
        (radius - cap_height / 3.0F);
    const float full_volume =
        (4.0F / 3.0F) * pi * radius * radius * radius;
    const float submersion_fraction =
        std::clamp(displaced_volume / full_volume, 0.0F, 1.0F);
    const float gravity_magnitude =
        std::max(-world_->settings().gravity.y, 0.0F);
    const float buoyant_force =
        water_.density * displaced_volume * gravity_magnitude;

    state_ = {
        submersion_fraction,
        displaced_volume,
        buoyant_force
    };

    if (buoyant_force > 0.0F) {
        const geometry::Vec3 world_offset =
            body.orientation().rotate(local_center_of_buoyancy_);
        world_->apply_force_at_point(
            body_id_,
            {0.0F, buoyant_force, 0.0F},
            world_offset);
    }

    if (water_.linear_drag_coefficient > 0.0F) {
        const geometry::Vec3 relative_velocity =
            body.linear_velocity() - water_.flow_velocity;
        const geometry::Vec3 drag_force =
            relative_velocity *
            (-water_.linear_drag_coefficient * submersion_fraction);
        world_->apply_force(body_id_, drag_force);
    }

    if (water_.angular_drag_coefficient > 0.0F) {
        world_->apply_torque(
            body_id_,
            body.angular_velocity() *
                (-water_.angular_drag_coefficient * submersion_fraction));
    }
}

} // namespace shellshock::physics
