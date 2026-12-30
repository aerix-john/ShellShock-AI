#pragma once

#include "shellshock/geometry/vec2.hpp"
#include "shellshock/geometry/vec3.hpp"

#include <cstdint>
#include <vector>

namespace shellshock::renderer {

struct MeshVertex final {
    geometry::Vec3 position{};
    geometry::Vec3 normal{0.0F, 1.0F, 0.0F};
    geometry::Vec3 tangent{1.0F, 0.0F, 0.0F};
    geometry::Vec2 texcoord{};
    float tangent_handedness{1.0F};
};

struct MeshBounds final {
    geometry::Vec3 minimum{};
    geometry::Vec3 maximum{};
    geometry::Vec3 center{};
    geometry::Vec3 half_extents{};
    float bounding_radius{0.0F};
};

struct MeshData final {
    std::vector<MeshVertex> vertices;
    std::vector<std::uint32_t> indices;
    MeshBounds bounds;
};

// Creates indexed, seam-duplicated UV sphere geometry with smooth normals.
[[nodiscard]] MeshData make_uv_sphere(
    float radius,
    std::uint32_t ring_count,
    std::uint32_t segment_count);

// Creates a box with four independent vertices per face for hard face normals.
[[nodiscard]] MeshData make_box_mesh(const geometry::Vec3& half_extents);

} // namespace shellshock::renderer
