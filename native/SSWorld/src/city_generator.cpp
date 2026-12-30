#include "shellshock/world/city_generator.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>

namespace shellshock::world {
namespace {

constexpr float pi = 3.14159265358979323846F;

class StableRandom final {
public:
    explicit StableRandom(std::uint64_t seed)
        : state_(seed) {}

    [[nodiscard]] std::uint64_t next() noexcept {
        state_ += 0x9E3779B97F4A7C15ULL;
        std::uint64_t value = state_;
        value = (value ^ (value >> 30U)) * 0xBF58476D1CE4E5B9ULL;
        value = (value ^ (value >> 27U)) * 0x94D049BB133111EBULL;
        return value ^ (value >> 31U);
    }

    [[nodiscard]] float unit() noexcept {
        constexpr double inverse_53 =
            1.0 / 9007199254740992.0;
        return static_cast<float>(
            static_cast<double>(next() >> 11U) * inverse_53);
    }

    [[nodiscard]] float range(float minimum, float maximum) noexcept {
        return minimum + (maximum - minimum) * unit();
    }

    [[nodiscard]] std::uint32_t range(
        std::uint32_t minimum,
        std::uint32_t maximum_inclusive) noexcept {
        const std::uint64_t span =
            static_cast<std::uint64_t>(maximum_inclusive) -
            static_cast<std::uint64_t>(minimum) + 1U;
        return minimum + static_cast<std::uint32_t>(next() % span);
    }

private:
    std::uint64_t state_;
};

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

void validate_config(const CityDistrictConfig& config) {
    constexpr std::uint32_t maximum_blocks_per_axis = 64U;
    if (!finite(config.origin) ||
        config.blocks_x == 0U || config.blocks_z == 0U ||
        config.blocks_x > maximum_blocks_per_axis ||
        config.blocks_z > maximum_blocks_per_axis ||
        !std::isfinite(config.block_width) || config.block_width <= 0.0F ||
        !std::isfinite(config.block_depth) || config.block_depth <= 0.0F ||
        !std::isfinite(config.road_width) || config.road_width <= 0.0F ||
        !std::isfinite(config.sidewalk_width) || config.sidewalk_width < 0.0F ||
        !std::isfinite(config.building_setback) || config.building_setback < 0.0F ||
        !std::isfinite(config.floor_height) || config.floor_height <= 0.0F ||
        config.minimum_floors == 0U ||
        config.maximum_floors < config.minimum_floors ||
        config.maximum_floors > 100U ||
        !std::isfinite(config.road_speed_limit_mps) ||
        config.road_speed_limit_mps <= 0.0F ||
        !std::isfinite(config.street_prop_spacing) ||
        config.street_prop_spacing <= 0.0F) {
        throw std::invalid_argument("City district configuration is invalid");
    }

    const float required_width =
        config.road_width + 2.0F *
            (config.sidewalk_width + config.building_setback);
    if (config.block_width <= required_width ||
        config.block_depth <= required_width) {
        throw std::invalid_argument(
            "City block dimensions are too small for roads, sidewalks, and setbacks");
    }

    const std::uint64_t intersection_count =
        (static_cast<std::uint64_t>(config.blocks_x) + 1U) *
        (static_cast<std::uint64_t>(config.blocks_z) + 1U);
    if (intersection_count >
        static_cast<std::uint64_t>(
            std::numeric_limits<std::uint32_t>::max() / 2U)) {
        throw std::length_error("City district has too many intersections");
    }
}

[[nodiscard]] std::uint64_t mix_seed(
    std::uint64_t seed,
    WorldCell cell) noexcept {
    std::uint64_t value =
        seed ^
        (static_cast<std::uint64_t>(
            static_cast<std::uint32_t>(cell.x)) << 32U) ^
        static_cast<std::uint64_t>(
            static_cast<std::uint32_t>(cell.z));
    value += 0x9E3779B97F4A7C15ULL;
    value = (value ^ (value >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27U)) * 0x94D049BB133111EBULL;
    return value ^ (value >> 31U);
}

[[nodiscard]] BuildingUse choose_building_use(StableRandom& random) noexcept {
    const std::uint32_t roll = random.range(0U, 99U);
    if (roll < 48U) return BuildingUse::Residential;
    if (roll < 78U) return BuildingUse::Commercial;
    if (roll < 91U) return BuildingUse::Industrial;
    return BuildingUse::Civic;
}

[[nodiscard]] std::uint32_t choose_floors(
    BuildingUse use,
    const CityDistrictConfig& config,
    StableRandom& random) noexcept {
    std::uint32_t minimum = config.minimum_floors;
    std::uint32_t maximum = config.maximum_floors;

    switch (use) {
    case BuildingUse::Residential:
        maximum = std::min(maximum, 9U);
        break;
    case BuildingUse::Commercial:
        minimum = std::max(minimum, 4U);
        break;
    case BuildingUse::Industrial:
        maximum = std::min(maximum, 5U);
        break;
    case BuildingUse::Civic:
        minimum = std::max(minimum, 2U);
        maximum = std::min(maximum, 12U);
        break;
    }

    minimum = std::min(minimum, maximum);
    return random.range(minimum, maximum);
}

[[nodiscard]] float block_pitch_x(const CityDistrictConfig& config) noexcept {
    return config.block_width + config.road_width;
}

[[nodiscard]] float block_pitch_z(const CityDistrictConfig& config) noexcept {
    return config.block_depth + config.road_width;
}

void generate_buildings(
    CityDistrict& district,
    StableRandom& random) {
    const auto& config = district.config;
    const float inner_width =
        config.block_width - 2.0F *
            (config.sidewalk_width + config.building_setback);
    const float inner_depth =
        config.block_depth - 2.0F *
            (config.sidewalk_width + config.building_setback);
    const float parcel_width = inner_width * 0.5F;
    const float parcel_depth = inner_depth * 0.5F;

    std::uint32_t building_id = 1U;
    for (std::uint32_t block_z = 0U; block_z < config.blocks_z; ++block_z) {
        for (std::uint32_t block_x = 0U; block_x < config.blocks_x; ++block_x) {
            const BuildingUse use = choose_building_use(random);
            const float block_min_x =
                config.origin.x +
                static_cast<float>(block_x) * block_pitch_x(config) +
                config.road_width * 0.5F +
                config.sidewalk_width +
                config.building_setback;
            const float block_min_z =
                config.origin.z +
                static_cast<float>(block_z) * block_pitch_z(config) +
                config.road_width * 0.5F +
                config.sidewalk_width +
                config.building_setback;

            for (std::uint32_t parcel_z = 0U; parcel_z < 2U; ++parcel_z) {
                for (std::uint32_t parcel_x = 0U; parcel_x < 2U; ++parcel_x) {
                    const float width_fraction = random.range(0.62F, 0.86F);
                    const float depth_fraction = random.range(0.62F, 0.86F);
                    const float width = parcel_width * width_fraction;
                    const float depth = parcel_depth * depth_fraction;
                    const float local_x =
                        static_cast<float>(parcel_x) * parcel_width +
                        (parcel_width - width) * random.range(0.35F, 0.65F);
                    const float local_z =
                        static_cast<float>(parcel_z) * parcel_depth +
                        (parcel_depth - depth) * random.range(0.35F, 0.65F);

                    const float center_x = block_min_x + local_x + width * 0.5F;
                    const float center_z = block_min_z + local_z + depth * 0.5F;
                    const std::uint32_t floors =
                        choose_floors(use, config, random);
                    const float height =
                        static_cast<float>(floors) * config.floor_height;

                    geometry::Vec3 entrance{
                        center_x,
                        config.origin.y,
                        center_z
                    };
                    if (parcel_z == 0U) {
                        entrance.z = block_min_z + local_z;
                    } else {
                        entrance.z = block_min_z + local_z + depth;
                    }

                    district.buildings.push_back({
                        building_id++,
                        block_x,
                        block_z,
                        use,
                        {center_x, config.origin.y + height * 0.5F, center_z},
                        {width, height, depth},
                        entrance,
                        height,
                        floors,
                        random.next()
                    });
                }
            }
        }
    }
}

void append_prop(
    CityDistrict& district,
    StableRandom& random,
    StreetPropKind kind,
    const geometry::Vec3& position,
    float yaw) {
    const std::uint32_t id =
        static_cast<std::uint32_t>(district.street_props.size() + 1U);
    district.street_props.push_back({
        id,
        kind,
        position,
        yaw,
        random.range(0.88F, 1.12F),
        random.next()
    });
}

[[nodiscard]] StreetPropKind choose_street_prop(
    StableRandom& random,
    std::uint32_t sequence) noexcept {
    if (sequence % 5U == 0U) return StreetPropKind::Bench;
    if (sequence % 3U == 0U) return StreetPropKind::Tree;
    if (sequence % 7U == 0U) return StreetPropKind::BusStop;
    if (random.range(0U, 4U) == 0U) return StreetPropKind::TrashBin;
    return StreetPropKind::StreetLamp;
}

void generate_street_props(
    CityDistrict& district,
    StableRandom& random) {
    const auto& config = district.config;
    const float pitch_x = block_pitch_x(config);
    const float pitch_z = block_pitch_z(config);
    const float offset = config.road_width * 0.5F +
        config.sidewalk_width * 0.5F;
    const float margin = config.street_prop_spacing * 0.5F;
    std::uint32_t sequence = 0U;

    for (std::uint32_t grid_x = 0U; grid_x <= config.blocks_x; ++grid_x) {
        const float road_x =
            config.origin.x + static_cast<float>(grid_x) * pitch_x;
        for (std::uint32_t block_z = 0U; block_z < config.blocks_z; ++block_z) {
            const float start_z =
                config.origin.z + static_cast<float>(block_z) * pitch_z;
            const float end_z = start_z + pitch_z;
            for (float z = start_z + margin;
                 z < end_z - margin;
                 z += config.street_prop_spacing) {
                for (const float side : {-1.0F, 1.0F}) {
                    append_prop(
                        district,
                        random,
                        choose_street_prop(random, sequence++),
                        {road_x + side * offset, config.origin.y, z},
                        side < 0.0F ? 1.5707963F : -1.5707963F);
                }
            }
        }
    }

    for (std::uint32_t grid_z = 0U; grid_z <= config.blocks_z; ++grid_z) {
        const float road_z =
            config.origin.z + static_cast<float>(grid_z) * pitch_z;
        for (std::uint32_t block_x = 0U; block_x < config.blocks_x; ++block_x) {
            const float start_x =
                config.origin.x + static_cast<float>(block_x) * pitch_x;
            const float end_x = start_x + pitch_x;
            for (float x = start_x + margin;
                 x < end_x - margin;
                 x += config.street_prop_spacing) {
                for (const float side : {-1.0F, 1.0F}) {
                    append_prop(
                        district,
                        random,
                        choose_street_prop(random, sequence++),
                        {x, config.origin.y, road_z + side * offset},
                        side < 0.0F ? 0.0F : pi);
                }
            }
        }
    }
}

void generate_intersections_and_roads(
    CityDistrict& district) {
    const auto& config = district.config;
    const std::uint32_t columns = config.blocks_x + 1U;
    const std::uint32_t rows = config.blocks_z + 1U;
    const std::size_t count =
        static_cast<std::size_t>(columns) * rows;
    std::vector<RoadNodeId> nodes;
    nodes.reserve(count);
    district.intersections.reserve(count);

    const std::vector<TrafficSignalPhase> phases{
        {TrafficSignalColor::Green, 18.0F},
        {TrafficSignalColor::Amber, 3.0F},
        {TrafficSignalColor::Red, 21.0F}
    };

    for (std::uint32_t grid_z = 0U; grid_z < rows; ++grid_z) {
        for (std::uint32_t grid_x = 0U; grid_x < columns; ++grid_x) {
            const geometry::Vec3 position{
                config.origin.x + static_cast<float>(grid_x) * block_pitch_x(config),
                config.origin.y,
                config.origin.z + static_cast<float>(grid_z) * block_pitch_z(config)
            };
            const RoadNodeId road_node = district.roads.add_node(position);
            const TrafficSignalId east_west =
                district.traffic_signals.register_signal(phases, 0.0);
            const TrafficSignalId north_south =
                district.traffic_signals.register_signal(phases, 21.0);
            nodes.push_back(road_node);
            district.intersections.push_back({
                grid_x,
                grid_z,
                road_node,
                east_west,
                north_south,
                position
            });
        }
    }

    const auto node_index = [columns](std::uint32_t x, std::uint32_t z) {
        return static_cast<std::size_t>(z) * columns + x;
    };
    for (std::uint32_t grid_z = 0U; grid_z < rows; ++grid_z) {
        for (std::uint32_t grid_x = 0U; grid_x < config.blocks_x; ++grid_x) {
            const std::size_t west_index = node_index(grid_x, grid_z);
            const std::size_t east_index = node_index(grid_x + 1U, grid_z);
            const auto west = nodes[west_index];
            const auto east = nodes[east_index];
            (void)district.roads.add_lane(
                west,
                east,
                config.road_speed_limit_mps,
                district.intersections[east_index].east_west_signal);
            (void)district.roads.add_lane(
                east,
                west,
                config.road_speed_limit_mps,
                district.intersections[west_index].east_west_signal);
        }
    }

    for (std::uint32_t grid_z = 0U; grid_z < config.blocks_z; ++grid_z) {
        for (std::uint32_t grid_x = 0U; grid_x < columns; ++grid_x) {
            const std::size_t south_index = node_index(grid_x, grid_z);
            const std::size_t north_index = node_index(grid_x, grid_z + 1U);
            const auto south = nodes[south_index];
            const auto north = nodes[north_index];
            (void)district.roads.add_lane(
                south,
                north,
                config.road_speed_limit_mps,
                district.intersections[north_index].north_south_signal);
            (void)district.roads.add_lane(
                north,
                south,
                config.road_speed_limit_mps,
                district.intersections[south_index].north_south_signal);
        }
    }
}

} // namespace

RoadNodeId CityDistrict::intersection_node(
    std::uint32_t grid_x,
    std::uint32_t grid_z) const {
    if (grid_x > config.blocks_x || grid_z > config.blocks_z) {
        throw std::out_of_range("City intersection grid coordinate is out of range");
    }
    const std::size_t columns =
        static_cast<std::size_t>(config.blocks_x) + 1U;
    const std::size_t index =
        static_cast<std::size_t>(grid_z) * columns + grid_x;
    return intersections[index].road_node;
}

CityDistrict CityDistrictGenerator::generate(
    const CityDistrictConfig& config) {
    validate_config(config);

    CityDistrict district;
    district.config = config;
    StableRandom random{mix_seed(config.seed, config.cell)};

    generate_intersections_and_roads(district);
    generate_buildings(district, random);
    generate_street_props(district, random);
    return district;
}

} // namespace shellshock::world
