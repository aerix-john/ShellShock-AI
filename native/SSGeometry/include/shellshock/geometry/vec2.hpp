#pragma once

namespace shellshock::geometry {

struct Vec2 final {
    float x{0.0F};
    float y{0.0F};

    [[nodiscard]] constexpr Vec2 operator+(const Vec2& rhs) const noexcept {
        return {x + rhs.x, y + rhs.y};
    }

    [[nodiscard]] constexpr Vec2 operator-(const Vec2& rhs) const noexcept {
        return {x - rhs.x, y - rhs.y};
    }

    [[nodiscard]] constexpr Vec2 operator*(float scalar) const noexcept {
        return {x * scalar, y * scalar};
    }

    [[nodiscard]] constexpr bool operator==(const Vec2&) const noexcept = default;
};

} // namespace shellshock::geometry
