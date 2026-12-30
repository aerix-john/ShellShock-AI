#pragma once

#include "shellshock/geometry/vec3.hpp"
#include "shellshock/world/traffic_signals.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace shellshock::world {

using RoadNodeId = std::uint32_t;
using RoadLaneId = std::uint32_t;

struct RoadRouteNode final {
    RoadNodeId node_id{0U};
    geometry::Vec3 position{};
    float speed_limit_mps{0.0F};
    TrafficSignalId traffic_signal_id{0U};
};

struct RoadNetworkStats final {
    std::size_t node_count{0U};
    std::size_t directed_lane_count{0U};
    float maximum_speed_limit_mps{0.0F};
};

struct RoadNodeRecord final {
    RoadNodeId id{0U};
    geometry::Vec3 position{};
};

struct RoadLaneRecord final {
    RoadLaneId id{0U};
    RoadNodeId from{0U};
    RoadNodeId to{0U};
    float length{0.0F};
    float speed_limit_mps{0.0F};
    TrafficSignalId traffic_signal_id{0U};
};

struct RoadNetworkData final {
    std::vector<RoadNodeRecord> nodes;
    std::vector<RoadLaneRecord> lanes;
};

class RoadNetwork final {
public:
    [[nodiscard]] RoadNodeId add_node(const geometry::Vec3& position);

    // Adds a directed lane. Set bidirectional=true for a matching reverse edge.
    [[nodiscard]] RoadLaneId add_lane(
        RoadNodeId from,
        RoadNodeId to,
        float speed_limit_mps,
        TrafficSignalId traffic_signal_id = 0U,
        bool bidirectional = false);

    // Finds the lowest estimated travel-time path using A* with an
    // admissible straight-line/max-speed heuristic. Empty means unreachable.
    [[nodiscard]] std::vector<RoadRouteNode> find_route(
        RoadNodeId start,
        RoadNodeId destination) const;

    [[nodiscard]] const geometry::Vec3& node_position(RoadNodeId node) const;
    [[nodiscard]] RoadNetworkStats stats() const noexcept;
    [[nodiscard]] RoadNetworkData export_data() const;

private:
    struct Lane final {
        RoadNodeId destination{0U};
        RoadLaneId lane_id{0U};
        float length{0.0F};
        float speed_limit_mps{0.0F};
        TrafficSignalId traffic_signal_id{0U};
    };

    struct Node final {
        geometry::Vec3 position{};
        std::vector<Lane> outgoing;
    };

    [[nodiscard]] const Node& node(RoadNodeId id) const;

    std::vector<Node> nodes_;
    RoadLaneId next_lane_id_{1U};
    std::size_t directed_lane_count_{0U};
    float maximum_speed_limit_mps_{0.0F};
};

} // namespace shellshock::world
