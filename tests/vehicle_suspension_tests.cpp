#include "shellshock/gameplay/vehicle_suspension.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

using shellshock::gameplay::VehicleInput;
using shellshock::gameplay::VehicleSuspensionController;
using shellshock::gameplay::WheelDefinition;
using shellshock::physics::PhysicsSettings;
using shellshock::physics::PhysicsWorld;
using shellshock::physics::RigidBodyDesc;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

PhysicsWorld make_world() {
    PhysicsSettings settings;
    settings.gravity = {0.0F, -9.81F, 0.0F};
    settings.ground_height = 0.0F;
    return PhysicsWorld{settings};
}

RigidBodyDesc make_vehicle_body() {
    RigidBodyDesc body;
    body.position = {0.0F, 1.1F, 0.0F};
    body.mass = 1000.0F;
    body.collision_radius = 0.45F;
    body.principal_inertia = {800.0F, 1400.0F, 800.0F};
    body.linear_damping = 0.02F;
    body.angular_damping = 0.05F;
    body.drag_coefficient = 0.2F;
    body.frontal_area = 2.2F;
    return body;
}

std::vector<WheelDefinition> four_wheels() {
    return {
        {{-0.8F, -0.35F, -1.2F}, 0.3F, 0.5F, 0.18F,
         30000.0F, 4200.0F, 1.2F, 9000.0F, 2500.0F, 4000.0F,
         true, true, false},
        {{0.8F, -0.35F, -1.2F}, 0.3F, 0.5F, 0.18F,
         30000.0F, 4200.0F, 1.2F, 9000.0F, 2500.0F, 4000.0F,
         true, true, false},
        {{-0.8F, -0.35F, 1.2F}, 0.3F, 0.5F, 0.18F,
         30000.0F, 4200.0F, 1.2F, 9000.0F, 2500.0F, 4000.0F,
         false, true, true},
        {{0.8F, -0.35F, 1.2F}, 0.3F, 0.5F, 0.18F,
         30000.0F, 4200.0F, 1.2F, 9000.0F, 2500.0F, 4000.0F,
         false, true, true}
    };
}

void settle_vehicle(
    PhysicsWorld& world,
    VehicleSuspensionController& suspension,
    int frames = 180) {
    constexpr float delta = 1.0F / 120.0F;
    for (int frame = 0; frame < frames; ++frame) {
        suspension.update({}, delta);
        (void)world.step(delta);
    }
}

void test_suspension_supports_vehicle_on_four_wheels() {
    constexpr float delta = 1.0F / 120.0F;
    auto world = make_world();
    const auto body_id = world.add_body(make_vehicle_body());
    VehicleSuspensionController suspension{world, body_id, four_wheels()};

    settle_vehicle(world, suspension);

    std::size_t grounded = 0U;
    float total_normal_force = 0.0F;
    for (const auto& wheel : suspension.wheel_states()) {
        if (wheel.grounded) {
            ++grounded;
            total_normal_force += wheel.normal_force;
            expect(wheel.compression >= 0.0F &&
                       wheel.compression <= 0.5F,
                   "wheel compression remains within suspension travel");
        }
    }
    expect(grounded == 4U,
           "all four wheel probes establish ground contact");
    expect(total_normal_force > 8500.0F,
           "spring-damper forces support the vehicle weight");
    expect(world.body(body_id).position().y > 0.8F,
           "suspension keeps the chassis above the ground plane");
    (void)delta;
}

void test_driven_wheels_generate_forward_traction() {
    constexpr float delta = 1.0F / 120.0F;
    auto world = make_world();
    const auto body_id = world.add_body(make_vehicle_body());
    VehicleSuspensionController suspension{world, body_id, four_wheels()};

    for (int frame = 0; frame < 240; ++frame) {
        suspension.update({1.0F, 0.0F, 0.0F, false}, delta);
        (void)world.step(delta);
    }

    expect(world.body(body_id).linear_velocity().z < -1.0F,
           "powered tires accelerate the vehicle along its forward axis");
}

void test_steered_front_tires_create_yaw_response() {
    constexpr float delta = 1.0F / 120.0F;
    auto world = make_world();
    auto body = make_vehicle_body();
    body.linear_velocity = {0.0F, 0.0F, -8.0F};
    const auto body_id = world.add_body(body);
    VehicleSuspensionController suspension{world, body_id, four_wheels()};

    for (int frame = 0; frame < 30; ++frame) {
        suspension.update({0.0F, 0.6F, 0.0F, false}, delta);
        (void)world.step(delta);
    }

    expect(std::fabs(world.body(body_id).angular_velocity().y) > 0.01F,
           "front wheel steering generates a yaw response through tire forces");
}

void test_tire_lateral_force_reduces_side_slip() {
    constexpr float delta = 1.0F / 120.0F;
    auto world = make_world();
    auto body = make_vehicle_body();
    body.linear_velocity = {4.0F, 0.0F, 0.0F};
    const auto body_id = world.add_body(body);
    VehicleSuspensionController suspension{world, body_id, four_wheels()};

    const float initial_side_speed =
        std::fabs(world.body(body_id).linear_velocity().x);
    for (int frame = 0; frame < 24; ++frame) {
        suspension.update({}, delta);
        (void)world.step(delta);
    }

    expect(std::fabs(world.body(body_id).linear_velocity().x) < initial_side_speed,
           "tire lateral stiffness reduces sideways slip");
}

void test_suspension_rejects_invalid_wheel_and_input_data() {
    auto world = make_world();
    const auto body_id = world.add_body(make_vehicle_body());

    auto invalid_wheels = four_wheels();
    invalid_wheels[0U].spring_rate = -1.0F;
    bool rejected_wheel = false;
    try {
        VehicleSuspensionController suspension{
            world, body_id, std::move(invalid_wheels)
        };
        (void)suspension;
    } catch (const std::invalid_argument&) {
        rejected_wheel = true;
    }
    expect(rejected_wheel, "negative wheel spring rate is rejected");

    VehicleSuspensionController suspension{world, body_id, four_wheels()};
    bool rejected_input = false;
    try {
        suspension.update({0.0F, 2.0F, 0.0F, false}, 1.0F / 120.0F);
    } catch (const std::invalid_argument&) {
        rejected_input = true;
    }
    expect(rejected_input, "unnormalized steering input is rejected");
}

} // namespace

int main() {
    test_suspension_supports_vehicle_on_four_wheels();
    test_driven_wheels_generate_forward_traction();
    test_steered_front_tires_create_yaw_response();
    test_tire_lateral_force_reduces_side_slip();
    test_suspension_rejects_invalid_wheel_and_input_data();

    std::cout << "All ShellShock vehicle-suspension tests passed.\n";
    return EXIT_SUCCESS;
}
