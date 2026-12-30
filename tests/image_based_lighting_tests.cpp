#include "shellshock/renderer/image_based_lighting.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace {

using shellshock::geometry::Vec3;
using shellshock::renderer::PbrMaterial;
using shellshock::renderer::SphericalHarmonicsIrradiance;
using shellshock::renderer::evaluate_diffuse_ibl;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float lhs, float rhs, float tolerance = 1.0e-3F) {
    return std::fabs(lhs - rhs) <= tolerance;
}

void test_uniform_environment_produces_direction_independent_irradiance() {
    SphericalHarmonicsIrradiance environment;
    // Y00 = 0.282095. This coefficient represents pi units of uniform
    // Lambertian irradiance in each RGB channel.
    environment.coefficients[0U] = {
        3.14159265F / 0.282095F,
        3.14159265F / 0.282095F,
        3.14159265F / 0.282095F
    };

    PbrMaterial material;
    material.base_color = {0.8F, 0.5F, 0.25F};

    const Vec3 up = evaluate_diffuse_ibl(
        material, {0.0F, 1.0F, 0.0F}, environment);
    const Vec3 side = evaluate_diffuse_ibl(
        material, {1.0F, 0.0F, 0.0F}, environment);
    expect(near(up.x, 0.8F) && near(up.y, 0.5F) && near(up.z, 0.25F),
           "uniform irradiance reproduces diffuse albedo");
    expect(near(up.x, side.x) && near(up.y, side.y),
           "constant environment is independent of normal direction");
}

void test_environment_coefficients_encode_directional_irradiance() {
    SphericalHarmonicsIrradiance environment;
    environment.coefficients[3U] = {2.0F, 2.0F, 2.0F};

    PbrMaterial material;
    const Vec3 positive_x =
        evaluate_diffuse_ibl(material, {1.0F, 0.0F, 0.0F}, environment);
    const Vec3 negative_x =
        evaluate_diffuse_ibl(material, {-1.0F, 0.0F, 0.0F}, environment);

    expect(positive_x.x > negative_x.x,
           "first-order SH coefficients encode directional environment lighting");
    expect(negative_x.x == 0.0F,
           "negative reconstructed irradiance is clamped to zero");
}

void test_metallic_and_occlusion_control_diffuse_ibl() {
    SphericalHarmonicsIrradiance environment;
    environment.coefficients[0U] = {8.0F, 8.0F, 8.0F};

    PbrMaterial dielectric;
    const Vec3 lit = evaluate_diffuse_ibl(
        dielectric, {0.0F, 1.0F, 0.0F}, environment);

    PbrMaterial metal = dielectric;
    metal.metallic = 1.0F;
    const Vec3 metal_result = evaluate_diffuse_ibl(
        metal, {0.0F, 1.0F, 0.0F}, environment);

    PbrMaterial occluded = dielectric;
    occluded.ambient_occlusion = 0.0F;
    const Vec3 occluded_result = evaluate_diffuse_ibl(
        occluded, {0.0F, 1.0F, 0.0F}, environment);

    expect(lit.x > 0.0F && metal_result == Vec3{} && occluded_result == Vec3{},
           "metallic surfaces and fully occluded areas receive no diffuse IBL");
}

void test_invalid_normal_material_and_coefficients_are_rejected() {
    SphericalHarmonicsIrradiance environment;
    PbrMaterial material;

    bool rejected_normal = false;
    try {
        (void)evaluate_diffuse_ibl(material, {}, environment);
    } catch (const std::domain_error&) {
        rejected_normal = true;
    }
    expect(rejected_normal, "zero-length IBL normal is rejected");

    environment.coefficients[0U].x =
        std::numeric_limits<float>::infinity();
    bool rejected_coefficient = false;
    try {
        (void)evaluate_diffuse_ibl(material, {0.0F, 1.0F, 0.0F}, environment);
    } catch (const std::invalid_argument&) {
        rejected_coefficient = true;
    }
    expect(rejected_coefficient, "non-finite SH coefficient is rejected");
}

} // namespace

int main() {
    test_uniform_environment_produces_direction_independent_irradiance();
    test_environment_coefficients_encode_directional_irradiance();
    test_metallic_and_occlusion_control_diffuse_ibl();
    test_invalid_normal_material_and_coefficients_are_rejected();

    std::cout << "All ShellShock IBL tests passed.\n";
    return EXIT_SUCCESS;
}
