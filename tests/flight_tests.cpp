#include "shellshock/flight/quadrotor.hpp"

#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {

using shellshock::flight::Quadrotor;
using shellshock::flight::QuadrotorConfig;
using shellshock::flight::FlightControlInput;
using shellshock::physics::PhysicsSettings;
using shellshock::physics::PhysicsWorld;
using shellshock::physics::RigidBodyDesc;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float lhs, float rhs, float tolerance = 1.0e-3F) {
    return std::fabs(lhs - rhs) <= tolerance;
}

PhysicsWorld make_world() {
    PhysicsSettings settings;
    settings.gravity = {};
    settings.ground_height = -1000.0F;
    return PhysicsWorld{settings};
}

void test_motor_spool_response() {
    auto world = make_world();
    RigidBodyDesc body_description;
    body_description.position = {0.0F, 10.0F, 0.0F};
    body_description.drag_coefficient = 0.0F;
    body_description.linear_damping = 0.0F;
    body_description.angular_damping = 0.0F;
    const auto body_id = world.add_body(body_description);

    QuadrotorConfig config;
    config.motor_spool_seconds = 0.1F;
    Quadrotor quadrotor{world, body_id, config};
    quadrotor.set_motor_commands({1.0F, 1.0F, 1.0F, 1.0F});

    quadrotor.update_actuators(0.01F);
    const float first_speed = quadrotor.motor_speeds()[0];
    expect(first_speed > 0.0F && first_speed < 1.0F,
           "virtual motor speed ramps instead of changing instantly");

    quadrotor.update_actuators(0.5F);
    expect(quadrotor.motor_speeds()[0] > first_speed,
           "motor speed approaches its command over time");
    expect(quadrotor.motor_speeds()[0] <= 1.0F,
           "motor speed remains within its normalized range");
}

void test_balanced_rotors_produce_lift_without_rotation() {
    auto world = make_world();
    RigidBodyDesc body_description;
    body_description.position = {0.0F, 10.0F, 0.0F};
    body_description.mass = 1.0F;
    body_description.principal_inertia = {1.0F, 1.0F, 1.0F};
    body_description.drag_coefficient = 0.0F;
    body_description.linear_damping = 0.0F;
    body_description.angular_damping = 0.0F;
    const auto body_id = world.add_body(body_description);

    QuadrotorConfig config;
    config.motor_spool_seconds = 0.001F;
    for (auto& rotor : config.rotors) {
        rotor.max_thrust = 4.0F;
        rotor.max_reaction_torque = 0.1F;
    }
    Quadrotor quadrotor{world, body_id, config};
    quadrotor.set_motor_commands({1.0F, 1.0F, 1.0F, 1.0F});

    quadrotor.update_actuators(1.0F / 120.0F);
    (void)world.step(1.0F / 120.0F);

    expect(quadrotor.total_thrust() > 15.0F,
           "four active rotors create upward thrust");
    expect(world.body(body_id).linear_velocity().y > 0.0F,
           "upward thrust accelerates the simulated vehicle");
    expect(world.body(body_id).angular_velocity().length() < 1.0e-4F,
           "symmetric thrust and reaction torque cancel");
}

void test_differential_thrust_creates_roll_torque() {
    auto world = make_world();
    RigidBodyDesc body_description;
    body_description.position = {0.0F, 10.0F, 0.0F};
    body_description.principal_inertia = {1.0F, 1.0F, 1.0F};
    body_description.drag_coefficient = 0.0F;
    body_description.linear_damping = 0.0F;
    body_description.angular_damping = 0.0F;
    const auto body_id = world.add_body(body_description);

    QuadrotorConfig config;
    config.motor_spool_seconds = 0.001F;
    config.rotors[0].max_reaction_torque = 0.0F;
    config.rotors[1].max_reaction_torque = 0.0F;
    config.rotors[2].max_reaction_torque = 0.0F;
    config.rotors[3].max_reaction_torque = 0.0F;
    Quadrotor quadrotor{world, body_id, config};

    // The two rotors on the +X side generate more lift than the -X side.
    quadrotor.set_motor_commands({0.2F, 1.0F, 1.0F, 0.2F});
    quadrotor.update_actuators(1.0F / 120.0F);
    (void)world.step(1.0F / 120.0F);

    expect(world.body(body_id).angular_velocity().z > 0.0F,
           "differential thrust creates a roll response");
}

void test_agent_control_inputs_mix_into_rotor_commands() {
    auto world = make_world();
    RigidBodyDesc body_description;
    const auto body_id = world.add_body(body_description);
    Quadrotor quadrotor{world, body_id};

    quadrotor.set_control_inputs({0.5F, 1.0F, 0.0F, 0.0F});
    const auto roll_commands = quadrotor.motor_commands();
    expect(near(roll_commands[0], 0.25F) &&
               near(roll_commands[1], 0.75F) &&
               near(roll_commands[2], 0.75F) &&
               near(roll_commands[3], 0.25F),
           "roll request increases thrust on the positive-X side");

    quadrotor.set_control_inputs({0.5F, 0.0F, 1.0F, 0.0F});
    const auto pitch_commands = quadrotor.motor_commands();
    expect(near(pitch_commands[0], 0.75F) &&
               near(pitch_commands[1], 0.75F) &&
               near(pitch_commands[2], 0.25F) &&
               near(pitch_commands[3], 0.25F),
           "pitch request maps through rotor front-back positions");

    quadrotor.set_control_inputs({0.5F, 0.0F, 0.0F, 1.0F});
    const auto yaw_commands = quadrotor.motor_commands();
    expect(near(yaw_commands[0], 0.25F) &&
               near(yaw_commands[1], 0.75F) &&
               near(yaw_commands[2], 0.25F) &&
               near(yaw_commands[3], 0.75F),
           "yaw request counter-biases alternating rotor directions");
}

void test_control_inputs_are_clamped_and_validated() {
    auto world = make_world();
    RigidBodyDesc body_description;
    const auto body_id = world.add_body(body_description);
    Quadrotor quadrotor{world, body_id};

    quadrotor.set_control_inputs({0.95F, 1.0F, 1.0F, 1.0F});
    for (const float command : quadrotor.motor_commands()) {
        expect(command >= 0.0F && command <= 1.0F,
               "mixed motor command is saturated to the normalized range");
    }

    bool rejected = false;
    try {
        quadrotor.set_control_inputs({0.5F, 1.2F, 0.0F, 0.0F});
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    expect(rejected, "out-of-range attitude request is rejected");
}

void test_invalid_motor_commands_are_rejected() {
    auto world = make_world();
    RigidBodyDesc body_description;
    body_description.drag_coefficient = 0.0F;
    const auto body_id = world.add_body(body_description);
    Quadrotor quadrotor{world, body_id};

    bool rejected = false;
    try {
        quadrotor.set_motor_commands({0.0F, 0.5F, 1.1F, 0.0F});
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    expect(rejected, "out-of-range motor command is rejected");
}

void test_static_body_cannot_be_a_quadrotor() {
    auto world = make_world();
    RigidBodyDesc body_description;
    body_description.is_static = true;
    const auto body_id = world.add_body(body_description);

    bool rejected = false;
    try {
        Quadrotor quadrotor{world, body_id};
        (void)quadrotor;
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    expect(rejected, "static rigid body cannot be driven as a quadrotor");
}

} // namespace

int main() {
    test_motor_spool_response();
    test_balanced_rotors_produce_lift_without_rotation();
    test_differential_thrust_creates_roll_torque();
    test_agent_control_inputs_mix_into_rotor_commands();
    test_control_inputs_are_clamped_and_validated();
    test_invalid_motor_commands_are_rejected();
    test_static_body_cannot_be_a_quadrotor();

    std::cout << "All ShellShock flight tests passed.\n";
    return EXIT_SUCCESS;
}
