#include "shellshock/renderer/pbr.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace shellshock::renderer {
namespace {

constexpr float pi = 3.14159265358979323846F;
constexpr float epsilon = 1.0e-6F;

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

[[nodiscard]] geometry::Vec3 multiply(
    const geometry::Vec3& lhs,
    const geometry::Vec3& rhs) noexcept {
    return {lhs.x * rhs.x, lhs.y * rhs.y, lhs.z * rhs.z};
}

[[nodiscard]] geometry::Vec3 clamp_non_negative(
    const geometry::Vec3& value) noexcept {
    return {
        std::max(value.x, 0.0F),
        std::max(value.y, 0.0F),
        std::max(value.z, 0.0F)
    };
}

void validate_material(const PbrMaterial& material) {
    if (!finite(material.base_color) ||
        material.base_color.x < 0.0F || material.base_color.x > 1.0F ||
        material.base_color.y < 0.0F || material.base_color.y > 1.0F ||
        material.base_color.z < 0.0F || material.base_color.z > 1.0F ||
        !std::isfinite(material.metallic) ||
        material.metallic < 0.0F || material.metallic > 1.0F ||
        !std::isfinite(material.roughness) ||
        material.roughness < 0.0F || material.roughness > 1.0F ||
        !std::isfinite(material.ambient_occlusion) ||
        material.ambient_occlusion < 0.0F ||
        material.ambient_occlusion > 1.0F) {
        throw std::invalid_argument("Invalid physically based material parameters");
    }
}

void validate_radiance(const geometry::Vec3& radiance) {
    if (!finite(radiance) ||
        radiance.x < 0.0F ||
        radiance.y < 0.0F ||
        radiance.z < 0.0F) {
        throw std::invalid_argument("Radiance must be finite and non-negative");
    }
}

[[nodiscard]] float pow5(float value) noexcept {
    const float squared = value * value;
    return squared * squared * value;
}

[[nodiscard]] geometry::Vec3 fresnel_schlick(
    float cosine,
    const geometry::Vec3& f0) noexcept {
    const float factor = pow5(1.0F - std::clamp(cosine, 0.0F, 1.0F));
    return {
        f0.x + (1.0F - f0.x) * factor,
        f0.y + (1.0F - f0.y) * factor,
        f0.z + (1.0F - f0.z) * factor
    };
}

} // namespace

geometry::Vec3 evaluate_direct_light(
    const PbrMaterial& material,
    const geometry::Vec3& normal,
    const geometry::Vec3& view_direction,
    const geometry::Vec3& direction_to_light,
    const geometry::Vec3& light_radiance) {
    validate_material(material);
    validate_radiance(light_radiance);

    if (!finite(normal) || !finite(view_direction) || !finite(direction_to_light)) {
        throw std::invalid_argument("BRDF directions must be finite");
    }

    const geometry::Vec3 n = normal.normalized();
    const geometry::Vec3 v = view_direction.normalized();
    const geometry::Vec3 l = direction_to_light.normalized();
    const float n_dot_v = std::max(n.dot(v), 0.0F);
    const float n_dot_l = std::max(n.dot(l), 0.0F);
    if (n_dot_v <= epsilon || n_dot_l <= epsilon) {
        return {};
    }

    const geometry::Vec3 half_sum = v + l;
    if (half_sum.length() <= epsilon) {
        return {};
    }
    const geometry::Vec3 h = half_sum.normalized();
    const float n_dot_h = std::max(n.dot(h), 0.0F);
    const float v_dot_h = std::max(v.dot(h), 0.0F);

    // GGX normal distribution. Squaring perceptual roughness gives alpha;
    // the distribution uses alpha squared.
    const float roughness = std::max(material.roughness, 0.045F);
    const float alpha = roughness * roughness;
    const float alpha_squared = alpha * alpha;
    const float distribution_denominator =
        n_dot_h * n_dot_h * (alpha_squared - 1.0F) + 1.0F;
    const float distribution =
        alpha_squared /
        std::max(pi * distribution_denominator * distribution_denominator, epsilon);

    // Smith-Schlick masking-shadowing approximation.
    const float k_value = (roughness + 1.0F) * (roughness + 1.0F) / 8.0F;
    const float geometry_view =
        n_dot_v / std::max(n_dot_v * (1.0F - k_value) + k_value, epsilon);
    const float geometry_light =
        n_dot_l / std::max(n_dot_l * (1.0F - k_value) + k_value, epsilon);
    const float geometry_term = geometry_view * geometry_light;

    const float dielectric_f0 = 0.04F * (1.0F - material.metallic);
    const geometry::Vec3 f0{
        dielectric_f0 + material.base_color.x * material.metallic,
        dielectric_f0 + material.base_color.y * material.metallic,
        dielectric_f0 + material.base_color.z * material.metallic
    };
    const geometry::Vec3 fresnel = fresnel_schlick(v_dot_h, f0);

    const float specular_scale =
        distribution * geometry_term /
        std::max(4.0F * n_dot_v * n_dot_l, epsilon);
    const geometry::Vec3 specular = fresnel * specular_scale;

    const geometry::Vec3 diffuse_weight{
        (1.0F - fresnel.x) * (1.0F - material.metallic),
        (1.0F - fresnel.y) * (1.0F - material.metallic),
        (1.0F - fresnel.z) * (1.0F - material.metallic)
    };
    const geometry::Vec3 diffuse = multiply(
        diffuse_weight,
        material.base_color) * (1.0F / pi);

    return multiply(diffuse + specular, light_radiance) * n_dot_l;
}

geometry::Vec3 evaluate_ambient_approximation(
    const PbrMaterial& material,
    const geometry::Vec3& ambient_radiance) {
    validate_material(material);
    validate_radiance(ambient_radiance);

    const geometry::Vec3 diffuse_albedo =
        material.base_color * ((1.0F - material.metallic) *
                               material.ambient_occlusion);
    return clamp_non_negative(multiply(diffuse_albedo, ambient_radiance));
}

} // namespace shellshock::renderer
