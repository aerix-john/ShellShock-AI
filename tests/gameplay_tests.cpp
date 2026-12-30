#include "shellshock/gameplay/character_motor.hpp"
#include "shellshock/gameplay/vehicle_controller.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {

using shellshock::gameplay::ArcadeVehicleController;
using shellshock::gameplay::CharacterInput;
using shellshock::gameplay::CharacterMotor;
using shellshock::gameplay::VehicleInput;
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

RigidBodyDesc make_character_body() {
    RigidBodyDesc body;
    body.position = {0.0F, 10.0F, 0.0F};
    body.mass = 80.0F;
    body.collision_radius = 0.4F;
    body.principal_inertia = {10.0F, 10.0F, 10.0F};
    body.drag_coefficient = 0.0F;
    body.linear_damping = 0.0F;
    body.angular_damping = 0.0F;
    return body;
}

void test_character_moves_relative_to_camera() {
    constexpr float delta = 1.0F / 120.0F;
    auto world = make_world();
    const auto body_id = world.add_body(make_character_body());
    CharacterMotor motor{world, body_id};

    for (int frame = 0; frame < 60; ++frame) {
        motor.update({1.0F, 0.0F, false, false},
                     {0.0F, 2.0F, -1.0F},
                     {1.0F, 0.0F, 0.0F},
                     delta);
        (void)world.step(delta);
    }

    expect(world.body(body_id).linear_velocity().z < -1.0F,
           "camera-forward movement accelerates the character along negative Z");
    expect(std::fabs(world.body(body_id).linear_velocity().x) < 1.0e-4F,
           "forward-only input does not add sideways movement");
}

void test_character_sprint_and_jump() {
    constexpr float delta = 1.0F / 120.0F;
    PhysicsSettings settings;
    settings.gravity = {0.0F, -9.81F, 0.0F};
    PhysicsWorld world{settings};

    auto body = make_character_body();
    body.position = {0.0F, 0.4F, 0.0F};
    body.collision_radius = 0.4F;
    const auto body_id = world.add_body(body);
    CharacterMotor motor{world, body_id};

    (void)world.step(delta);
    expect(world.body(body_id).is_grounded(),
           "character body establishes ground contact before jumping");

    motor.update({0.0F, 0.0F, true, true},
                 {0.0F, 0.0F, -1.0F},
                 {1.0F, 0.0F, 0.0F},
                 delta);
    (void)world.step(delta);

    expect(world.body(body_id).linear_velocity().y > 4.0F,
           "grounded character jump applies an upward impulse");
}

void test_vehicle_accelerates_and_steers() {
    constexpr float delta = 1.0F / 120.0F;
    auto world = make_world();
    RigidBodyDesc body;
    body.position = {0.0F, 10.0F, 0.0F};
    body.mass = 1000.0F;
    body.collision_radius = 1.0F;
    body.principal_inertia = {100.0F, 100.0F, 100.0F};
    body.drag_coefficient = 0.0F;
    body.linear_damping = 0.0F;
    body.angular_damping = 0.0F;
    const auto body_id = world.add_body(body);
    ArcadeVehicleController vehicle{world, body_id};

    for (int frame = 0; frame < 60; ++frame) {
        vehicle.update({1.0F, 0.5F, 0.0F, false}, delta);
        (void)world.step(delta);
    }

    expect(world.body(body_id).linear_velocity().z < -1.0F,
           "vehicle throttle accelerates in its forward direction");
    expect(world.body(body_id).angular_velocity().y > 0.0F,
           "vehicle steering creates yaw torque while moving");
}

void test_vehicle_brakes_and_handbrake_reduce_sideways_motion() {
    constexpr float delta = 1.0F / 120.0F;
    auto world = make_world();
    RigidBodyDesc body;
    body.position = {0.0F, 10.0F, 0.0F};
    body.linear_velocity = {8.0F, 0.0F, -10.0F};
    body.mass = 1000.0F;
    body.collision_radius = 1.0F;
    body.principal_inertia = {100.0F, 100.0F, 100.0F};
    body.drag_coefficient = 0.0F;
    body.linear_damping = 0.0F;
    body.angular_damping = 0.0F;
    const auto body_id = world.add_body(body);
    ArcadeVehicleController vehicle{world, body_id};

    const float initial_speed = world.body(body_id).linear_velocity().length();
    vehicle.update({0.0F, 0.0F, 1.0F, true}, delta);
    (void)world.step(delta);

    expect(world.body(body_id).linear_velocity().length() < initial_speed,
           "service brake reduces vehicle speed");
    expect(std::fabs(world.body(body_id).linear_velocity().x) < 8.0F,
           "handbrake still provides controllable lateral friction");
}

void test_invalid_controller_inputs_are_rejected() {
    auto world = make_world();
    const auto body_id = world.add_body(make_character_body());
    CharacterMotor character{world, body_id};

    bool rejected_character = false;
    try {
        character.update({2.0F, 0.0F, false, false},
                         {0.0F, 0.0F, -1.0F},
                         {1.0F, 0.0F, 0.0F},
                         1.0F / 120.0F);
    } catch (const std::invalid_argument&) {
        rejected_character = true;
    }
    expect(rejected_character, "out-of-range character movement input is rejected");

    ArcadeVehicleController vehicle{world, body_id};
    bool rejected_vehicle = false;
    try {
        vehicle.update({0.0F, 0.0F, 2.0F, false}, 1.0F / 120.0F);
    } catch (const std::invalid_argument&) {
        rejected_vehicle = true;
    }
    expect(rejected_vehicle, "out-of-range vehicle brake input is rejected");
}

} // namespace

int main() {
    test_character_moves_relative_to_camera();
    test_character_sprint_and_jump();
    test_vehicle_accelerates_and_steers();
    test_vehicle_brakes_and_handbrake_reduce_sideways_motion();
    test_invalid_controller_inputs_are_rejected();

    std::cout << "All ShellShock gameplay tests passed.\n";
    return EXIT_SUCCESS;
}
