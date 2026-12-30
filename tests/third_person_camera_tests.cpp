#include "shellshock/gameplay/third_person_camera.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {

using shellshock::gameplay::ThirdPersonCameraController;
using shellshock::gameplay::ThirdPersonCameraInput;
using shellshock::gameplay::ThirdPersonCameraSettings;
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

void test_camera_follows_behind_player() {
    auto world = make_world();
    RigidBodyDesc body;
    body.position = {10.0F, 0.0F, -3.0F};
    body.mass = 80.0F;
    body.drag_coefficient = 0.0F;
    const auto id = world.add_body(body);

    ThirdPersonCameraSettings settings;
    settings.smoothing_rate = 1000.0F;
    ThirdPersonCameraController camera{world, id, settings};
    camera.update({}, 1.0F / 60.0F);

    const auto& pose = camera.camera().settings();
    expect(pose.position.z > body.position.z &&
               pose.position.y > body.position.y,
           "third-person camera sits behind and above the player");
    expect(near(pose.target.y, body.position.y + settings.target_height),
           "camera aims at the configured player target height");
}

void test_camera_orbit_and_zoom_are_controllable() {
    auto world = make_world();
    RigidBodyDesc body;
    body.position = {0.0F, 0.0F, 0.0F};
    body.mass = 80.0F;
    body.drag_coefficient = 0.0F;
    const auto id = world.add_body(body);

    ThirdPersonCameraSettings settings;
    settings.smoothing_rate = 1000.0F;
    ThirdPersonCameraController camera{world, id, settings};
    camera.update({}, 1.0F / 60.0F);
    const float initial_distance =
        (camera.camera().settings().position -
         camera.camera().settings().target).length();

    camera.update({1.0F, 0.0F, 0.0F, false}, 0.5F);
    expect(camera.yaw_offset_radians() > 0.0F &&
               camera.camera().settings().position.x < 0.0F,
           "horizontal look input orbits around the player");

    camera.update({0.0F, 0.0F, 1.0F, false}, 0.5F);
    const float zoomed_distance =
        (camera.camera().settings().position -
         camera.camera().settings().target).length();
    expect(camera.distance() < settings.distance &&
               zoomed_distance < initial_distance,
           "zoom input moves the camera closer");

    camera.update({0.0F, 0.0F, 0.0F, true}, 1.0F / 60.0F);
    expect(near(camera.yaw_offset_radians(), 0.0F) &&
               near(camera.pitch_radians(), settings.initial_pitch_radians) &&
               near(camera.distance(), settings.distance),
           "camera reset restores default orbit settings");
}

void test_camera_smoothing_moves_toward_new_player_position() {
    auto world = make_world();
    RigidBodyDesc body;
    body.mass = 80.0F;
    body.drag_coefficient = 0.0F;
    const auto id = world.add_body(body);

    ThirdPersonCameraSettings settings;
    settings.smoothing_rate = 2.0F;
    ThirdPersonCameraController camera{world, id, settings};
    camera.update({}, 1.0F / 60.0F);
    const float previous_x = camera.camera().settings().position.x;

    world.apply_impulse(id, {10.0F, 0.0F, 0.0F});
    (void)world.step(1.0F / 60.0F);
    camera.update({}, 1.0F / 60.0F);

    expect(camera.camera().settings().position.x > previous_x,
           "camera smoothing follows the player's changed position");
}

void test_camera_rejects_invalid_settings_and_inputs() {
    auto world = make_world();
    RigidBodyDesc body;
    const auto id = world.add_body(body);

    bool rejected_settings = false;
    try {
        ThirdPersonCameraSettings settings;
        settings.minimum_distance = 10.0F;
        settings.maximum_distance = 2.0F;
        ThirdPersonCameraController camera{world, id, settings};
        (void)camera;
    } catch (const std::invalid_argument&) {
        rejected_settings = true;
    }
    expect(rejected_settings, "invalid camera distance range is rejected");

    ThirdPersonCameraController camera{world, id};
    bool rejected_input = false;
    try {
        camera.update({2.0F, 0.0F, 0.0F, false}, 1.0F / 60.0F);
    } catch (const std::invalid_argument&) {
        rejected_input = true;
    }
    expect(rejected_input, "out-of-range camera input is rejected");
}

} // namespace

int main() {
    test_camera_follows_behind_player();
    test_camera_orbit_and_zoom_are_controllable();
    test_camera_smoothing_moves_toward_new_player_position();
    test_camera_rejects_invalid_settings_and_inputs();

    std::cout << "All ShellShock third-person camera tests passed.\n";
    return EXIT_SUCCESS;
}
