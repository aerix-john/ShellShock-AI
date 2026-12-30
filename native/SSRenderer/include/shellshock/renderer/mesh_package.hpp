#pragma once

#include "shellshock/renderer/mesh.hpp"

#include <cstddef>
#include <filesystem>

namespace shellshock::renderer {

class MeshPackage final {
public:
    static constexpr unsigned int format_version = 1U;
    static constexpr std::size_t maximum_vertex_count = 5'000'000U;
    static constexpr std::size_t maximum_index_count = 30'000'000U;

    // Loads the compact SSMESH01 format emitted by the vehicle asset importer.
    [[nodiscard]] static MeshData load(
        const std::filesystem::path& path,
        std::size_t maximum_file_bytes = 512U * 1024U * 1024U);
};

} // namespace shellshock::renderer
