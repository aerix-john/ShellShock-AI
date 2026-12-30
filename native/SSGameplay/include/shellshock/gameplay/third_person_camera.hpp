#pragma once

#include "shellshock/geometry/vec3.hpp"
#include "shellshock/physics/physics_world.hpp"
#include "shellshock/renderer/camera.hpp"

namespace shellshock::gameplay {

struct ThirdPersonCameraInput final {
    float look_horizontal{0.0F};
    float look_vertical{0.0F};
    float zoom{0.0F};
    bool reset{false};
};

struct ThirdPersonCameraSettings final {
    renderer::CameraSettings lens{};
    float target_height{1.45F};
    float distance{5.0F};
    float minimum_distance{2.0F};
    float maximum_distance{8.0F};
    float shoulder_offset{0.35F};
    float initial_pitch_radians{0.18F};
    float minimum_pitch_radians{-0.25F};
    float maximum_pitch_radians{1.1F};
    float look_sensitivity{2.4F};
    float zoom_speed{3.0F};
    float smoothing_rate{16.0F};
};

class ThirdPersonCameraController final {
public:
    ThirdPersonCameraController(
        const physics::PhysicsWorld& world,
        physics::BodyId body_id,
        ThirdPersonCameraSettings settings = {});

    void update(
        const ThirdPersonCameraInput& input,
        float delta_seconds);

    [[nodiscard]] const renderer::PerspectiveCamera& camera() const noexcept {
        return camera_;
    }
    [[nodiscard]] float distance() const noexcept { return distance_; }
    [[nodiscard]] float pitch_radians() const noexcept { return pitch_radians_; }
    [[nodiscard]] float yaw_offset_radians() const noexcept { return yaw_offset_radians_; }

private:
    const physics::PhysicsWorld* world_;
    physics::BodyId body_id_;
    ThirdPersonCameraSettings settings_;
    renderer::PerspectiveCamera camera_;
    geometry::Vec3 camera_position_{};
    float distance_{0.0F};
    float pitch_radians_{0.0F};
    float yaw_offset_radians_{0.0F};
    bool initialized_{false};
};

} // namespace shellshock::gameplay
