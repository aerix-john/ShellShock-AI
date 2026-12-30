#include "shellshock/world/road_network.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace shellshock::world {
namespace {

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

[[nodiscard]] double distance(
    const geometry::Vec3& lhs,
    const geometry::Vec3& rhs) noexcept {
    const double dx = static_cast<double>(lhs.x) - static_cast<double>(rhs.x);
    const double dy = static_cast<double>(lhs.y) - static_cast<double>(rhs.y);
    const double dz = static_cast<double>(lhs.z) - static_cast<double>(rhs.z);
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

struct OpenNode final {
    double estimated_total_seconds{0.0};
    double elapsed_seconds{0.0};
    std::size_t node_index{0U};
};

struct OpenNodeLater final {
    [[nodiscard]] bool operator()(
        const OpenNode& lhs,
        const OpenNode& rhs) const noexcept {
        return std::tie(lhs.estimated_total_seconds, lhs.node_index) >
               std::tie(rhs.estimated_total_seconds, rhs.node_index);
    }
};

struct Parent final {
    std::size_t node_index{0U};
    float speed_limit_mps{0.0F};
    TrafficSignalId traffic_signal_id{0U};
    bool assigned{false};
};

} // namespace

RoadNodeId RoadNetwork::add_node(const geometry::Vec3& position) {
    if (!finite(position)) {
        throw std::invalid_argument("Road node position must be finite");
    }
    if (nodes_.size() >=
        static_cast<std::size_t>(std::numeric_limits<RoadNodeId>::max())) {
        throw std::length_error("Road network reached its node ID limit");
    }

    nodes_.push_back({position, {}});
    return static_cast<RoadNodeId>(nodes_.size());
}

const RoadNetwork::Node& RoadNetwork::node(RoadNodeId id) const {
    if (id == 0U || static_cast<std::size_t>(id) > nodes_.size()) {
        throw std::out_of_range("Road node ID does not exist");
    }
    return nodes_[static_cast<std::size_t>(id - 1U)];
}

const geometry::Vec3& RoadNetwork::node_position(RoadNodeId id) const {
    return node(id).position;
}

RoadLaneId RoadNetwork::add_lane(
    RoadNodeId from,
    RoadNodeId to,
    float speed_limit_mps,
    TrafficSignalId traffic_signal_id,
    bool bidirectional) {
    const auto& from_node = node(from);
    const auto& to_node = node(to);
    if (from == to ||
        !std::isfinite(speed_limit_mps) ||
        speed_limit_mps <= 0.0F) {
        throw std::invalid_argument("Road lane endpoints or speed limit are invalid");
    }
    if (next_lane_id_ == 0U ||
        (bidirectional && directed_lane_count_ >
            std::numeric_limits<std::size_t>::max() - 2U) ||
        (!bidirectional && directed_lane_count_ ==
            std::numeric_limits<std::size_t>::max())) {
        throw std::length_error("Road network lane capacity exhausted");
    }

    const double length_value = distance(from_node.position, to_node.position);
    if (!std::isfinite(length_value) ||
        length_value <= 1.0e-5 ||
        length_value > static_cast<double>(std::numeric_limits<float>::max())) {
        throw std::invalid_argument("Road lane requires distinct finite endpoints");
    }

    const RoadLaneId lane_id = next_lane_id_++;
    const float length = static_cast<float>(length_value);
    nodes_[static_cast<std::size_t>(from - 1U)].outgoing.push_back({
        to, lane_id, length, speed_limit_mps, traffic_signal_id
    });
    ++directed_lane_count_;

    if (bidirectional) {
        nodes_[static_cast<std::size_t>(to - 1U)].outgoing.push_back({
            from, lane_id, length, speed_limit_mps, 0U
        });
        ++directed_lane_count_;
    }

    maximum_speed_limit_mps_ =
        std::max(maximum_speed_limit_mps_, speed_limit_mps);
    return lane_id;
}

std::vector<RoadRouteNode> RoadNetwork::find_route(
    RoadNodeId start,
    RoadNodeId destination) const {
    const auto& start_node = node(start);
    const auto& destination_node = node(destination);
    if (start == destination) {
        return {{start, start_node.position, 0.0F, 0U}};
    }
    if (maximum_speed_limit_mps_ <= 0.0F) {
        return {};
    }

    const std::size_t count = nodes_.size();
    const std::size_t start_index = static_cast<std::size_t>(start - 1U);
    const std::size_t destination_index =
        static_cast<std::size_t>(destination - 1U);
    const double infinity = std::numeric_limits<double>::infinity();

    std::vector<double> best_time(count, infinity);
    std::vector<Parent> parents(count);
    std::priority_queue<
        OpenNode,
        std::vector<OpenNode>,
        OpenNodeLater> open;

    const auto heuristic = [this, &destination_node](
        const geometry::Vec3& position) {
        return distance(position, destination_node.position) /
            static_cast<double>(maximum_speed_limit_mps_);
    };

    best_time[start_index] = 0.0;
    open.push({
        heuristic(start_node.position),
        0.0,
        start_index
    });

    while (!open.empty()) {
        const OpenNode current = open.top();
        open.pop();

        if (current.elapsed_seconds > best_time[current.node_index]) {
            continue;
        }
        if (current.node_index == destination_index) {
            break;
        }

        const auto& current_node = nodes_[current.node_index];
        for (const auto& lane : current_node.outgoing) {
            const std::size_t next_index =
                static_cast<std::size_t>(lane.destination - 1U);
            const double candidate_time =
                current.elapsed_seconds +
                static_cast<double>(lane.length) /
                    static_cast<double>(lane.speed_limit_mps);
            if (candidate_time >= best_time[next_index]) {
                continue;
            }

            best_time[next_index] = candidate_time;
            parents[next_index] = {
                current.node_index,
                lane.speed_limit_mps,
                lane.traffic_signal_id,
                true
            };
            const double estimated =
                candidate_time + heuristic(nodes_[next_index].position);
            open.push({estimated, candidate_time, next_index});
        }
    }

    if (!std::isfinite(best_time[destination_index])) {
        return {};
    }

    std::vector<std::size_t> reversed_indices;
    for (std::size_t current = destination_index;;) {
        reversed_indices.push_back(current);
        if (current == start_index) {
            break;
        }
        if (!parents[current].assigned ||
            reversed_indices.size() > count) {
            throw std::logic_error("Road route parent chain is inconsistent");
        }
        current = parents[current].node_index;
    }
    std::reverse(reversed_indices.begin(), reversed_indices.end());

    std::vector<RoadRouteNode> route;
    route.reserve(reversed_indices.size());
    route.push_back({
        start,
        nodes_[start_index].position,
        0.0F,
        0U
    });

    for (std::size_t index = 1U; index < reversed_indices.size(); ++index) {
        const std::size_t node_index = reversed_indices[index];
        const Parent& parent = parents[node_index];
        route.push_back({
            static_cast<RoadNodeId>(node_index + 1U),
            nodes_[node_index].position,
            parent.speed_limit_mps,
            parent.traffic_signal_id
        });
    }
    return route;
}

RoadNetworkStats RoadNetwork::stats() const noexcept {
    return {
        nodes_.size(),
        directed_lane_count_,
        maximum_speed_limit_mps_
    };
}

RoadNetworkData RoadNetwork::export_data() const {
    RoadNetworkData result;
    result.nodes.reserve(nodes_.size());
    result.lanes.reserve(directed_lane_count_);
    for (std::size_t index = 0U; index < nodes_.size(); ++index) {
        const auto& source = nodes_[index];
        const auto from = static_cast<RoadNodeId>(index + 1U);
        result.nodes.push_back({from, source.position});
        for (const auto& lane : source.outgoing) {
            result.lanes.push_back({
                lane.lane_id, from, lane.destination, lane.length,
                lane.speed_limit_mps, lane.traffic_signal_id
            });
        }
    }
    return result;
}

} // namespace shellshock::world
