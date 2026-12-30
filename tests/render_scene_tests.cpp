#include "shellshock/renderer/camera.hpp"
#include "shellshock/renderer/mesh.hpp"
#include "shellshock/renderer/scene.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace {

using shellshock::geometry::Mat4;
using shellshock::geometry::Vec3;
using shellshock::renderer::PerspectiveCamera;
using shellshock::renderer::RenderInstanceDesc;
using shellshock::renderer::RenderScene;
using shellshock::renderer::make_box_mesh;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float lhs, float rhs, float tolerance = 1.0e-4F) {
    return std::fabs(lhs - rhs) <= tolerance;
}

std::shared_ptr<const shellshock::renderer::MeshData> shared_box() {
    return std::make_shared<shellshock::renderer::MeshData>(
        make_box_mesh({0.5F, 0.5F, 0.5F}));
}

void test_scene_collects_visible_instances_and_culls_hidden_ones() {
    PerspectiveCamera camera;
    const auto frustum = camera.frustum();
    RenderScene scene;

    RenderInstanceDesc visible;
    visible.mesh = shared_box();
    visible.world_transform = Mat4::translation({0.0F, 0.0F, 0.0F});
    const auto visible_id = scene.add_instance(visible);

    RenderInstanceDesc hidden;
    hidden.mesh = shared_box();
    hidden.world_transform = Mat4::translation({100.0F, 0.0F, 0.0F});
    (void)scene.add_instance(hidden);

    const auto items = scene.collect_visible(frustum);
    expect(items.size() == 1U && items[0].id == visible_id,
           "scene submits visible mesh and culls off-screen mesh");
    expect(items[0].mesh != nullptr && near(items[0].world_bounds_radius, 0.8660254F),
           "visible item carries mesh reference and world-space bound");
}

void test_scene_applies_non_uniform_transform_to_bounds() {
    PerspectiveCamera camera;
    RenderScene scene;

    RenderInstanceDesc item;
    item.mesh = shared_box();
    item.world_transform =
        Mat4::translation({0.0F, 0.0F, 0.0F}) *
        Mat4::scale({2.0F, 3.0F, 4.0F});
    const auto id = scene.add_instance(item);

    const auto visible = scene.collect_visible(camera.frustum());
    expect(visible.size() == 1U && visible[0].id == id,
           "scaled mesh remains visible in the scene");
    expect(near(visible[0].world_bounds_radius, 0.8660254F * 4.0F),
           "world-space bounding sphere uses maximum basis scale");
}

void test_scene_remove_and_update_instance() {
    RenderScene scene;
    RenderInstanceDesc item;
    item.mesh = shared_box();
    const auto id = scene.add_instance(item);

    scene.set_transform(id, Mat4::translation({4.0F, 0.0F, 0.0F}));
    expect(scene.instance_count() == 1U, "instance count reports active instances");

    scene.remove_instance(id);
    expect(scene.instance_count() == 0U, "removing an instance updates active count");
    expect(scene.collect_visible(PerspectiveCamera{}.frustum()).empty(),
           "removed instances are not submitted");

    bool rejected = false;
    try {
        scene.set_transform(id, Mat4::identity());
    } catch (const std::out_of_range&) {
        rejected = true;
    }
    expect(rejected, "removed instance IDs cannot be reused accidentally");
}

void test_scene_rejects_invalid_instances() {
    RenderScene scene;
    bool rejected_mesh = false;
    try {
        RenderInstanceDesc item;
        (void)scene.add_instance(item);
    } catch (const std::invalid_argument&) {
        rejected_mesh = true;
    }
    expect(rejected_mesh, "null mesh is rejected");

    bool rejected_material = false;
    try {
        RenderInstanceDesc item;
        item.mesh = shared_box();
        item.material.roughness = 2.0F;
        (void)scene.add_instance(item);
    } catch (const std::invalid_argument&) {
        rejected_material = true;
    }
    expect(rejected_material, "invalid material is rejected");

    bool rejected_projective = false;
    try {
        RenderInstanceDesc item;
        item.mesh = shared_box();
        auto transform = Mat4::identity();
        transform(3U, 0U) = 1.0F;
        item.world_transform = transform;
        (void)scene.add_instance(item);
    } catch (const std::invalid_argument&) {
        rejected_projective = true;
    }
    expect(rejected_projective, "non-affine mesh transform is rejected");

    bool rejected_shear = false;
    try {
        RenderInstanceDesc item;
        item.mesh = shared_box();
        auto transform = Mat4::identity();
        transform(0U, 1U) = 0.5F;
        item.world_transform = transform;
        (void)scene.add_instance(item);
    } catch (const std::invalid_argument&) {
        rejected_shear = true;
    }
    expect(rejected_shear, "sheared transforms are rejected for safe sphere bounds");

    bool rejected_bad_index = false;
    try {
        auto malformed = std::make_shared<shellshock::renderer::MeshData>(
            make_box_mesh({0.5F, 0.5F, 0.5F}));
        malformed->indices[0U] = 999999U;
        RenderInstanceDesc item;
        item.mesh = malformed;
        (void)scene.add_instance(item);
    } catch (const std::invalid_argument&) {
        rejected_bad_index = true;
    }
    expect(rejected_bad_index, "out-of-range mesh indices are rejected");
}

} // namespace

int main() {
    test_scene_collects_visible_instances_and_culls_hidden_ones();
    test_scene_applies_non_uniform_transform_to_bounds();
    test_scene_remove_and_update_instance();
    test_scene_rejects_invalid_instances();

    std::cout << "All ShellShock render-scene tests passed.\n";
    return EXIT_SUCCESS;
}
