#include "shellshock/world/city_district_baker.hpp"

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <system_error>

namespace shellshock::world {
namespace {

[[nodiscard]] const char* use_name(BuildingUse use) {
    switch (use) {
    case BuildingUse::Residential: return "residential";
    case BuildingUse::Commercial: return "commercial";
    case BuildingUse::Industrial: return "industrial";
    case BuildingUse::Civic: return "civic";
    }
    throw std::invalid_argument("Unknown building use");
}

[[nodiscard]] const char* prop_name(StreetPropKind kind) {
    switch (kind) {
    case StreetPropKind::StreetLamp: return "street_lamp";
    case StreetPropKind::Tree: return "tree";
    case StreetPropKind::Bench: return "bench";
    case StreetPropKind::TrashBin: return "trash_bin";
    case StreetPropKind::BusStop: return "bus_stop";
    }
    throw std::invalid_argument("Unknown street prop kind");
}

void vec3(std::ostringstream& out, const geometry::Vec3& v) {
    out << '[' << v.x << ',' << v.y << ',' << v.z << ']';
}

void write_atomic(
    const std::filesystem::path& destination,
    const std::string& content) {
    const auto temporary = destination.string() + ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) {
            throw std::runtime_error("Could not open city asset: " + temporary);
        }
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        out.flush();
        if (!out) {
            out.close();
            std::error_code cleanup;
            std::filesystem::remove(temporary, cleanup);
            throw std::runtime_error("Could not write city asset: " + destination.string());
        }
    }
    std::error_code error;
    std::filesystem::rename(temporary, destination, error);
    if (error) {
        std::error_code ignored;
        std::filesystem::remove(destination, ignored);
        error.clear();
        std::filesystem::rename(temporary, destination, error);
    }
    if (error) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw std::runtime_error("Could not replace city asset: " + destination.string());
    }
}

[[nodiscard]] std::string district_json(const CityDistrict& district) {
    const auto& c = district.config;
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(9)
        << "{\n  \"format\": \"ShellShockCityDistrict\",\n"
        << "  \"format_version\": 1,\n"
        << "  \"cell\": {\"x\": " << c.cell.x << ", \"z\": " << c.cell.z << "},\n"
        << "  \"seed\": " << c.seed << ",\n"
        << "  \"origin\": ";
    vec3(out, c.origin);
    out << ",\n  \"blocks\": {\"x\": " << c.blocks_x
        << ", \"z\": " << c.blocks_z << "},\n"
        << "  \"building_count\": " << district.buildings.size() << ",\n"
        << "  \"street_prop_count\": " << district.street_props.size() << ",\n"
        << "  \"intersection_count\": " << district.intersections.size() << "\n}\n";
    return out.str();
}

[[nodiscard]] std::string buildings_json(const CityDistrict& district) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(9) << "{\n  \"buildings\": [";
    for (std::size_t i = 0U; i < district.buildings.size(); ++i) {
        const auto& b = district.buildings[i];
        out << (i == 0U ? "\n" : ",\n")
            << "    {\"id\": " << b.local_id
            << ", \"block\": [" << b.block_x << ',' << b.block_z << ']'
            << ", \"use\": \"" << use_name(b.use) << "\", \"center\": ";
        vec3(out, b.center);
        out << ", \"footprint\": ";
        vec3(out, b.footprint);
        out << ", \"entrance\": ";
        vec3(out, b.entrance);
        out << ", \"height\": " << b.height
            << ", \"floors\": " << b.floors
            << ", \"facade_seed\": " << b.facade_seed << '}';
    }
    if (!district.buildings.empty()) out << '\n';
    out << "  ]\n}\n";
    return out.str();
}

[[nodiscard]] std::string street_props_json(const CityDistrict& district) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(9) << "{\n  \"street_props\": [";
    for (std::size_t i = 0U; i < district.street_props.size(); ++i) {
        const auto& p = district.street_props[i];
        out << (i == 0U ? "\n" : ",\n")
            << "    {\"id\": " << p.local_id
            << ", \"kind\": \"" << prop_name(p.kind) << "\", \"position\": ";
        vec3(out, p.position);
        out << ", \"yaw\": " << p.yaw_radians
            << ", \"scale\": " << p.scale
            << ", \"variation_seed\": " << p.variation_seed << '}';
    }
    if (!district.street_props.empty()) out << '\n';
    out << "  ]\n}\n";
    return out.str();
}

[[nodiscard]] std::string roads_json(const CityDistrict& district) {
    const auto data = district.roads.export_data();
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(9) << "{\n  \"nodes\": [";
    for (std::size_t i = 0U; i < data.nodes.size(); ++i) {
        const auto& n = data.nodes[i];
        out << (i == 0U ? "\n" : ",\n")
            << "    {\"id\": " << n.id << ", \"position\": ";
        vec3(out, n.position);
        out << '}';
    }
    if (!data.nodes.empty()) out << '\n';
    out << "  ],\n  \"lanes\": [";
    for (std::size_t i = 0U; i < data.lanes.size(); ++i) {
        const auto& lane = data.lanes[i];
        out << (i == 0U ? "\n" : ",\n")
            << "    {\"id\": " << lane.id
            << ", \"from\": " << lane.from
            << ", \"to\": " << lane.to
            << ", \"length\": " << lane.length
            << ", \"speed_limit_mps\": " << lane.speed_limit_mps
            << ", \"traffic_signal_id\": " << lane.traffic_signal_id << '}';
    }
    if (!data.lanes.empty()) out << '\n';
    out << "  ]\n}\n";
    return out.str();
}

[[nodiscard]] std::string intersections_json(const CityDistrict& district) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(9)
        << "{\n  \"signal_cycle\": {\"green_seconds\": 18, \"amber_seconds\": 3, \"red_seconds\": 21},\n"
        << "  \"intersections\": [";
    for (std::size_t i = 0U; i < district.intersections.size(); ++i) {
        const auto& p = district.intersections[i];
        out << (i == 0U ? "\n" : ",\n")
            << "    {\"grid\": [" << p.grid_x << ',' << p.grid_z << ']'
            << ", \"node_id\": " << p.road_node
            << ", \"east_west_signal\": " << p.east_west_signal
            << ", \"north_south_signal\": " << p.north_south_signal
            << ", \"position\": ";
        vec3(out, p.position);
        out << '}';
    }
    if (!district.intersections.empty()) out << '\n';
    out << "  ]\n}\n";
    return out.str();
}

} // namespace

void CityDistrictBaker::write_assets(
    const CityDistrict& district,
    const std::filesystem::path& cell_directory) {
    if (cell_directory.empty()) {
        throw std::invalid_argument("City cell output directory cannot be empty");
    }
    std::error_code error;
    std::filesystem::create_directories(cell_directory, error);
    if (error) {
        throw std::runtime_error("Could not create city cell directory: " + error.message());
    }

    write_atomic(cell_directory / "district.json", district_json(district));
    write_atomic(cell_directory / "buildings.json", buildings_json(district));
    write_atomic(cell_directory / "street_props.json", street_props_json(district));
    write_atomic(cell_directory / "road_network.json", roads_json(district));
    write_atomic(cell_directory / "intersections.json", intersections_json(district));
}

} // namespace shellshock::world
