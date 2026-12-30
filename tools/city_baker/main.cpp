#include "shellshock/world/city_district_baker.hpp"

#include <charconv>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace {

template <typename Integer>
Integer parse_integer(std::string_view text, std::string_view option) {
    Integer value{};
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size()) {
        throw std::invalid_argument("Invalid value for " + std::string(option));
    }
    return value;
}

void usage() {
    std::cout
        << "ShellShock City Baker\n"
        << "Usage: shellshock_city_baker --output DIR [options]\n"
        << "  --cell-x INT    World cell X (default 0)\n"
        << "  --cell-z INT    World cell Z (default 0)\n"
        << "  --seed UINT64   Deterministic seed (default 1)\n"
        << "  --blocks-x UINT Blocks on X axis (default 2)\n"
        << "  --blocks-z UINT Blocks on Z axis (default 2)\n";
}

} // namespace

int main(int argc, char** argv) {
    try {
        std::filesystem::path output_root;
        shellshock::world::CityDistrictConfig config;
        config.blocks_x = 2U;
        config.blocks_z = 2U;
        config.block_width = 85.0F;
        config.block_depth = 85.0F;
        config.road_width = 16.0F;
        config.sidewalk_width = 3.0F;
        config.building_setback = 4.0F;

        for (int index = 1; index < argc; ++index) {
            const std::string_view option{argv[index]};
            if (option == "--help" || option == "-h") {
                usage();
                return 0;
            }
            if (index + 1 >= argc) {
                throw std::invalid_argument("Missing value for " + std::string(option));
            }
            const std::string_view value{argv[++index]};
            if (option == "--output") {
                output_root = std::filesystem::path(std::string(value));
            } else if (option == "--cell-x") {
                config.cell.x = parse_integer<std::int32_t>(value, option);
            } else if (option == "--cell-z") {
                config.cell.z = parse_integer<std::int32_t>(value, option);
            } else if (option == "--seed") {
                config.seed = parse_integer<std::uint64_t>(value, option);
            } else if (option == "--blocks-x") {
                config.blocks_x = parse_integer<std::uint32_t>(value, option);
            } else if (option == "--blocks-z") {
                config.blocks_z = parse_integer<std::uint32_t>(value, option);
            } else {
                throw std::invalid_argument("Unknown option: " + std::string(option));
            }
        }

        if (output_root.empty()) {
            usage();
            throw std::invalid_argument("--output is required");
        }

        constexpr float cell_size = 256.0F;
        config.origin = {
            static_cast<float>(config.cell.x) * cell_size,
            0.0F,
            static_cast<float>(config.cell.z) * cell_size
        };

        const auto district =
            shellshock::world::CityDistrictGenerator::generate(config);
        const auto directory = output_root /
            (std::to_string(config.cell.x) + "_" + std::to_string(config.cell.z));
        shellshock::world::CityDistrictBaker::write_assets(district, directory);

        std::cout
            << "Baked " << config.cell.x << ',' << config.cell.z
            << ": " << district.buildings.size() << " buildings, "
            << district.street_props.size() << " street props, "
            << district.intersections.size() << " intersections.\n"
            << "Output: " << directory.string() << '\n'
            << "Pack with: python tools/asset_pipeline/pack_world.py --source "
            << output_root.string()
            << " --output build/world --world-id shellshock-city\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "city bake failed: " << error.what() << '\n';
        return 2;
    }
}
