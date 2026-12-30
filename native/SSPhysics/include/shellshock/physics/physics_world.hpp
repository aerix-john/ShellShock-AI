#pragma once

#include "shellshock/geometry/quaternion.hpp"
#include "shellshock/geometry/vec3.hpp"

#include <cstdint>
#include <limits>
#include <vector>

namespace shellshock::physics {

using BodyId = std::uint32_t;

struct PhysicsSettings final {
    geometry::Vec3 gravity{0.0F, -9.81F, 0.0F};
    geometry::Vec3 wind_velocity{};
    float fixed_delta_seconds{1.0F / 120.0F};
    float ground_height{0.0F};
    float ground_friction{0.8F};
    float max_frame_delta_seconds{0.25F};
    std::uint32_t max_substeps{16U};
};

struct RigidBodyTransform final {
    geometry::Vec3 position{};
    geometry::Quaternion orientation{};
};

struct RigidBodyDesc final {
    geometry::Vec3 position{};
    geometry::Vec3 linear_velocity{};
    geometry::Quaternion orientation{};
    geometry::Vec3 angular_velocity{};
    float mass{1.0F};
    float collision_radius{0.25F};
    // Principal moments of inertia in body-local axes. All-zero selects the
    // solid-sphere approximation (2/5 * mass * radius^2).
    geometry::Vec3 principal_inertia{};
    float restitution{0.15F};
    float friction{0.65F};
    float linear_damping{0.02F};
    float angular_damping{0.05F};
    float drag_coefficient{0.47F};
    float frontal_area{0.05F};
    float air_density{1.225F};
    bool affected_by_gravity{true};
    bool is_static{false};
};

class RigidBody final {
public:
    [[nodiscard]] const geometry::Vec3& position() const noexcept { return position_; }
    [[nodiscard]] const geometry::Vec3& linear_velocity() const noexcept { return linear_velocity_; }
    [[nodiscard]] const geometry::Quaternion& orientation() const noexcept { return orientation_; }
    [[nodiscard]] const geometry::Vec3& angular_velocity() const noexcept { return angular_velocity_; }
    [[nodiscard]] const geometry::Vec3& principal_inertia() const noexcept { return principal_inertia_; }
    [[nodiscard]] float mass() const noexcept {
        return is_static_ ? std::numeric_limits<float>::infinity() : 1.0F / inverse_mass_;
    }
    [[nodiscard]] bool is_static() const noexcept { return is_static_; }
    [[nodiscard]] float collision_radius() const noexcept { return collision_radius_; }
    [[nodiscard]] float friction() const noexcept { return friction_; }
    [[nodiscard]] bool is_grounded() const noexcept { return grounded_; }

private:
    friend class PhysicsWorld;
    explicit RigidBody(const RigidBodyDesc& description);

    geometry::Vec3 position_{};
    geometry::Vec3 previous_position_{};
    geometry::Vec3 linear_velocity_{};
    geometry::Quaternion orientation_{};
    geometry::Quaternion previous_orientation_{};
    geometry::Vec3 angular_velocity_{};
    geometry::Vec3 accumulated_force_{};
    geometry::Vec3 accumulated_torque_{};
    geometry::Vec3 principal_inertia_{};
    float inverse_mass_{1.0F};
    float collision_radius_{0.25F};
    float restitution_{0.15F};
    float friction_{0.65F};
    float linear_damping_{0.02F};
    float angular_damping_{0.05F};
    float drag_coefficient_{0.47F};
    float frontal_area_{0.05F};
    float air_density_{1.225F};
    bool affected_by_gravity_{true};
    bool is_static_{false};
    bool grounded_{false};
};

class PhysicsWorld final {
public:
    explicit PhysicsWorld(PhysicsSettings settings = {});

    [[nodiscard]] BodyId add_body(const RigidBodyDesc& description);
    [[nodiscard]] RigidBody& body(BodyId id);
    [[nodiscard]] const RigidBody& body(BodyId id) const;

    void apply_force(BodyId id, const geometry::Vec3& force);
    // The offset is measured from the body's centre of mass in world space.
    void apply_force_at_point(
        BodyId id,
        const geometry::Vec3& force,
        const geometry::Vec3& world_offset_from_center);
    void apply_torque(BodyId id, const geometry::Vec3& torque);
    void apply_impulse(BodyId id, const geometry::Vec3& impulse);
    void apply_angular_impulse(BodyId id, const geometry::Vec3& angular_impulse);

    // Advances the world using a fixed simulation step. Excess frame time is
    // capped to prevent a long pause from causing an unbounded catch-up loop.
    [[nodiscard]] std::uint32_t step(float frame_delta_seconds);
    [[nodiscard]] float interpolation_alpha() const noexcept;
    // Interpolates the previous/current fixed-step states for smooth rendering.
    [[nodiscard]] RigidBodyTransform interpolated_transform(BodyId id) const;
    [[nodiscard]] const PhysicsSettings& settings() const noexcept { return settings_; }

private:
    void simulate_fixed_step(float delta_seconds);
    void resolve_body_collisions(float delta_seconds);

    PhysicsSettings settings_;
    std::vector<RigidBody> bodies_;
    float accumulator_{0.0F};
};

} // namespace shellshock::physics
