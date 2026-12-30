#include "shellshock/renderer/mesh_package.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace shellshock::renderer {
namespace {

constexpr std::array<unsigned char, 8U> magic{{
    'S', 'S', 'M', 'E', 'S', 'H', '0', '1'
}};
constexpr std::size_t header_size = 20U;
constexpr std::size_t vertex_size = 48U;

[[nodiscard]] std::uint32_t read_u32(
    const std::vector<unsigned char>& bytes,
    std::size_t& offset) {
    if (offset > bytes.size() || bytes.size() - offset < 4U) {
        throw std::runtime_error("SSMESH package is truncated");
    }
    std::uint32_t value = 0U;
    for (std::size_t byte = 0U; byte < 4U; ++byte) {
        value |= static_cast<std::uint32_t>(bytes[offset + byte]) << (byte * 8U);
    }
    offset += 4U;
    return value;
}

[[nodiscard]] float read_float(
    const std::vector<unsigned char>& bytes,
    std::size_t& offset) {
    return std::bit_cast<float>(read_u32(bytes, offset));
}

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

[[nodiscard]] MeshBounds calculate_bounds(
    const std::vector<MeshVertex>& vertices) {
    if (vertices.empty()) {
        throw std::runtime_error("SSMESH package contains no vertices");
    }

    const float infinity = std::numeric_limits<float>::infinity();
    MeshBounds bounds;
    bounds.minimum = {infinity, infinity, infinity};
    bounds.maximum = {-infinity, -infinity, -infinity};
    for (const auto& vertex : vertices) {
        bounds.minimum.x = std::min(bounds.minimum.x, vertex.position.x);
        bounds.minimum.y = std::min(bounds.minimum.y, vertex.position.y);
        bounds.minimum.z = std::min(bounds.minimum.z, vertex.position.z);
        bounds.maximum.x = std::max(bounds.maximum.x, vertex.position.x);
        bounds.maximum.y = std::max(bounds.maximum.y, vertex.position.y);
        bounds.maximum.z = std::max(bounds.maximum.z, vertex.position.z);
    }

    bounds.center = (bounds.minimum + bounds.maximum) * 0.5F;
    bounds.half_extents = (bounds.maximum - bounds.minimum) * 0.5F;
    for (const auto& vertex : vertices) {
        bounds.bounding_radius = std::max(
            bounds.bounding_radius,
            (vertex.position - bounds.center).length());
    }
    return bounds;
}

} // namespace

MeshData MeshPackage::load(
    const std::filesystem::path& path,
    std::size_t maximum_file_bytes) {
    if (path.empty() || maximum_file_bytes < header_size) {
        throw std::invalid_argument("SSMESH path or maximum size is invalid");
    }

    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) {
        throw std::runtime_error("Could not open SSMESH package");
    }

    const std::streamoff file_size = input.tellg();
    if (file_size < static_cast<std::streamoff>(header_size) ||
        static_cast<std::uint64_t>(file_size) >
            static_cast<std::uint64_t>(maximum_file_bytes) ||
        file_size > static_cast<std::streamoff>(
            std::numeric_limits<std::streamsize>::max())) {
        throw std::runtime_error("SSMESH file size is outside supported limits");
    }

    std::vector<unsigned char> bytes(static_cast<std::size_t>(file_size));
    input.seekg(0, std::ios::beg);
    input.read(
        reinterpret_cast<char*>(bytes.data()),
        static_cast<std::streamsize>(bytes.size()));
    if (!input) {
        throw std::runtime_error("Could not read complete SSMESH package");
    }

    if (!std::equal(magic.begin(), magic.end(), bytes.begin())) {
        throw std::runtime_error("SSMESH magic is invalid");
    }

    std::size_t offset = magic.size();
    const std::uint32_t version = read_u32(bytes, offset);
    const std::uint32_t vertex_count = read_u32(bytes, offset);
    const std::uint32_t index_count = read_u32(bytes, offset);
    if (version != format_version) {
        throw std::runtime_error("SSMESH version is not supported");
    }
    if (vertex_count == 0U ||
        vertex_count > maximum_vertex_count ||
        index_count == 0U ||
        index_count > maximum_index_count ||
        index_count % 3U != 0U) {
        throw std::runtime_error("SSMESH vertex or index counts are invalid");
    }

    const std::uint64_t expected_size =
        static_cast<std::uint64_t>(header_size) +
        static_cast<std::uint64_t>(vertex_count) *
            static_cast<std::uint64_t>(vertex_size) +
        static_cast<std::uint64_t>(index_count) * 4U;
    if (expected_size != static_cast<std::uint64_t>(bytes.size())) {
        throw std::runtime_error("SSMESH declared counts do not match file size");
    }

    MeshData mesh;
    mesh.vertices.reserve(vertex_count);
    mesh.indices.reserve(index_count);

    for (std::uint32_t index = 0U; index < vertex_count; ++index) {
        MeshVertex vertex;
        vertex.position = {
            read_float(bytes, offset),
            read_float(bytes, offset),
            read_float(bytes, offset)
        };
        vertex.normal = {
            read_float(bytes, offset),
            read_float(bytes, offset),
            read_float(bytes, offset)
        };
        vertex.tangent = {
            read_float(bytes, offset),
            read_float(bytes, offset),
            read_float(bytes, offset)
        };
        vertex.texcoord = {
            read_float(bytes, offset),
            read_float(bytes, offset)
        };
        vertex.tangent_handedness = read_float(bytes, offset);

        if (!finite(vertex.position) ||
            !finite(vertex.normal) ||
            !finite(vertex.tangent) ||
            !std::isfinite(vertex.texcoord.x) ||
            !std::isfinite(vertex.texcoord.y) ||
            !std::isfinite(vertex.tangent_handedness) ||
            vertex.normal.length() <= 1.0e-6F ||
            vertex.tangent.length() <= 1.0e-6F ||
            std::fabs(vertex.tangent_handedness) < 0.5F) {
            throw std::runtime_error("SSMESH contains invalid vertex attributes");
        }
        mesh.vertices.push_back(vertex);
    }

    for (std::uint32_t index = 0U; index < index_count; ++index) {
        const std::uint32_t value = read_u32(bytes, offset);
        if (value >= vertex_count) {
            throw std::runtime_error("SSMESH index references a missing vertex");
        }
        mesh.indices.push_back(value);
    }

    mesh.bounds = calculate_bounds(mesh.vertices);
    return mesh;
}

} // namespace shellshock::renderer
