#pragma once

#include "shellshock/physics/physics_world.hpp"

namespace shellshock::physics {

struct WaterEnvironment final {
    float surface_height{0.0F};
    float density{1000.0F};
    geometry::Vec3 flow_velocity{};
    // Linear drag coefficient in force per unit relative velocity.
    float linear_drag_coefficient{450.0F};
    float angular_drag_coefficient{80.0F};
};

struct BuoyancyState final {
    float submersion_fraction{0.0F};
    float displaced_volume{0.0F};
    float buoyant_force_newtons{0.0F};
};

class BuoyancyController final {
public:
    BuoyancyController(
        PhysicsWorld& world,
        BodyId body_id,
        WaterEnvironment water = {},
        geometry::Vec3 local_center_of_buoyancy = {});

    void set_water_environment(const WaterEnvironment& water);
    void update(float fixed_delta_seconds);

    [[nodiscard]] const BuoyancyState& state() const noexcept { return state_; }
    [[nodiscard]] BodyId body_id() const noexcept { return body_id_; }
    [[nodiscard]] const WaterEnvironment& water_environment() const noexcept {
        return water_;
    }

private:
    static void validate_water(const WaterEnvironment& water);

    PhysicsWorld* world_;
    BodyId body_id_;
    WaterEnvironment water_;
    geometry::Vec3 local_center_of_buoyancy_;
    BuoyancyState state_{};
};

} // namespace shellshock::physics
