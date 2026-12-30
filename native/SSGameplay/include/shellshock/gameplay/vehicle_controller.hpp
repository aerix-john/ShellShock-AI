#pragma once

#include "shellshock/physics/physics_world.hpp"

namespace shellshock::gameplay {

struct VehicleInput final {
    float throttle{0.0F};  // Reverse to forward: [-1, 1].
    float steering{0.0F};  // Left to right: [-1, 1].
    float brake{0.0F};     // Brake intensity: [0, 1].
    bool handbrake{false};
};

struct VehicleTuning final {
    float maximum_forward_force{9000.0F};
    float maximum_reverse_force{4500.0F};
    float maximum_brake_force{12000.0F};
    float lateral_grip_rate{7.0F};
    float handbrake_grip_rate{1.5F};
    float maximum_steering_torque{1800.0F};
    float steering_reference_speed{18.0F};
    float maximum_forward_speed{55.0F};
    float maximum_reverse_speed{18.0F};
};

class ArcadeVehicleController final {
public:
    ArcadeVehicleController(
        physics::PhysicsWorld& world,
        physics::BodyId body_id,
        VehicleTuning tuning = {});

    // Applies arcade driving forces before the matching PhysicsWorld step.
    void update(const VehicleInput& input, float fixed_delta_seconds);

    [[nodiscard]] physics::BodyId body_id() const noexcept { return body_id_; }

private:
    physics::PhysicsWorld* world_;
    physics::BodyId body_id_;
    VehicleTuning tuning_;
};

} // namespace shellshock::gameplay
