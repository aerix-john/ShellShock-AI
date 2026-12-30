#include "shellshock/renderer/pbr.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {

using shellshock::geometry::Vec3;
using shellshock::renderer::PbrMaterial;
using shellshock::renderer::evaluate_ambient_approximation;
using shellshock::renderer::evaluate_direct_light;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool finite(const Vec3& value) {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

void test_direct_light_is_finite_and_positive() {
    const PbrMaterial material;
    const Vec3 result = evaluate_direct_light(
        material,
        {0.0F, 1.0F, 0.0F},
        {0.0F, 1.0F, 0.0F},
        {0.0F, 1.0F, 0.0F},
        {4.0F, 3.0F, 2.0F});

    expect(finite(result), "direct BRDF response is finite");
    expect(result.x > 0.0F && result.y > 0.0F && result.z > 0.0F,
           "front-facing surface receives positive light");
}

void test_back_facing_light_contributes_zero() {
    const Vec3 result = evaluate_direct_light(
        PbrMaterial{},
        {0.0F, 1.0F, 0.0F},
        {0.0F, 1.0F, 0.0F},
        {0.0F, -1.0F, 0.0F},
        {10.0F, 10.0F, 10.0F});
    expect(result == Vec3{}, "back-facing light contributes no direct energy");
}

void test_roughness_controls_specular_highlight() {
    PbrMaterial smooth;
    smooth.base_color = {0.8F, 0.2F, 0.1F};
    smooth.roughness = 0.2F;

    PbrMaterial rough = smooth;
    rough.roughness = 0.9F;

    const Vec3 smooth_result = evaluate_direct_light(
        smooth, {0.0F, 1.0F, 0.0F}, {0.0F, 1.0F, 0.0F},
        {0.0F, 1.0F, 0.0F}, {1.0F, 1.0F, 1.0F});
    const Vec3 rough_result = evaluate_direct_light(
        rough, {0.0F, 1.0F, 0.0F}, {0.0F, 1.0F, 0.0F},
        {0.0F, 1.0F, 0.0F}, {1.0F, 1.0F, 1.0F});

    expect(smooth_result.x > rough_result.x,
           "lower roughness produces a stronger aligned specular peak");
}

void test_metallic_material_suppresses_diffuse_response() {
    PbrMaterial dielectric;
    dielectric.base_color = {0.7F, 0.5F, 0.2F};
    dielectric.roughness = 0.5F;

    PbrMaterial metal = dielectric;
    metal.metallic = 1.0F;

    const Vec3 dielectric_result = evaluate_direct_light(
        dielectric, {0.0F, 1.0F, 0.0F}, {0.0F, 1.0F, 0.0F},
        {0.0F, 1.0F, 0.0F}, {1.0F, 1.0F, 1.0F});
    const Vec3 metal_result = evaluate_direct_light(
        metal, {0.0F, 1.0F, 0.0F}, {0.0F, 1.0F, 0.0F},
        {0.0F, 1.0F, 0.0F}, {1.0F, 1.0F, 1.0F});

    expect(dielectric_result.y > 0.0F && finite(metal_result),
           "metallic and dielectric response remain physically bounded");
    expect(std::fabs(dielectric_result.x - metal_result.x) > 1.0e-3F,
           "metallic workflow changes diffuse/specular energy split");
}

void test_ambient_occlusion_scales_ambient_approximation() {
    PbrMaterial open_surface;
    open_surface.base_color = {0.5F, 0.5F, 0.5F};
    open_surface.ambient_occlusion = 1.0F;

    PbrMaterial occluded = open_surface;
    occluded.ambient_occlusion = 0.25F;

    const Vec3 open_result =
        evaluate_ambient_approximation(open_surface, {2.0F, 2.0F, 2.0F});
    const Vec3 occluded_result =
        evaluate_ambient_approximation(occluded, {2.0F, 2.0F, 2.0F});

    expect(open_result.x > occluded_result.x,
           "ambient occlusion reduces approximate ambient contribution");
}

void test_invalid_material_and_directions_are_rejected() {
    PbrMaterial invalid;
    invalid.roughness = 1.5F;
    bool rejected_material = false;
    try {
        (void)evaluate_ambient_approximation(invalid, {1.0F, 1.0F, 1.0F});
    } catch (const std::invalid_argument&) {
        rejected_material = true;
    }
    expect(rejected_material, "roughness outside normalized range is rejected");

    bool rejected_direction = false;
    try {
        (void)evaluate_direct_light(
            PbrMaterial{}, {}, {0.0F, 1.0F, 0.0F},
            {0.0F, 1.0F, 0.0F}, {1.0F, 1.0F, 1.0F});
    } catch (const std::domain_error&) {
        rejected_direction = true;
    }
    expect(rejected_direction, "zero-length normal is rejected");
}

} // namespace

int main() {
    test_direct_light_is_finite_and_positive();
    test_back_facing_light_contributes_zero();
    test_roughness_controls_specular_highlight();
    test_metallic_material_suppresses_diffuse_response();
    test_ambient_occlusion_scales_ambient_approximation();
    test_invalid_material_and_directions_are_rejected();

    std::cout << "All ShellShock renderer tests passed.\n";
    return EXIT_SUCCESS;
}
