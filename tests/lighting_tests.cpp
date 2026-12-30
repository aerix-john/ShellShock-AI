#include "shellshock/renderer/light.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {

using shellshock::geometry::Vec3;
using shellshock::renderer::Light;
using shellshock::renderer::LightType;
using shellshock::renderer::PbrMaterial;
using shellshock::renderer::evaluate_light;
using shellshock::renderer::sample_light;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float lhs, float rhs, float tolerance = 1.0e-3F) {
    return std::fabs(lhs - rhs) <= tolerance;
}

void test_directional_light_has_constant_radiance() {
    Light light;
    light.type = LightType::Directional;
    light.direction = {0.0F, -2.0F, 0.0F};
    light.color = {0.5F, 1.0F, 0.25F};
    light.intensity = 4.0F;

    const auto near_sample = sample_light(light, {0.0F, 0.0F, 0.0F});
    const auto far_sample = sample_light(light, {100.0F, 50.0F, -30.0F});
    expect(near_sample.active && far_sample.active,
           "directional light is active at any finite position");
    expect(near_sample.direction_to_light == far_sample.direction_to_light &&
               near(near_sample.radiance.x, far_sample.radiance.x) &&
               near(near_sample.radiance.y, far_sample.radiance.y),
           "directional light radiance does not depend on distance");
    expect(near(near_sample.direction_to_light.y, 1.0F),
           "directional light direction is normalized toward the source");
}

void test_point_light_uses_inverse_square_falloff() {
    Light light;
    light.type = LightType::Point;
    light.position = {0.0F, 0.0F, 0.0F};
    light.range = 100.0F;
    light.intensity = 16.0F;

    const auto at_two = sample_light(light, {2.0F, 0.0F, 0.0F});
    const auto at_four = sample_light(light, {4.0F, 0.0F, 0.0F});
    expect(at_two.active && at_four.active,
           "point light affects positions inside its range");
    const float ratio = at_two.radiance.x / at_four.radiance.x;
    expect(ratio > 3.7F && ratio < 4.3F,
           "doubling point-light distance produces approximately quarter radiance");
}

void test_point_light_fades_to_zero_at_range() {
    Light light;
    light.type = LightType::Point;
    light.position = {};
    light.range = 10.0F;

    expect(sample_light(light, {9.0F, 0.0F, 0.0F}).active,
           "point light remains active just inside its range");
    expect(!sample_light(light, {10.0F, 0.0F, 0.0F}).active,
           "point light is inactive at and beyond its range");
}

void test_spotlight_has_soft_cone_edge() {
    Light light;
    light.type = LightType::Spot;
    light.position = {};
    light.direction = {0.0F, -1.0F, 0.0F};
    light.range = 20.0F;
    light.inner_cone_radians = 0.2F;
    light.outer_cone_radians = 0.8F;

    const auto on_axis = sample_light(light, {0.0F, -4.0F, 0.0F});
    const auto soft_edge = sample_light(light, {2.0F, -4.0F, 0.0F});
    const auto outside = sample_light(light, {8.0F, -2.0F, 0.0F});

    expect(on_axis.active && soft_edge.active,
           "spotlight illuminates its axis and penumbra");
    expect(on_axis.radiance.x > soft_edge.radiance.x,
           "spotlight penumbra is smoothly attenuated");
    expect(!outside.active,
           "spotlight rejects points outside its outer cone");
}

void test_evaluate_light_feeds_pbr_brdf() {
    Light light;
    light.type = LightType::Directional;
    light.direction = {0.0F, -1.0F, 0.0F};
    light.intensity = 2.0F;

    const Vec3 result = evaluate_light(
        PbrMaterial{},
        {0.0F, 1.0F, 0.0F},
        {0.0F, 1.0F, 0.0F},
        {},
        light);
    expect(result.x > 0.0F && result.y > 0.0F && result.z > 0.0F,
           "light sample produces a PBR surface response");
}

void test_invalid_light_settings_are_rejected() {
    Light invalid;
    invalid.type = LightType::Spot;
    invalid.inner_cone_radians = 0.8F;
    invalid.outer_cone_radians = 0.2F;

    bool rejected = false;
    try {
        (void)sample_light(invalid, {});
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    expect(rejected, "invalid spotlight cone angles are rejected");

    invalid = {};
    invalid.type = LightType::Directional;
    invalid.direction = {};
    bool rejected_direction = false;
    try {
        (void)sample_light(invalid, {});
    } catch (const std::invalid_argument&) {
        rejected_direction = true;
    }
    expect(rejected_direction, "zero directional-light vector is rejected");
}

} // namespace

int main() {
    test_directional_light_has_constant_radiance();
    test_point_light_uses_inverse_square_falloff();
    test_point_light_fades_to_zero_at_range();
    test_spotlight_has_soft_cone_edge();
    test_evaluate_light_feeds_pbr_brdf();
    test_invalid_light_settings_are_rejected();

    std::cout << "All ShellShock lighting tests passed.\n";
    return EXIT_SUCCESS;
}
