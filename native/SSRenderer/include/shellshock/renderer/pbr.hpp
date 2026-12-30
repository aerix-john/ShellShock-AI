#pragma once

#include "shellshock/geometry/vec3.hpp"

namespace shellshock::renderer {

struct PbrMaterial final {
    geometry::Vec3 base_color{0.8F, 0.8F, 0.8F};
    float metallic{0.0F};
    float roughness{0.5F};
    float ambient_occlusion{1.0F};
};

// CPU reference for a Cook-Torrance microfacet BRDF using GGX distribution,
// Schlick Fresnel, and Smith-Schlick geometry. Directions point away from
// the surface: normal, view_direction, and direction_to_light.
[[nodiscard]] geometry::Vec3 evaluate_direct_light(
    const PbrMaterial& material,
    const geometry::Vec3& normal,
    const geometry::Vec3& view_direction,
    const geometry::Vec3& direction_to_light,
    const geometry::Vec3& light_radiance);

// Diffuse ambient approximation for tests/previews. A production renderer
// should replace this term with image-based lighting and a prefiltered BRDF LUT.
[[nodiscard]] geometry::Vec3 evaluate_ambient_approximation(
    const PbrMaterial& material,
    const geometry::Vec3& ambient_radiance);

} // namespace shellshock::renderer
