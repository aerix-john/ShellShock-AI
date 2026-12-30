#include "shellshock/renderer/image_based_lighting.hpp"

#include <algorithm>
#include <cstddef>
#include <cmath>
#include <stdexcept>

namespace shellshock::renderer {
namespace {

constexpr float inverse_pi = 0.31830988618379067154F;

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

void validate_material(const PbrMaterial& material) {
    if (!finite(material.base_color) ||
        material.base_color.x < 0.0F || material.base_color.x > 1.0F ||
        material.base_color.y < 0.0F || material.base_color.y > 1.0F ||
        material.base_color.z < 0.0F || material.base_color.z > 1.0F ||
        !std::isfinite(material.metallic) ||
        material.metallic < 0.0F || material.metallic > 1.0F ||
        !std::isfinite(material.ambient_occlusion) ||
        material.ambient_occlusion < 0.0F ||
        material.ambient_occlusion > 1.0F) {
        throw std::invalid_argument("Invalid material for diffuse image-based lighting");
    }
}

[[nodiscard]] geometry::Vec3 max_zero(const geometry::Vec3& value) noexcept {
    return {
        std::max(value.x, 0.0F),
        std::max(value.y, 0.0F),
        std::max(value.z, 0.0F)
    };
}

} // namespace

geometry::Vec3 evaluate_diffuse_ibl(
    const PbrMaterial& material,
    const geometry::Vec3& world_normal,
    const SphericalHarmonicsIrradiance& irradiance) {
    validate_material(material);
    if (!finite(world_normal)) {
        throw std::invalid_argument("IBL normal must be finite");
    }

    for (const auto& coefficient : irradiance.coefficients) {
        if (!finite(coefficient)) {
            throw std::invalid_argument("Spherical-harmonic coefficients must be finite");
        }
    }

    const geometry::Vec3 normal = world_normal.normalized();
    const float x = normal.x;
    const float y = normal.y;
    const float z = normal.z;

    const std::array<float, 9U> basis{{
        0.282095F,
        0.488603F * y,
        0.488603F * z,
        0.488603F * x,
        1.092548F * x * y,
        1.092548F * y * z,
        0.315392F * (3.0F * z * z - 1.0F),
        1.092548F * x * z,
        0.546274F * (x * x - y * y)
    }};

    geometry::Vec3 incoming_irradiance{};
    for (std::size_t index = 0U; index < basis.size(); ++index) {
        incoming_irradiance =
            incoming_irradiance + irradiance.coefficients[index] * basis[index];
    }
    incoming_irradiance = max_zero(incoming_irradiance);

    const float diffuse_weight =
        (1.0F - material.metallic) *
        material.ambient_occlusion *
        inverse_pi;
    return {
        material.base_color.x * incoming_irradiance.x * diffuse_weight,
        material.base_color.y * incoming_irradiance.y * diffuse_weight,
        material.base_color.z * incoming_irradiance.z * diffuse_weight
    };
}

} // namespace shellshock::renderer
