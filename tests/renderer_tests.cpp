#include "shellshock/renderer/pbr.hpp"
#include "shellshock/renderer/camera.hpp"
#include "shellshock/renderer/frustum.hpp"
#include "shellshock/geometry/mat4.hpp"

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

bool near(float lhs, float rhs, float tolerance = 1.0e-4F) {
    return std::fabs(lhs - rhs) <= tolerance;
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

void test_matrix_translation_scale_and_rotation() {
    using shellshock::geometry::Mat4;
    using shellshock::geometry::Quaternion;

    const Mat4 world =
        Mat4::translation({1.0F, 0.0F, 0.0F}) *
        Mat4::scale({2.0F, 2.0F, 2.0F});
    const Vec3 transformed = world.transform_point({1.0F, 1.0F, 1.0F});
    expect(near(transformed.x, 3.0F) &&
               near(transformed.y, 2.0F) &&
               near(transformed.z, 2.0F),
           "column-major transforms compose in expected order");

    const Mat4 rotation = Mat4::rotation(
        Quaternion::from_axis_angle({0.0F, 1.0F, 0.0F}, 1.57079632679F));
    const Vec3 rotated = rotation.transform_vector({1.0F, 0.0F, 0.0F});
    expect(near(rotated.x, 0.0F) && near(rotated.z, -1.0F),
           "quaternion rotation converts to a matrix correctly");
}

void test_perspective_depth_range_and_look_at() {
    using shellshock::geometry::Mat4;

    const Mat4 projection = Mat4::perspective(
        1.57079632679F, 1.0F, 1.0F, 10.0F);
    const Vec3 near_clip = projection.transform_point({0.0F, 0.0F, -1.0F});
    const Vec3 far_clip = projection.transform_point({0.0F, 0.0F, -10.0F});
    expect(near(near_clip.z, 0.0F) && near(far_clip.z, 1.0F),
           "right-handed perspective maps near/far to zero-to-one depth");

    const Mat4 view = Mat4::look_at(
        {0.0F, 0.0F, 5.0F},
        {0.0F, 0.0F, 0.0F},
        {0.0F, 1.0F, 0.0F});
    const Vec3 camera_origin = view.transform_point({0.0F, 0.0F, 5.0F});
    const Vec3 target_in_view = view.transform_point({0.0F, 0.0F, 0.0F});
    expect(near(camera_origin.length(), 0.0F) &&
               near(target_in_view.z, -5.0F),
           "look-at view maps camera to origin and target down negative Z");
}

void test_perspective_camera_updates_matrices() {
    using shellshock::renderer::PerspectiveCamera;

    PerspectiveCamera camera;
    camera.set_pose(
        {2.0F, 3.0F, 5.0F},
        {0.0F, 0.0F, 0.0F},
        {0.0F, 1.0F, 0.0F});
    camera.set_aspect_ratio(2.0F);

    expect(near(camera.settings().aspect_ratio, 2.0F),
           "camera updates aspect ratio");
    const auto expected = camera.projection_matrix() * camera.view_matrix();
    expect(camera.view_projection_matrix() == expected,
           "camera exposes projection multiplied by view");
}

void test_frustum_culls_spheres_and_aabbs() {
    using shellshock::renderer::PerspectiveCamera;

    const PerspectiveCamera camera;
    const auto frustum = camera.frustum();

    expect(frustum.contains_point({0.0F, 0.0F, 0.0F}),
           "camera frustum contains the look-at target");
    expect(!frustum.contains_point({0.0F, 0.0F, 10.0F}),
           "camera frustum rejects points behind the camera");
    expect(!frustum.contains_point({0.0F, 0.0F, -2000.0F}),
           "camera frustum rejects points beyond the far plane");

    expect(frustum.intersects_sphere({0.0F, 0.0F, 0.0F}, 1.0F),
           "frustum accepts visible sphere bounds");
    expect(!frustum.intersects_sphere({100.0F, 0.0F, 0.0F}, 0.5F),
           "frustum rejects distant off-screen sphere bounds");
    expect(frustum.intersects_aabb({0.0F, 0.0F, 0.0F}, {0.5F, 0.5F, 0.5F}),
           "frustum accepts visible AABB bounds");
    expect(!frustum.intersects_aabb({100.0F, 0.0F, 0.0F}, {0.5F, 0.5F, 0.5F}),
           "frustum rejects distant off-screen AABB bounds");
}

void test_frustum_rejects_invalid_bounds() {
    const shellshock::renderer::PerspectiveCamera camera;
    const auto frustum = camera.frustum();

    bool rejected_radius = false;
    try {
        (void)frustum.intersects_sphere({0.0F, 0.0F, 0.0F}, -1.0F);
    } catch (const std::invalid_argument&) {
        rejected_radius = true;
    }
    expect(rejected_radius, "negative sphere radius is rejected");

    bool rejected_extents = false;
    try {
        (void)frustum.intersects_aabb({0.0F, 0.0F, 0.0F}, {-1.0F, 1.0F, 1.0F});
    } catch (const std::invalid_argument&) {
        rejected_extents = true;
    }
    expect(rejected_extents, "negative AABB half extent is rejected");
}

void test_invalid_camera_matrices_are_rejected() {
    using shellshock::geometry::Mat4;
    using shellshock::renderer::CameraSettings;
    using shellshock::renderer::PerspectiveCamera;

    bool rejected_projection = false;
    try {
        (void)Mat4::perspective(1.0F, 1.0F, 10.0F, 1.0F);
    } catch (const std::invalid_argument&) {
        rejected_projection = true;
    }
    expect(rejected_projection, "invalid near/far ordering is rejected");

    bool rejected_view = false;
    try {
        CameraSettings settings;
        settings.target = settings.position;
        PerspectiveCamera camera{settings};
        (void)camera;
    } catch (const std::domain_error&) {
        rejected_view = true;
    }
    expect(rejected_view, "camera cannot look at its own position");
}


} // namespace

int main() {
    test_direct_light_is_finite_and_positive();
    test_back_facing_light_contributes_zero();
    test_roughness_controls_specular_highlight();
    test_metallic_material_suppresses_diffuse_response();
    test_ambient_occlusion_scales_ambient_approximation();
    test_invalid_material_and_directions_are_rejected();


    test_matrix_translation_scale_and_rotation();
    test_perspective_depth_range_and_look_at();
    test_perspective_camera_updates_matrices();
    test_invalid_camera_matrices_are_rejected();
    test_frustum_culls_spheres_and_aabbs();
    test_frustum_rejects_invalid_bounds();
    std::cout << "All ShellShock renderer tests passed.\n";
    return EXIT_SUCCESS;
}
