#include "shellshock/world/city_district_baker.hpp"

#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

using shellshock::world::CityDistrictBaker;
using shellshock::world::CityDistrictConfig;
using shellshock::world::CityDistrictGenerator;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

std::string read_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("test could not open baked city asset");
    }
    return {
        std::istreambuf_iterator<char>{input},
        std::istreambuf_iterator<char>{}
    };
}

CityDistrictConfig test_config() {
    CityDistrictConfig config;
    config.cell = {2, -1};
    config.seed = 99U;
    config.blocks_x = 2U;
    config.blocks_z = 2U;
    config.block_width = 85.0F;
    config.block_depth = 85.0F;
    config.road_width = 16.0F;
    config.sidewalk_width = 3.0F;
    config.building_setback = 4.0F;
    return config;
}

void test_baker_writes_all_city_cell_descriptors() {
    const auto district = CityDistrictGenerator::generate(test_config());
    const auto directory = std::filesystem::temp_directory_path() /
        "shellshock_city_baker_test" / "2_-1";
    std::error_code error;
    std::filesystem::remove_all(directory.parent_path(), error);

    CityDistrictBaker::write_assets(district, directory);
    const std::array<std::string_view, 5U> files{{
        "district.json", "buildings.json", "street_props.json",
        "road_network.json", "intersections.json"
    }};
    for (const auto file : files) {
        expect(std::filesystem::is_regular_file(directory / file),
               "city baker writes all descriptor files");
    }

    const auto district_json = read_file(directory / "district.json");
    const auto buildings_json = read_file(directory / "buildings.json");
    const auto roads_json = read_file(directory / "road_network.json");
    expect(district_json.find("\"ShellShockCityDistrict\"") != std::string::npos,
           "district descriptor includes its format marker");
    expect(buildings_json.find("\"facade_seed\"") != std::string::npos,
           "building descriptor preserves facade variation seeds");
    expect(roads_json.find("\"traffic_signal_id\"") != std::string::npos,
           "road descriptor preserves signal references");
    std::filesystem::remove_all(directory.parent_path(), error);
}

void test_baker_output_is_byte_deterministic() {
    const auto district = CityDistrictGenerator::generate(test_config());
    const auto root = std::filesystem::temp_directory_path() /
        "shellshock_city_baker_deterministic";
    const auto first = root / "first";
    const auto second = root / "second";
    std::error_code error;
    std::filesystem::remove_all(root, error);

    CityDistrictBaker::write_assets(district, first);
    CityDistrictBaker::write_assets(district, second);
    for (const auto file : {
            "district.json", "buildings.json", "street_props.json",
            "road_network.json", "intersections.json"}) {
        expect(read_file(first / file) == read_file(second / file),
               "same district produces byte-identical assets");
    }
    std::filesystem::remove_all(root, error);
}

} // namespace

int main() {
    test_baker_writes_all_city_cell_descriptors();
    test_baker_output_is_byte_deterministic();
    std::cout << "All ShellShock city-baker tests passed.\n";
    return EXIT_SUCCESS;
}
