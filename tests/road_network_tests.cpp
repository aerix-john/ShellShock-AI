#include "shellshock/world/road_network.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace {

using shellshock::geometry::Vec3;
using shellshock::world::RoadNetwork;
using shellshock::world::TrafficSignalId;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float lhs, float rhs, float tolerance = 1.0e-4F) {
    return std::fabs(lhs - rhs) <= tolerance;
}

void test_route_finds_lowest_travel_time_path() {
    RoadNetwork roads;
    const auto start = roads.add_node({0.0F, 0.0F, 0.0F});
    const auto slow_mid = roads.add_node({50.0F, 0.0F, 0.0F});
    const auto destination = roads.add_node({100.0F, 0.0F, 0.0F});
    const auto fast_mid = roads.add_node({0.0F, 0.0F, 100.0F});

    (void)roads.add_lane(start, slow_mid, 10.0F);
    (void)roads.add_lane(slow_mid, destination, 10.0F);
    (void)roads.add_lane(start, destination, 15.0F);
    (void)roads.add_lane(start, fast_mid, 40.0F);
    (void)roads.add_lane(fast_mid, destination, 40.0F);

    const auto route = roads.find_route(start, destination);
    expect(route.size() == 3U &&
               route[1U].node_id == fast_mid &&
               route[2U].node_id == destination,
           "route planner chooses the faster two-lane route");
    expect(near(route[1U].speed_limit_mps, 40.0F),
           "route nodes preserve the incoming lane speed limit");
}

void test_route_preserves_signal_ids_and_directionality() {
    RoadNetwork roads;
    const auto a = roads.add_node({0.0F, 0.0F, 0.0F});
    const auto b = roads.add_node({0.0F, 0.0F, 20.0F});
    const auto c = roads.add_node({20.0F, 0.0F, 20.0F});
    constexpr TrafficSignalId junction_signal = 7U;

    (void)roads.add_lane(a, b, 12.0F, junction_signal);
    (void)roads.add_lane(b, c, 8.0F);

    const auto forward = roads.find_route(a, c);
    expect(forward.size() == 3U &&
               forward[1U].traffic_signal_id == junction_signal,
           "incoming route segment retains its junction traffic signal");

    const auto reverse = roads.find_route(c, a);
    expect(reverse.empty(),
           "one-way lanes do not create an implicit reverse route");
}

void test_bidirectional_lanes_and_unreachable_routes() {
    RoadNetwork roads;
    const auto a = roads.add_node({0.0F, 0.0F, 0.0F});
    const auto b = roads.add_node({0.0F, 0.0F, 10.0F});
    const auto isolated = roads.add_node({100.0F, 0.0F, 100.0F});

    (void)roads.add_lane(a, b, 20.0F, 0U, true);
    expect(roads.find_route(a, b).size() == 2U &&
               roads.find_route(b, a).size() == 2U,
           "bidirectional road creates a route in both directions");
    expect(roads.find_route(a, isolated).empty(),
           "disconnected road nodes produce no route");
}

void test_road_network_validates_nodes_and_lanes() {
    RoadNetwork roads;
    const auto a = roads.add_node({0.0F, 0.0F, 0.0F});
    const auto b = roads.add_node({0.0F, 0.0F, 5.0F});

    bool rejected_unknown = false;
    try {
        (void)roads.add_lane(a, 99U, 20.0F);
    } catch (const std::out_of_range&) {
        rejected_unknown = true;
    }
    expect(rejected_unknown, "lane cannot reference an unknown endpoint");

    bool rejected_speed = false;
    try {
        (void)roads.add_lane(a, b, 0.0F);
    } catch (const std::invalid_argument&) {
        rejected_speed = true;
    }
    expect(rejected_speed, "zero speed limit is rejected");

    bool rejected_position = false;
    try {
        (void)roads.add_node({
            std::numeric_limits<float>::quiet_NaN(), 0.0F, 0.0F
        });
    } catch (const std::invalid_argument&) {
        rejected_position = true;
    }
    expect(rejected_position, "non-finite road node is rejected");
}

} // namespace

int main() {
    test_route_finds_lowest_travel_time_path();
    test_route_preserves_signal_ids_and_directionality();
    test_bidirectional_lanes_and_unreachable_routes();
    test_road_network_validates_nodes_and_lanes();

    std::cout << "All ShellShock road-network tests passed.\n";
    return EXIT_SUCCESS;
}
