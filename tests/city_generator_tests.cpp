#include "shellshock/world/city_generator.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {

using shellshock::world::CityDistrictConfig;
using shellshock::world::CityDistrictGenerator;
using shellshock::world::BuildingUse;
using shellshock::world::StreetPropKind;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float lhs, float rhs, float tolerance = 1.0e-5F) {
    return std::fabs(lhs - rhs) <= tolerance;
}

CityDistrictConfig standard_config() {
    CityDistrictConfig config;
    config.cell = {12, -4};
    config.origin = {1000.0F, 0.0F, -500.0F};
    config.seed = 0xC17A2026ULL;
    config.blocks_x = 3U;
    config.blocks_z = 2U;
    config.block_width = 100.0F;
    config.block_depth = 90.0F;
    config.road_width = 16.0F;
    config.sidewalk_width = 3.0F;
    config.building_setback = 4.0F;
    config.minimum_floors = 1U;
    config.maximum_floors = 18U;
    config.street_prop_spacing = 25.0F;
    return config;
}

void test_generator_creates_building_parcels_and_street_props() {
    const auto district = CityDistrictGenerator::generate(standard_config());

    expect(district.buildings.size() == 24U,
           "generator creates four building lots for every city block");
    expect(!district.street_props.empty(),
           "generator populates streets with furniture and vegetation");
    expect(district.intersections.size() == 12U,
           "generator creates a road intersection at each grid corner");

    for (const auto& building : district.buildings) {
        expect(building.local_id > 0U &&
                   building.floors >= 1U &&
                   building.height > 0.0F &&
                   near(building.height,
                        static_cast<float>(building.floors) * district.config.floor_height),
               "building descriptor contains consistent floor and height data");
        expect(building.footprint.x > 0.0F &&
                   building.footprint.z > 0.0F &&
                   building.footprint.y == building.height,
               "building footprint dimensions are positive and use its generated height");
        expect(building.use == BuildingUse::Residential ||
                   building.use == BuildingUse::Commercial ||
                   building.use == BuildingUse::Industrial ||
                   building.use == BuildingUse::Civic,
               "building use is a supported city zoning category");
    }

    for (const auto& prop : district.street_props) {
        expect(prop.local_id > 0U &&
                   prop.scale >= 0.88F &&
                   prop.scale <= 1.12F,
               "street prop contains a stable ID and bounded variation scale");
        expect(prop.kind == StreetPropKind::StreetLamp ||
                   prop.kind == StreetPropKind::Tree ||
                   prop.kind == StreetPropKind::Bench ||
                   prop.kind == StreetPropKind::TrashBin ||
                   prop.kind == StreetPropKind::BusStop,
               "street prop uses a supported street asset type");
    }
}

void test_generator_is_deterministic_for_seed_and_cell() {
    const auto config = standard_config();
    const auto first = CityDistrictGenerator::generate(config);
    const auto second = CityDistrictGenerator::generate(config);

    expect(first.buildings.size() == second.buildings.size() &&
               first.street_props.size() == second.street_props.size() &&
               first.intersections.size() == second.intersections.size(),
           "same seed yields the same generated city content counts");

    for (std::size_t index = 0U; index < first.buildings.size(); ++index) {
        const auto& a = first.buildings[index];
        const auto& b = second.buildings[index];
        expect(a.local_id == b.local_id &&
                   a.use == b.use &&
                   a.floors == b.floors &&
                   a.facade_seed == b.facade_seed &&
                   near(a.center.x, b.center.x) &&
                   near(a.center.z, b.center.z) &&
                   near(a.footprint.x, b.footprint.x) &&
                   near(a.footprint.z, b.footprint.z),
               "same seed reproduces building placement and facade data");
    }

    for (std::size_t index = 0U; index < first.street_props.size(); ++index) {
        const auto& a = first.street_props[index];
        const auto& b = second.street_props[index];
        expect(a.kind == b.kind &&
                   a.variation_seed == b.variation_seed &&
                   near(a.position.x, b.position.x) &&
                   near(a.position.z, b.position.z),
               "same seed reproduces street furniture placement");
    }
}

void test_generated_roads_are_connected_and_signalized() {
    const auto district = CityDistrictGenerator::generate(standard_config());
    const auto start = district.intersection_node(0U, 0U);
    const auto destination = district.intersection_node(
        district.config.blocks_x,
        district.config.blocks_z);
    const auto route = district.roads.find_route(start, destination);

    expect(route.size() == 6U,
           "generated grid road graph connects opposite district corners");
    expect(district.roads.stats().directed_lane_count == 34U,
           "each generated street segment has two directed lanes");
    expect(district.traffic_signals.signal_count() ==
               district.intersections.size() * 2U,
           "each intersection has east-west and north-south signal groups");

    bool route_has_signal = false;
    for (const auto& node : route) {
        route_has_signal = route_has_signal || node.traffic_signal_id != 0U;
    }
    expect(route_has_signal,
           "road route carries traffic-signal references for junction approaches");
}

void test_generator_separates_districts_and_rejects_invalid_settings() {
    auto first_config = standard_config();
    auto second_config = first_config;
    second_config.cell.x += 1;
    const auto first = CityDistrictGenerator::generate(first_config);
    const auto second = CityDistrictGenerator::generate(second_config);

    expect(first.buildings.front().facade_seed !=
               second.buildings.front().facade_seed,
           "neighboring world cells receive distinct deterministic content");

    auto invalid = standard_config();
    invalid.road_width = 500.0F;
    bool rejected_geometry = false;
    try {
        (void)CityDistrictGenerator::generate(invalid);
    } catch (const std::invalid_argument&) {
        rejected_geometry = true;
    }
    expect(rejected_geometry, "block dimensions that cannot fit roads are rejected");

    invalid = standard_config();
    invalid.blocks_x = 0U;
    bool rejected_count = false;
    try {
        (void)CityDistrictGenerator::generate(invalid);
    } catch (const std::invalid_argument&) {
        rejected_count = true;
    }
    expect(rejected_count, "zero block count is rejected");
}

} // namespace

int main() {
    test_generator_creates_building_parcels_and_street_props();
    test_generator_is_deterministic_for_seed_and_cell();
    test_generated_roads_are_connected_and_signalized();
    test_generator_separates_districts_and_rejects_invalid_settings();

    std::cout << "All ShellShock procedural-city tests passed.\n";
    return EXIT_SUCCESS;
}
