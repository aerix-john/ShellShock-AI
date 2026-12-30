#pragma once

#include "shellshock/geometry/mat4.hpp"
#include "shellshock/geometry/vec3.hpp"

#include <array>
#include <cmath>
#include <stdexcept>

namespace shellshock::renderer {

struct FrustumPlane final {
    geometry::Vec3 normal{};
    float distance{0.0F};

    [[nodiscard]] constexpr float signed_distance(
        const geometry::Vec3& point) const noexcept {
        return normal.dot(point) + distance;
    }
};

class Frustum final {
public:
    // Extracts planes from a right-handed, zero-to-one-depth view-projection matrix.
    [[nodiscard]] static Frustum from_view_projection(
        const geometry::Mat4& matrix) {
        const auto make_plane = [](float a, float b, float c, float d) {
            const float magnitude = std::sqrt(a * a + b * b + c * c);
            if (!std::isfinite(magnitude) || magnitude <= 1.0e-7F) {
                throw std::domain_error("View-projection matrix produced a degenerate frustum plane");
            }
            return FrustumPlane{
                {a / magnitude, b / magnitude, c / magnitude},
                d / magnitude
            };
        };

        const auto row = [&matrix](std::size_t index) {
            return std::array<float, 4U>{
                matrix(index, 0U),
                matrix(index, 1U),
                matrix(index, 2U),
                matrix(index, 3U)
            };
        };

        const auto r0 = row(0U);
        const auto r1 = row(1U);
        const auto r2 = row(2U);
        const auto r3 = row(3U);

        Frustum result;
        // Plane order: left, right, bottom, top, near, far.
        result.planes_[0U] = make_plane(
            r3[0U] + r0[0U], r3[1U] + r0[1U],
            r3[2U] + r0[2U], r3[3U] + r0[3U]);
        result.planes_[1U] = make_plane(
            r3[0U] - r0[0U], r3[1U] - r0[1U],
            r3[2U] - r0[2U], r3[3U] - r0[3U]);
        result.planes_[2U] = make_plane(
            r3[0U] + r1[0U], r3[1U] + r1[1U],
            r3[2U] + r1[2U], r3[3U] + r1[3U]);
        result.planes_[3U] = make_plane(
            r3[0U] - r1[0U], r3[1U] - r1[1U],
            r3[2U] - r1[2U], r3[3U] - r1[3U]);
        result.planes_[4U] = make_plane(
            r2[0U], r2[1U], r2[2U], r2[3U]);
        result.planes_[5U] = make_plane(
            r3[0U] - r2[0U], r3[1U] - r2[1U],
            r3[2U] - r2[2U], r3[3U] - r2[3U]);
        return result;
    }

    [[nodiscard]] bool contains_point(const geometry::Vec3& point) const {
        validate_point(point);
        for (const auto& plane : planes_) {
            if (plane.signed_distance(point) < 0.0F) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] bool intersects_sphere(
        const geometry::Vec3& center,
        float radius) const {
        validate_point(center);
        if (!std::isfinite(radius) || radius < 0.0F) {
            throw std::invalid_argument("Frustum sphere radius must be finite and non-negative");
        }
        for (const auto& plane : planes_) {
            if (plane.signed_distance(center) < -radius) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] bool intersects_aabb(
        const geometry::Vec3& center,
        const geometry::Vec3& half_extents) const {
        validate_point(center);
        validate_point(half_extents);
        if (half_extents.x < 0.0F ||
            half_extents.y < 0.0F ||
            half_extents.z < 0.0F) {
            throw std::invalid_argument("AABB half extents must be non-negative");
        }

        for (const auto& plane : planes_) {
            const float projected_radius =
                std::fabs(plane.normal.x) * half_extents.x +
                std::fabs(plane.normal.y) * half_extents.y +
                std::fabs(plane.normal.z) * half_extents.z;
            if (plane.signed_distance(center) + projected_radius < 0.0F) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] const std::array<FrustumPlane, 6U>& planes() const noexcept {
        return planes_;
    }

private:
    static void validate_point(const geometry::Vec3& point) {
        if (!std::isfinite(point.x) ||
            !std::isfinite(point.y) ||
            !std::isfinite(point.z)) {
            throw std::invalid_argument("Frustum query vectors must be finite");
        }
    }

    std::array<FrustumPlane, 6U> planes_{};
};

} // namespace shellshock::renderer
