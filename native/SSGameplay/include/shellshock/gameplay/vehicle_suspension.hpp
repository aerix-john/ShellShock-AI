#pragma once

#include "shellshock/gameplay/vehicle_controller.hpp"

#include <vector>

namespace shellshock::gameplay {

struct WheelDefinition final {
    geometry::Vec3 local_hardpoint{};
    float radius{0.32F};
    float rest_length{0.45F};
    float maximum_droop{0.2F};
    float spring_rate{30000.0F};
    float damper_rate{4200.0F};
    float tire_friction{1.15F};
    float lateral_stiffness{8000.0F};
    float maximum_drive_force{2500.0F};
    float maximum_brake_force{3500.0F};
    bool steerable{false};
    bool driven{false};
    bool handbrake_capable{false};
};

struct VehicleSuspensionSettings final {
    float maximum_steering_angle_radians{0.58F};
    float minimum_ground_normal_dot{0.25F};
};

struct WheelContactState final {
    bool grounded{false};
    float suspension_length{0.0F};
    float compression{0.0F};
    float normal_force{0.0F};
    geometry::Vec3 contact_point{};
    geometry::Vec3 contact_velocity{};
};

class VehicleSuspensionController final {
public:
    VehicleSuspensionController(
        physics::PhysicsWorld& world,
        physics::BodyId body_id,
        std::vector<WheelDefinition> wheels,
        VehicleSuspensionSettings settings = {});

    // Applies suspension, tire, propulsion, braking, and steering forces before
    // the corresponding fixed PhysicsWorld step.
    void update(const VehicleInput& input, float fixed_delta_seconds);

    [[nodiscard]] physics::BodyId body_id() const noexcept { return body_id_; }
    [[nodiscard]] const std::vector<WheelContactState>& wheel_states() const noexcept {
        return wheel_states_;
    }
    [[nodiscard]] const std::vector<WheelDefinition>& wheel_definitions() const noexcept {
        return wheels_;
    }

private:
    physics::PhysicsWorld* world_;
    physics::BodyId body_id_;
    std::vector<WheelDefinition> wheels_;
    std::vector<WheelContactState> wheel_states_;
    VehicleSuspensionSettings settings_;
};

} // namespace shellshock::gameplay
