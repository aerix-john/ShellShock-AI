#include "shellshock/renderer/mesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>

namespace shellshock::renderer {
namespace {

constexpr float pi = 3.14159265358979323846F;

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

[[nodiscard]] std::size_t checked_vertex_count(
    std::uint32_t ring_count,
    std::uint32_t segment_count) {
    const std::uint64_t count =
        (static_cast<std::uint64_t>(ring_count) + 1U) *
        (static_cast<std::uint64_t>(segment_count) + 1U);
    if (count > static_cast<std::uint64_t>(std::numeric_limits<std::uint32_t>::max())) {
        throw std::length_error("Procedural sphere exceeds 32-bit vertex indexing");
    }
    return static_cast<std::size_t>(count);
}

[[nodiscard]] MeshBounds calculate_bounds(
    const std::vector<MeshVertex>& vertices) {
    if (vertices.empty()) {
        throw std::invalid_argument("Cannot calculate bounds for an empty mesh");
    }

    const float infinity = std::numeric_limits<float>::infinity();
    MeshBounds bounds;
    bounds.minimum = {infinity, infinity, infinity};
    bounds.maximum = {-infinity, -infinity, -infinity};

    for (const auto& vertex : vertices) {
        const auto& position = vertex.position;
        bounds.minimum.x = std::min(bounds.minimum.x, position.x);
        bounds.minimum.y = std::min(bounds.minimum.y, position.y);
        bounds.minimum.z = std::min(bounds.minimum.z, position.z);
        bounds.maximum.x = std::max(bounds.maximum.x, position.x);
        bounds.maximum.y = std::max(bounds.maximum.y, position.y);
        bounds.maximum.z = std::max(bounds.maximum.z, position.z);
    }

    bounds.center = (bounds.minimum + bounds.maximum) * 0.5F;
    bounds.half_extents = (bounds.maximum - bounds.minimum) * 0.5F;
    for (const auto& vertex : vertices) {
        const float distance =
            (vertex.position - bounds.center).length();
        bounds.bounding_radius = std::max(bounds.bounding_radius, distance);
    }
    return bounds;
}

} // namespace

MeshData make_uv_sphere(
    float radius,
    std::uint32_t ring_count,
    std::uint32_t segment_count) {
    if (!std::isfinite(radius) || radius <= 0.0F ||
        ring_count < 2U || segment_count < 3U) {
        throw std::invalid_argument("UV sphere requires positive radius, >=2 rings, and >=3 segments");
    }

    const std::size_t vertex_count =
        checked_vertex_count(ring_count, segment_count);
    const std::size_t ring_size = static_cast<std::size_t>(ring_count);
    const std::size_t segment_size = static_cast<std::size_t>(segment_count);
    const std::size_t maximum_size = std::numeric_limits<std::size_t>::max();
    if (ring_size > maximum_size / segment_size / 6U) {
        throw std::length_error("Procedural sphere exceeds addressable index count");
    }
    const std::size_t index_count = ring_size * segment_size * 6U;

    MeshData mesh;
    mesh.vertices.reserve(vertex_count);
    mesh.indices.reserve(index_count);

    const std::uint32_t row_width = segment_count + 1U;
    for (std::uint32_t ring = 0U; ring <= ring_count; ++ring) {
        const float v = static_cast<float>(ring) /
                        static_cast<float>(ring_count);
        const float theta = v * pi;
        const float sin_theta = std::sin(theta);
        const float cos_theta = std::cos(theta);

        for (std::uint32_t segment = 0U; segment <= segment_count; ++segment) {
            const float u = static_cast<float>(segment) /
                            static_cast<float>(segment_count);
            const float phi = u * 2.0F * pi;
            const float cos_phi = std::cos(phi);
            const float sin_phi = std::sin(phi);
            const geometry::Vec3 normal{
                sin_theta * cos_phi,
                cos_theta,
                sin_theta * sin_phi
            };
            const geometry::Vec3 tangent{
                -sin_phi,
                0.0F,
                cos_phi
            };

            mesh.vertices.push_back({
                normal * radius,
                normal,
                tangent,
                {u, 1.0F - v},
                1.0F
            });
        }
    }

    for (std::uint32_t ring = 0U; ring < ring_count; ++ring) {
        for (std::uint32_t segment = 0U; segment < segment_count; ++segment) {
            const std::uint32_t first = ring * row_width + segment;
            const std::uint32_t second = first + row_width;

            // Winding is outward-facing for a right-handed coordinate system.
            mesh.indices.insert(
                mesh.indices.end(),
                {first, first + 1U, second,
                 first + 1U, second + 1U, second});
        }
    }

    mesh.bounds = calculate_bounds(mesh.vertices);
    return mesh;
}

MeshData make_box_mesh(const geometry::Vec3& half_extents) {
    if (!finite(half_extents) ||
        half_extents.x <= 0.0F ||
        half_extents.y <= 0.0F ||
        half_extents.z <= 0.0F) {
        throw std::invalid_argument("Box half extents must be finite and positive");
    }

    struct Face final {
        geometry::Vec3 normal;
        geometry::Vec3 tangent;
        geometry::Vec3 bitangent;
        float tangent_extent;
        float bitangent_extent;
    };

    const std::array<Face, 6U> faces{{
        {{ 1.0F, 0.0F, 0.0F}, { 0.0F, 0.0F,-1.0F}, {0.0F,1.0F,0.0F}, half_extents.z, half_extents.y},
        {{-1.0F, 0.0F, 0.0F}, { 0.0F, 0.0F, 1.0F}, {0.0F,1.0F,0.0F}, half_extents.z, half_extents.y},
        {{ 0.0F, 1.0F, 0.0F}, { 1.0F, 0.0F, 0.0F}, {0.0F,0.0F,-1.0F}, half_extents.x, half_extents.z},
        {{ 0.0F,-1.0F, 0.0F}, { 1.0F, 0.0F, 0.0F}, {0.0F,0.0F, 1.0F}, half_extents.x, half_extents.z},
        {{ 0.0F, 0.0F, 1.0F}, { 1.0F, 0.0F, 0.0F}, {0.0F,1.0F,0.0F}, half_extents.x, half_extents.y},
        {{ 0.0F, 0.0F,-1.0F}, {-1.0F, 0.0F, 0.0F}, {0.0F,1.0F,0.0F}, half_extents.x, half_extents.y}
    }};

    MeshData mesh;
    mesh.vertices.reserve(24U);
    mesh.indices.reserve(36U);

    constexpr std::array<geometry::Vec2, 4U> uvs{{
        {0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}
    }};
    constexpr std::array<float, 4U> tangent_signs{{1.0F, 1.0F, 1.0F, 1.0F}};

    for (const auto& face : faces) {
        const geometry::Vec3 tangent = face.tangent * face.tangent_extent;
        const geometry::Vec3 bitangent = face.bitangent * face.bitangent_extent;
        const std::array<geometry::Vec3, 4U> corners{{
            face.normal * (face.normal.x != 0.0F ? half_extents.x :
                           (face.normal.y != 0.0F ? half_extents.y : half_extents.z))
                - tangent - bitangent,
            face.normal * (face.normal.x != 0.0F ? half_extents.x :
                           (face.normal.y != 0.0F ? half_extents.y : half_extents.z))
                + tangent - bitangent,
            face.normal * (face.normal.x != 0.0F ? half_extents.x :
                           (face.normal.y != 0.0F ? half_extents.y : half_extents.z))
                + tangent + bitangent,
            face.normal * (face.normal.x != 0.0F ? half_extents.x :
                           (face.normal.y != 0.0F ? half_extents.y : half_extents.z))
                - tangent + bitangent
        }};

        const auto base = static_cast<std::uint32_t>(mesh.vertices.size());
        for (std::size_t corner = 0U; corner < corners.size(); ++corner) {
            mesh.vertices.push_back({
                corners[corner],
                face.normal,
                face.tangent,
                uvs[corner],
                tangent_signs[corner]
            });
        }
        mesh.indices.insert(
            mesh.indices.end(),
            {base, base + 1U, base + 2U,
             base, base + 2U, base + 3U});
    }

    mesh.bounds = calculate_bounds(mesh.vertices);
    return mesh;
}

} // namespace shellshock::renderer
