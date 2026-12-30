#pragma once

#include "shellshock/geometry/vec3.hpp"
#include "shellshock/renderer/pbr.hpp"

namespace shellshock::renderer {

enum class LightType {
    Directional,
    Point,
    Spot
};

struct Light final {
    LightType type{LightType::Directional};
    // Directional: direction light rays travel. Spot: direction from source outward.
    geometry::Vec3 direction{0.0F, -1.0F, 0.0F};
    geometry::Vec3 position{};
    geometry::Vec3 color{1.0F, 1.0F, 1.0F};
    float intensity{1.0F};
    float range{20.0F};
    float inner_cone_radians{0.35F};
    float outer_cone_radians{0.6F};
};

struct LightSample final {
    bool active{false};
    geometry::Vec3 direction_to_light{};
    geometry::Vec3 radiance{};
};

// Evaluates the light at a world position. Point/spot lights use inverse-square
// attenuation with a smooth finite-range fade; spotlights use a soft cone edge.
[[nodiscard]] LightSample sample_light(
    const Light& light,
    const geometry::Vec3& world_position);

[[nodiscard]] geometry::Vec3 evaluate_light(
    const PbrMaterial& material,
    const geometry::Vec3& normal,
    const geometry::Vec3& view_direction,
    const geometry::Vec3& world_position,
    const Light& light);

} // namespace shellshock::renderer
