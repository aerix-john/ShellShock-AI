#include "shellshock/gameplay/third_person_camera.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace shellshock::gameplay {
namespace {

constexpr float pi = 3.14159265358979323846F;
constexpr float two_pi = 2.0F * pi;

void validate_settings(const ThirdPersonCameraSettings& settings) {
    if (!std::isfinite(settings.target_height) ||
        !std::isfinite(settings.distance) ||
        !std::isfinite(settings.minimum_distance) ||
        !std::isfinite(settings.maximum_distance) ||
        settings.minimum_distance <= 0.0F ||
        settings.maximum_distance < settings.minimum_distance ||
        settings.distance < settings.minimum_distance ||
        settings.distance > settings.maximum_distance ||
        !std::isfinite(settings.shoulder_offset) ||
        !std::isfinite(settings.initial_pitch_radians) ||
        !std::isfinite(settings.minimum_pitch_radians) ||
        !std::isfinite(settings.maximum_pitch_radians) ||
        settings.minimum_pitch_radians >= settings.maximum_pitch_radians ||
        settings.initial_pitch_radians < settings.minimum_pitch_radians ||
        settings.initial_pitch_radians > settings.maximum_pitch_radians ||
        !std::isfinite(settings.look_sensitivity) ||
        settings.look_sensitivity < 0.0F ||
        !std::isfinite(settings.zoom_speed) ||
        settings.zoom_speed < 0.0F ||
        !std::isfinite(settings.smoothing_rate) ||
        settings.smoothing_rate <= 0.0F) {
        throw std::invalid_argument("Third-person camera settings are invalid");
    }
}

void validate_delta(float delta_seconds) {
    if (!std::isfinite(delta_seconds) || delta_seconds <= 0.0F) {
        throw std::invalid_argument("Camera update delta must be finite and positive");
    }
}

} // namespace

ThirdPersonCameraController::ThirdPersonCameraController(
    const physics::PhysicsWorld& world,
    physics::BodyId body_id,
    ThirdPersonCameraSettings settings)
    : world_(&world),
      body_id_(body_id),
      settings_(settings),
      camera_(settings.lens),
      distance_(settings.distance),
      pitch_radians_(settings.initial_pitch_radians) {
    validate_settings(settings_);
    if (world_->body(body_id_).is_static()) {
        throw std::invalid_argument("Third-person camera requires a dynamic target body");
    }
}

void ThirdPersonCameraController::update(
    const ThirdPersonCameraInput& input,
    float delta_seconds) {
    validate_delta(delta_seconds);
    if (!std::isfinite(input.look_horizontal) ||
        !std::isfinite(input.look_vertical) ||
        !std::isfinite(input.zoom) ||
        input.look_horizontal < -1.0F || input.look_horizontal > 1.0F ||
        input.look_vertical < -1.0F || input.look_vertical > 1.0F ||
        input.zoom < -1.0F || input.zoom > 1.0F) {
        throw std::invalid_argument("Third-person camera input must be normalized");
    }

    const auto& body = world_->body(body_id_);
    geometry::Vec3 player_forward =
        body.orientation().rotate({0.0F, 0.0F, -1.0F});
    player_forward.y = 0.0F;
    if (player_forward.length() <= 1.0e-6F) {
        player_forward = {0.0F, 0.0F, -1.0F};
    } else {
        player_forward = player_forward.normalized();
    }

    if (input.reset) {
        yaw_offset_radians_ = 0.0F;
        pitch_radians_ = settings_.initial_pitch_radians;
        distance_ = settings_.distance;
    } else {
        yaw_offset_radians_ = std::remainder(
            yaw_offset_radians_ +
                input.look_horizontal * settings_.look_sensitivity * delta_seconds,
            two_pi);
        pitch_radians_ = std::clamp(
            pitch_radians_ -
                input.look_vertical * settings_.look_sensitivity * delta_seconds,
            settings_.minimum_pitch_radians,
            settings_.maximum_pitch_radians);
        distance_ = std::clamp(
            distance_ - input.zoom * settings_.zoom_speed * delta_seconds,
            settings_.minimum_distance,
            settings_.maximum_distance);
    }

    const float player_yaw =
        std::atan2(player_forward.x, -player_forward.z);
    const float orbit_yaw = player_yaw + yaw_offset_radians_;
    const float pitch_cosine = std::cos(pitch_radians_);
    const geometry::Vec3 backward{
        -std::sin(orbit_yaw) * pitch_cosine,
        std::sin(pitch_radians_),
        std::cos(orbit_yaw) * pitch_cosine
    };
    const geometry::Vec3 camera_right{
        std::cos(orbit_yaw),
        0.0F,
        std::sin(orbit_yaw)
    };

    const geometry::Vec3 target =
        body.position() + geometry::Vec3{0.0F, settings_.target_height, 0.0F};
    const geometry::Vec3 desired_position =
        target +
        backward * distance_ +
        camera_right * settings_.shoulder_offset;

    if (!initialized_) {
        camera_position_ = desired_position;
        initialized_ = true;
    } else {
        const float blend = 1.0F -
            std::exp(-settings_.smoothing_rate * delta_seconds);
        camera_position_ =
            camera_position_ + (desired_position - camera_position_) * blend;
    }

    camera_.set_pose(
        camera_position_,
        target,
        {0.0F, 1.0F, 0.0F});
}

} // namespace shellshock::gameplay
