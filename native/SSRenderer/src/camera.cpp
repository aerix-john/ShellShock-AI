#include "shellshock/renderer/camera.hpp"

namespace shellshock::renderer {

PerspectiveCamera::PerspectiveCamera(CameraSettings settings)
    : settings_(settings),
      view_(geometry::Mat4::look_at(
          settings_.position, settings_.target, settings_.up)),
      projection_(geometry::Mat4::perspective(
          settings_.vertical_fov_radians,
          settings_.aspect_ratio,
          settings_.near_plane,
          settings_.far_plane)) {
    rebuild_view_projection();
}

void PerspectiveCamera::set_pose(
    const geometry::Vec3& position,
    const geometry::Vec3& target,
    const geometry::Vec3& up) {
    const geometry::Mat4 next_view = geometry::Mat4::look_at(position, target, up);
    settings_.position = position;
    settings_.target = target;
    settings_.up = up;
    view_ = next_view;
    rebuild_view_projection();
}

void PerspectiveCamera::set_lens(
    float vertical_fov_radians,
    float aspect_ratio,
    float near_plane,
    float far_plane) {
    const geometry::Mat4 next_projection = geometry::Mat4::perspective(
        vertical_fov_radians, aspect_ratio, near_plane, far_plane);
    settings_.vertical_fov_radians = vertical_fov_radians;
    settings_.aspect_ratio = aspect_ratio;
    settings_.near_plane = near_plane;
    settings_.far_plane = far_plane;
    projection_ = next_projection;
    rebuild_view_projection();
}

void PerspectiveCamera::set_aspect_ratio(float aspect_ratio) {
    set_lens(
        settings_.vertical_fov_radians,
        aspect_ratio,
        settings_.near_plane,
        settings_.far_plane);
}

void PerspectiveCamera::rebuild_view_projection() noexcept {
    view_projection_ = projection_ * view_;
}

} // namespace shellshock::renderer
