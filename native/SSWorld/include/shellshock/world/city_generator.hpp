#pragma once

#include "shellshock/geometry/vec3.hpp"
#include "shellshock/world/road_network.hpp"
#include "shellshock/world/world.hpp"

#include <cstdint>
#include <vector>

namespace shellshock::world {

enum class BuildingUse : std::uint8_t {
    Residential,
    Commercial,
    Industrial,
    Civic
};

enum class StreetPropKind : std::uint8_t {
    StreetLamp,
    Tree,
    Bench,
    TrashBin,
    BusStop
};

struct CityDistrictConfig final {
    WorldCell cell{};
    geometry::Vec3 origin{};
    std::uint64_t seed{1U};
    std::uint32_t blocks_x{4U};
    std::uint32_t blocks_z{4U};
    float block_width{110.0F};
    float block_depth{110.0F};
    float road_width{18.0F};
    float sidewalk_width{4.0F};
    float building_setback{5.0F};
    float floor_height{3.4F};
    std::uint32_t minimum_floors{2U};
    std::uint32_t maximum_floors{16U};
    float road_speed_limit_mps{13.9F};
    float street_prop_spacing{28.0F};
};

struct CityBuilding final {
    std::uint32_t local_id{0U};
    std::uint32_t block_x{0U};
    std::uint32_t block_z{0U};
    BuildingUse use{BuildingUse::Residential};
    geometry::Vec3 center{};
    geometry::Vec3 footprint{};
    geometry::Vec3 entrance{};
    float height{0.0F};
    std::uint32_t floors{1U};
    std::uint64_t facade_seed{0U};
};

struct CityStreetProp final {
    std::uint32_t local_id{0U};
    StreetPropKind kind{StreetPropKind::StreetLamp};
    geometry::Vec3 position{};
    float yaw_radians{0.0F};
    float scale{1.0F};
    std::uint64_t variation_seed{0U};
};

struct CityIntersection final {
    std::uint32_t grid_x{0U};
    std::uint32_t grid_z{0U};
    RoadNodeId road_node{0U};
    TrafficSignalId east_west_signal{0U};
    TrafficSignalId north_south_signal{0U};
    geometry::Vec3 position{};
};

struct CityDistrict final {
    CityDistrictConfig config{};
    std::vector<CityBuilding> buildings;
    std::vector<CityStreetProp> street_props;
    std::vector<CityIntersection> intersections;
    RoadNetwork roads;
    TrafficSignalNetwork traffic_signals;

    [[nodiscard]] RoadNodeId intersection_node(
        std::uint32_t grid_x,
        std::uint32_t grid_z) const;
};

class CityDistrictGenerator final {
public:
    // Generates the same district for the same config on every supported
    // platform. All output coordinates are in world metres.
    [[nodiscard]] static CityDistrict generate(
        const CityDistrictConfig& config);
};

} // namespace shellshock::world
