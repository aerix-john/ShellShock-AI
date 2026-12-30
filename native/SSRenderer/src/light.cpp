#include "shellshock/renderer/light.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace shellshock::renderer {
namespace {

constexpr float epsilon = 1.0e-6F;
constexpr float pi = 3.14159265358979323846F;

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

void validate_light(const Light& light) {
    if (!finite(light.position) ||
        !finite(light.direction) ||
        !finite(light.color) ||
        light.color.x < 0.0F ||
        light.color.y < 0.0F ||
        light.color.z < 0.0F ||
        !std::isfinite(light.intensity) ||
        light.intensity < 0.0F) {
        throw std::invalid_argument("Light contains invalid position, direction, color, or intensity");
    }

    if (light.type != LightType::Point &&
        light.direction.length() <= 1.0e-7F) {
        throw std::invalid_argument("Directional and spot lights require a non-zero direction");
    }

    if (light.type != LightType::Directional) {
        if (!std::isfinite(light.range) || light.range <= 0.0F) {
            throw std::invalid_argument("Point and spot light ranges must be finite and positive");
        }
    }

    if (light.type == LightType::Spot) {
        if (!std::isfinite(light.inner_cone_radians) ||
            !std::isfinite(light.outer_cone_radians) ||
            light.inner_cone_radians < 0.0F ||
            light.outer_cone_radians <= light.inner_cone_radians ||
            light.outer_cone_radians >= pi) {
            throw std::invalid_argument("Spotlight cone angles are invalid");
        }
    }
}

[[nodiscard]] geometry::Vec3 scale_color(
    const geometry::Vec3& color,
    float scale) noexcept {
    return color * scale;
}

[[nodiscard]] float smooth_range_falloff(float distance, float range) noexcept {
    const float normalized_distance = distance / range;
    const float fourth_power =
        normalized_distance * normalized_distance *
        normalized_distance * normalized_distance;
    const float remaining = std::clamp(1.0F - fourth_power, 0.0F, 1.0F);
    return remaining * remaining;
}

} // namespace

LightSample sample_light(
    const Light& light,
    const geometry::Vec3& world_position) {
    validate_light(light);
    if (!finite(world_position)) {
        throw std::invalid_argument("Light sample position must be finite");
    }

    if (light.intensity == 0.0F) {
        return {};
    }

    if (light.type == LightType::Directional) {
        return {
            true,
            light.direction.normalized() * -1.0F,
            scale_color(light.color, light.intensity)
        };
    }

    const geometry::Vec3 offset = light.position - world_position;
    const float distance_squared = offset.dot(offset);
    if (distance_squared <= epsilon * epsilon) {
        return {};
    }

    const float distance = std::sqrt(distance_squared);
    if (distance >= light.range) {
        return {};
    }

    const geometry::Vec3 direction_to_light = offset * (1.0F / distance);
    float attenuation =
        smooth_range_falloff(distance, light.range) /
        std::max(distance_squared, epsilon);

    if (light.type == LightType::Spot) {
        const geometry::Vec3 direction_from_source = offset * -1.0F;
        const float cosine = light.direction.normalized().dot(
            direction_from_source * (1.0F / distance));
        const float inner_cosine = std::cos(light.inner_cone_radians);
        const float outer_cosine = std::cos(light.outer_cone_radians);
        const float cone_fraction = std::clamp(
            (cosine - outer_cosine) /
                std::max(inner_cosine - outer_cosine, epsilon),
            0.0F,
            1.0F);
        const float cone_factor =
            cone_fraction * cone_fraction * (3.0F - 2.0F * cone_fraction);
        attenuation *= cone_factor;
        if (cone_factor <= 0.0F) {
            return {};
        }
    }

    return {
        true,
        direction_to_light,
        scale_color(light.color, light.intensity * attenuation)
    };
}

geometry::Vec3 evaluate_light(
    const PbrMaterial& material,
    const geometry::Vec3& normal,
    const geometry::Vec3& view_direction,
    const geometry::Vec3& world_position,
    const Light& light) {
    const LightSample sample = sample_light(light, world_position);
    if (!sample.active) {
        return {};
    }
    return evaluate_direct_light(
        material,
        normal,
        view_direction,
        sample.direction_to_light,
        sample.radiance);
}

} // namespace shellshock::renderer
