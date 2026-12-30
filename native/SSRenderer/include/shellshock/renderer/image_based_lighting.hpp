#pragma once

#include "shellshock/geometry/vec3.hpp"
#include "shellshock/renderer/pbr.hpp"

#include <array>

namespace shellshock::renderer {

// Real, orthonormal SH basis in this order:
// Y00, Y1-1, Y10, Y11, Y2-2, Y2-1, Y20, Y21, Y22.
// Coefficients are pre-convolved with the Lambertian cosine lobe and encode
// world-space diffuse irradiance, not raw environment radiance.
struct SphericalHarmonicsIrradiance final {
    std::array<geometry::Vec3, 9U> coefficients{};
};

[[nodiscard]] geometry::Vec3 evaluate_diffuse_ibl(
    const PbrMaterial& material,
    const geometry::Vec3& world_normal,
    const SphericalHarmonicsIrradiance& irradiance);

} // namespace shellshock::renderer
