#pragma once

#include "shellshock/world/city_generator.hpp"

#include <filesystem>

namespace shellshock::world {

class CityDistrictBaker final {
public:
    static void write_assets(
        const CityDistrict& district,
        const std::filesystem::path& cell_directory);
};

} // namespace shellshock::world
