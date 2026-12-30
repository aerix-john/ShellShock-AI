#include "shellshock/renderer/mesh_package.hpp"
#include "shellshock/renderer/scene.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

using shellshock::renderer::MeshPackage;
using shellshock::renderer::RenderScene;
using shellshock::renderer::RenderInstanceDesc;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void append_u32(std::vector<unsigned char>& bytes, std::uint32_t value) {
    for (std::size_t index = 0U; index < 4U; ++index) {
        bytes.push_back(static_cast<unsigned char>(
            (value >> (index * 8U)) & 0xFFU));
    }
}

void append_float(std::vector<unsigned char>& bytes, float value) {
    append_u32(bytes, std::bit_cast<std::uint32_t>(value));
}

std::vector<unsigned char> make_mesh_package() {
    std::vector<unsigned char> bytes{
        'S', 'S', 'M', 'E', 'S', 'H', '0', '1'
    };
    append_u32(bytes, 1U);
    append_u32(bytes, 3U);
    append_u32(bytes, 3U);

    const std::array<std::array<float, 12U>, 3U> vertices{{
        {{-1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F,
          1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 1.0F}},
        {{ 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F,
          1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F}},
        {{ 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F,
          1.0F, 0.0F, 0.0F, 0.5F, 1.0F, 1.0F}}
    }};
    for (const auto& vertex : vertices) {
        for (const float value : vertex) {
            append_float(bytes, value);
        }
    }
    append_u32(bytes, 0U);
    append_u32(bytes, 1U);
    append_u32(bytes, 2U);
    return bytes;
}

void write_package(
    const std::filesystem::path& path,
    const std::vector<unsigned char>& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(
        reinterpret_cast<const char*>(bytes.data()),
        static_cast<std::streamsize>(bytes.size()));
}

void test_mesh_package_loads_geometry_and_bounds() {
    const auto path = std::filesystem::temp_directory_path() /
        "shellshock_vehicle_mesh_test.ssmesh";
    write_package(path, make_mesh_package());

    const auto mesh = MeshPackage::load(path);
    expect(mesh.vertices.size() == 3U && mesh.indices.size() == 3U,
           "mesh package restores vertex and index arrays");
    expect(mesh.bounds.minimum.x == -1.0F &&
               mesh.bounds.maximum.y == 1.0F,
           "mesh package calculates its local bounds");

    std::error_code error;
    std::filesystem::remove(path, error);
}

void test_loaded_vehicle_mesh_can_enter_cpu_render_scene() {
    const auto path = std::filesystem::temp_directory_path() /
        "shellshock_vehicle_scene_test.ssmesh";
    write_package(path, make_mesh_package());

    auto mesh = std::make_shared<shellshock::renderer::MeshData>(
        MeshPackage::load(path));
    RenderScene scene;
    RenderInstanceDesc instance;
    instance.mesh = std::move(mesh);
    const auto id = scene.add_instance(std::move(instance));
    expect(scene.instance_count() == 1U,
           "imported vehicle mesh can be registered as a render-scene instance");
    scene.remove_instance(id);
    expect(scene.instance_count() == 0U,
           "vehicle render instance can be removed");

    std::error_code error;
    std::filesystem::remove(path, error);
}

void test_mesh_package_rejects_corrupt_magic_and_indices() {
    const auto path = std::filesystem::temp_directory_path() /
        "shellshock_vehicle_mesh_corrupt_test.ssmesh";
    auto bytes = make_mesh_package();
    bytes[0U] = static_cast<unsigned char>('X');
    write_package(path, bytes);

    bool rejected_magic = false;
    try {
        (void)MeshPackage::load(path);
    } catch (const std::runtime_error&) {
        rejected_magic = true;
    }
    expect(rejected_magic, "corrupt mesh magic is rejected");

    bytes = make_mesh_package();
    bytes.back() = 99U;
    write_package(path, bytes);
    bool rejected_size_or_index = false;
    try {
        (void)MeshPackage::load(path);
    } catch (const std::runtime_error&) {
        rejected_size_or_index = true;
    }
    expect(rejected_size_or_index, "corrupt mesh indices are rejected");

    std::error_code error;
    std::filesystem::remove(path, error);
}

} // namespace

int main() {
    test_mesh_package_loads_geometry_and_bounds();
    test_loaded_vehicle_mesh_can_enter_cpu_render_scene();
    test_mesh_package_rejects_corrupt_magic_and_indices();
    std::cout << "All ShellShock vehicle mesh-loader tests passed.\n";
    return EXIT_SUCCESS;
}
