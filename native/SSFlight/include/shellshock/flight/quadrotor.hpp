#pragma once

#include "shellshock/geometry/vec3.hpp"
#include "shellshock/physics/physics_world.hpp"

#include <array>
#include <cstddef>

namespace shellshock::flight {

inline constexpr std::size_t rotor_count = 4U;

struct RotorConfig final {
    geometry::Vec3 local_position{};
    // Alternating signs cancel reaction torque for equal rotor commands.
    float spin_direction{1.0F};
    float max_thrust{8.0F};
    float max_reaction_torque{0.08F};
};

struct FlightControlInput final {
    float throttle{0.0F};
    float roll{0.0F};
    float pitch{0.0F};
    float yaw{0.0F};
};

struct QuadrotorConfig final {
    std::array<RotorConfig, rotor_count> rotors{{
        {{-0.2F, 0.0F, -0.2F},  1.0F, 8.0F, 0.08F},
        {{ 0.2F, 0.0F, -0.2F}, -1.0F, 8.0F, 0.08F},
        {{ 0.2F, 0.0F,  0.2F},  1.0F, 8.0F, 0.08F},
        {{-0.2F, 0.0F,  0.2F}, -1.0F, 8.0F, 0.08F}
    }};
    // First-order motor response time constant, in simulation seconds.
    float motor_spool_seconds{0.08F};
    float control_mix{0.25F};
};

class Quadrotor final {
public:
    Quadrotor(
        physics::PhysicsWorld& world,
        physics::BodyId body_id,
        QuadrotorConfig config = {});

    // Commands are normalized virtual motor requests in the inclusive [0, 1] range.
    void set_motor_commands(const std::array<float, rotor_count>& commands);

    // Mix normalized throttle and attitude-axis requests into the four virtual
    // motor commands. Positive roll is about local +Z, pitch about local +X,
    // and yaw about local +Y.
    void set_control_inputs(const FlightControlInput& input);

    // Apply motor thrust and reaction torque for one simulation interval.
    // Call PhysicsWorld::step with the same fixed interval after this method.
    void update_actuators(float delta_seconds);

    [[nodiscard]] const std::array<float, rotor_count>& motor_commands() const noexcept {
        return motor_commands_;
    }
    [[nodiscard]] const std::array<float, rotor_count>& motor_speeds() const noexcept {
        return motor_speeds_;
    }
    [[nodiscard]] float total_thrust() const noexcept { return total_thrust_; }
    [[nodiscard]] physics::BodyId body_id() const noexcept { return body_id_; }

private:
    physics::PhysicsWorld* world_;
    physics::BodyId body_id_;
    QuadrotorConfig config_;
    std::array<float, rotor_count> motor_commands_{};
    std::array<float, rotor_count> motor_speeds_{};
    float total_thrust_{0.0F};
};

} // namespace shellshock::flight
