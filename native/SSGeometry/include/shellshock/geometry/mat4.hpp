#pragma once

#include "shellshock/geometry/quaternion.hpp"
#include "shellshock/geometry/vec3.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace shellshock::geometry {

// Column-major storage with column-vector multiplication, suitable for
// uploading directly to common GPU constant-buffer layouts.
struct Mat4 final {
    std::array<float, 16U> values{};

    [[nodiscard]] constexpr float& operator()(std::size_t row, std::size_t column) noexcept {
        return values[column * 4U + row];
    }

    [[nodiscard]] constexpr float operator()(
        std::size_t row,
        std::size_t column) const noexcept {
        return values[column * 4U + row];
    }

    [[nodiscard]] static constexpr Mat4 identity() noexcept {
        Mat4 result;
        result(0U, 0U) = 1.0F;
        result(1U, 1U) = 1.0F;
        result(2U, 2U) = 1.0F;
        result(3U, 3U) = 1.0F;
        return result;
    }

    [[nodiscard]] static Mat4 translation(const Vec3& offset) noexcept {
        Mat4 result = identity();
        result(0U, 3U) = offset.x;
        result(1U, 3U) = offset.y;
        result(2U, 3U) = offset.z;
        return result;
    }

    [[nodiscard]] static Mat4 scale(const Vec3& factors) noexcept {
        Mat4 result{};
        result(0U, 0U) = factors.x;
        result(1U, 1U) = factors.y;
        result(2U, 2U) = factors.z;
        result(3U, 3U) = 1.0F;
        return result;
    }

    [[nodiscard]] static Mat4 rotation(const Quaternion& orientation) {
        const Quaternion q = orientation.normalized();
        const float xx = q.x * q.x;
        const float yy = q.y * q.y;
        const float zz = q.z * q.z;
        const float xy = q.x * q.y;
        const float xz = q.x * q.z;
        const float yz = q.y * q.z;
        const float wx = q.w * q.x;
        const float wy = q.w * q.y;
        const float wz = q.w * q.z;

        Mat4 result = identity();
        result(0U, 0U) = 1.0F - 2.0F * (yy + zz);
        result(0U, 1U) = 2.0F * (xy - wz);
        result(0U, 2U) = 2.0F * (xz + wy);
        result(1U, 0U) = 2.0F * (xy + wz);
        result(1U, 1U) = 1.0F - 2.0F * (xx + zz);
        result(1U, 2U) = 2.0F * (yz - wx);
        result(2U, 0U) = 2.0F * (xz - wy);
        result(2U, 1U) = 2.0F * (yz + wx);
        result(2U, 2U) = 1.0F - 2.0F * (xx + yy);
        return result;
    }

    // Right-handed perspective projection with a zero-to-one depth range.
    [[nodiscard]] static Mat4 perspective(
        float vertical_fov_radians,
        float aspect_ratio,
        float near_plane,
        float far_plane) {
        constexpr float pi = 3.14159265358979323846F;
        if (!std::isfinite(vertical_fov_radians) ||
            vertical_fov_radians <= 0.0F ||
            vertical_fov_radians >= pi ||
            !std::isfinite(aspect_ratio) ||
            aspect_ratio <= 0.0F ||
            !std::isfinite(near_plane) ||
            !std::isfinite(far_plane) ||
            near_plane <= 0.0F ||
            far_plane <= near_plane) {
            throw std::invalid_argument("Invalid perspective projection parameters");
        }

        const float focal_length = 1.0F / std::tan(vertical_fov_radians * 0.5F);
        Mat4 result{};
        result(0U, 0U) = focal_length / aspect_ratio;
        result(1U, 1U) = focal_length;
        result(2U, 2U) = far_plane / (near_plane - far_plane);
        result(2U, 3U) =
            (far_plane * near_plane) / (near_plane - far_plane);
        result(3U, 2U) = -1.0F;
        return result;
    }

    // Right-handed look-at view matrix. The camera looks down its local -Z axis.
    [[nodiscard]] static Mat4 look_at(
        const Vec3& eye,
        const Vec3& target,
        const Vec3& up) {
        const Vec3 forward = (target - eye).normalized();
        const Vec3 right = forward.cross(up).normalized();
        const Vec3 corrected_up = right.cross(forward).normalized();

        Mat4 result = identity();
        result(0U, 0U) = right.x;
        result(0U, 1U) = right.y;
        result(0U, 2U) = right.z;
        result(0U, 3U) = -right.dot(eye);
        result(1U, 0U) = corrected_up.x;
        result(1U, 1U) = corrected_up.y;
        result(1U, 2U) = corrected_up.z;
        result(1U, 3U) = -corrected_up.dot(eye);
        result(2U, 0U) = -forward.x;
        result(2U, 1U) = -forward.y;
        result(2U, 2U) = -forward.z;
        result(2U, 3U) = forward.dot(eye);
        return result;
    }

    [[nodiscard]] constexpr Mat4 operator*(const Mat4& rhs) const noexcept {
        Mat4 result{};
        for (std::size_t column = 0U; column < 4U; ++column) {
            for (std::size_t row = 0U; row < 4U; ++row) {
                for (std::size_t inner = 0U; inner < 4U; ++inner) {
                    result(row, column) +=
                        (*this)(row, inner) * rhs(inner, column);
                }
            }
        }
        return result;
    }

    [[nodiscard]] Vec3 transform_point(const Vec3& point) const {
        const float x =
            (*this)(0U, 0U) * point.x +
            (*this)(0U, 1U) * point.y +
            (*this)(0U, 2U) * point.z +
            (*this)(0U, 3U);
        const float y =
            (*this)(1U, 0U) * point.x +
            (*this)(1U, 1U) * point.y +
            (*this)(1U, 2U) * point.z +
            (*this)(1U, 3U);
        const float z =
            (*this)(2U, 0U) * point.x +
            (*this)(2U, 1U) * point.y +
            (*this)(2U, 2U) * point.z +
            (*this)(2U, 3U);
        const float w =
            (*this)(3U, 0U) * point.x +
            (*this)(3U, 1U) * point.y +
            (*this)(3U, 2U) * point.z +
            (*this)(3U, 3U);
        if (!std::isfinite(w) || std::fabs(w) <= 1.0e-7F) {
            throw std::domain_error("Point transform produced an invalid homogeneous W");
        }
        return {x / w, y / w, z / w};
    }

    [[nodiscard]] constexpr Vec3 transform_vector(const Vec3& vector) const noexcept {
        return {
            (*this)(0U, 0U) * vector.x +
                (*this)(0U, 1U) * vector.y +
                (*this)(0U, 2U) * vector.z,
            (*this)(1U, 0U) * vector.x +
                (*this)(1U, 1U) * vector.y +
                (*this)(1U, 2U) * vector.z,
            (*this)(2U, 0U) * vector.x +
                (*this)(2U, 1U) * vector.y +
                (*this)(2U, 2U) * vector.z
        };
    }

    [[nodiscard]] constexpr bool operator==(const Mat4&) const noexcept = default;
};

} // namespace shellshock::geometry
