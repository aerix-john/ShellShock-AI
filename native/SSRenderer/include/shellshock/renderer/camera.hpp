#pragma once

#include "shellshock/geometry/mat4.hpp"
#include "shellshock/geometry/vec3.hpp"
#include "shellshock/renderer/frustum.hpp"

namespace shellshock::renderer {

struct CameraSettings final {
    geometry::Vec3 position{0.0F, 0.0F, 5.0F};
    geometry::Vec3 target{0.0F, 0.0F, 0.0F};
    geometry::Vec3 up{0.0F, 1.0F, 0.0F};
    float vertical_fov_radians{1.04719755F};
    float aspect_ratio{16.0F / 9.0F};
    float near_plane{0.1F};
    float far_plane{1000.0F};
};

class PerspectiveCamera final {
public:
    explicit PerspectiveCamera(CameraSettings settings = {});

    void set_pose(
        const geometry::Vec3& position,
        const geometry::Vec3& target,
        const geometry::Vec3& up);
    void set_lens(
        float vertical_fov_radians,
        float aspect_ratio,
        float near_plane,
        float far_plane);
    void set_aspect_ratio(float aspect_ratio);

    [[nodiscard]] const geometry::Mat4& view_matrix() const noexcept { return view_; }
    [[nodiscard]] const geometry::Mat4& projection_matrix() const noexcept {
        return projection_;
    }
    [[nodiscard]] const geometry::Mat4& view_projection_matrix() const noexcept {
        return view_projection_;
    }
    [[nodiscard]] const CameraSettings& settings() const noexcept { return settings_; }
    [[nodiscard]] Frustum frustum() const {
        return Frustum::from_view_projection(view_projection_);
    }

private:
    void rebuild_view_projection() noexcept;

    CameraSettings settings_;
    geometry::Mat4 view_;
    geometry::Mat4 projection_;
    geometry::Mat4 view_projection_;
};

} // namespace shellshock::renderer
