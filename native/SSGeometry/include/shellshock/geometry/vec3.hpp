#pragma once

#include <cmath>
#include <stdexcept>

namespace shellshock::geometry {

struct Vec3 final {
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};

    [[nodiscard]] constexpr Vec3 operator+(const Vec3& rhs) const noexcept {
        return {x + rhs.x, y + rhs.y, z + rhs.z};
    }

    [[nodiscard]] constexpr Vec3 operator-(const Vec3& rhs) const noexcept {
        return {x - rhs.x, y - rhs.y, z - rhs.z};
    }

    [[nodiscard]] constexpr Vec3 operator*(float scalar) const noexcept {
        return {x * scalar, y * scalar, z * scalar};
    }

    [[nodiscard]] constexpr float dot(const Vec3& rhs) const noexcept {
        return x * rhs.x + y * rhs.y + z * rhs.z;
    }

    [[nodiscard]] constexpr Vec3 cross(const Vec3& rhs) const noexcept {
        return {
            y * rhs.z - z * rhs.y,
            z * rhs.x - x * rhs.z,
            x * rhs.y - y * rhs.x
        };
    }

    [[nodiscard]] float length() const noexcept {
        return std::sqrt(dot(*this));
    }

    [[nodiscard]] Vec3 normalized() const {
        const float magnitude = length();
        if (magnitude <= 1.0e-7F) {
            throw std::domain_error("Cannot normalize a zero-length Vec3");
        }
        return *this * (1.0F / magnitude);
    }

    [[nodiscard]] constexpr bool operator==(const Vec3&) const noexcept = default;
};

} // namespace shellshock::geometry
