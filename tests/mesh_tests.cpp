#include "shellshock/renderer/mesh.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {

using shellshock::geometry::Vec3;
using shellshock::renderer::MeshData;
using shellshock::renderer::make_box_mesh;
using shellshock::renderer::make_uv_sphere;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float lhs, float rhs, float tolerance = 1.0e-4F) {
    return std::fabs(lhs - rhs) <= tolerance;
}

bool finite(const Vec3& value) {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

void validate_mesh_indices(const MeshData& mesh) {
    expect(!mesh.vertices.empty(), "mesh has vertices");
    expect(!mesh.indices.empty() && mesh.indices.size() % 3U == 0U,
           "mesh indices form triangles");
    for (const std::uint32_t index : mesh.indices) {
        expect(static_cast<std::size_t>(index) < mesh.vertices.size(),
               "mesh index is inside the vertex buffer");
    }
    for (const auto& vertex : mesh.vertices) {
        expect(finite(vertex.position) && finite(vertex.normal) && finite(vertex.tangent),
               "mesh vertex attributes are finite");
        expect(near(vertex.normal.length(), 1.0F),
               "mesh normal is normalized");
        expect(near(vertex.normal.dot(vertex.tangent), 0.0F, 2.0e-3F),
               "mesh tangent is orthogonal to the normal");
        expect(vertex.texcoord.x >= 0.0F && vertex.texcoord.x <= 1.0F &&
                   vertex.texcoord.y >= 0.0F && vertex.texcoord.y <= 1.0F,
               "mesh texture coordinates are normalized");
    }
}

void test_uv_sphere_generation_and_bounds() {
    const MeshData sphere = make_uv_sphere(2.0F, 8U, 16U);
    validate_mesh_indices(sphere);

    expect(sphere.vertices.size() == 9U * 17U,
           "UV sphere has predictable seam-duplicated vertex count");
    expect(sphere.indices.size() == 8U * 16U * 6U,
           "UV sphere generates two triangles per grid cell");
    expect(near(sphere.bounds.minimum.x, -2.0F, 1.0e-3F) &&
               near(sphere.bounds.maximum.y, 2.0F, 1.0e-3F),
           "UV sphere bounds match its radius");
    expect(near(sphere.bounds.bounding_radius, 2.0F, 1.0e-3F),
           "UV sphere bounding sphere matches its radius");
}

void test_box_generation_has_hard_face_normals() {
    const MeshData box = make_box_mesh({1.0F, 2.0F, 3.0F});
    validate_mesh_indices(box);

    expect(box.vertices.size() == 24U && box.indices.size() == 36U,
           "box uses four independent vertices per face");
    expect(near(box.bounds.minimum.x, -1.0F) &&
               near(box.bounds.maximum.y, 2.0F) &&
               near(box.bounds.maximum.z, 3.0F),
           "box bounds match supplied half extents");
    expect(near(box.bounds.half_extents.x, 1.0F) &&
               near(box.bounds.half_extents.y, 2.0F) &&
               near(box.bounds.half_extents.z, 3.0F),
           "box stores axis-aligned half extents");
}

void test_invalid_procedural_mesh_parameters_are_rejected() {
    bool rejected_sphere = false;
    try {
        (void)make_uv_sphere(1.0F, 1U, 16U);
    } catch (const std::invalid_argument&) {
        rejected_sphere = true;
    }
    expect(rejected_sphere, "sphere requires at least two rings");

    bool rejected_box = false;
    try {
        (void)make_box_mesh({1.0F, 0.0F, 1.0F});
    } catch (const std::invalid_argument&) {
        rejected_box = true;
    }
    expect(rejected_box, "box requires positive half extents");
}

} // namespace

int main() {
    test_uv_sphere_generation_and_bounds();
    test_box_generation_has_hard_face_normals();
    test_invalid_procedural_mesh_parameters_are_rejected();

    std::cout << "All ShellShock mesh tests passed.\n";
    return EXIT_SUCCESS;
}
