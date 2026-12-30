#include "shellshock/gameplay/agents.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using shellshock::gameplay::AgentState;
using shellshock::gameplay::PedestrianAgent;
using shellshock::gameplay::RouteWaypoint;
using shellshock::gameplay::TrafficAgent;
using shellshock::gameplay::TrafficTuning;
using shellshock::physics::PhysicsSettings;
using shellshock::physics::PhysicsWorld;
using shellshock::physics::RigidBodyDesc;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

PhysicsWorld make_world() {
    PhysicsSettings settings;
    settings.gravity = {};
    settings.ground_height = -1000.0F;
    return PhysicsWorld{settings};
}

RigidBodyDesc make_agent_body(float mass = 80.0F) {
    RigidBodyDesc body;
    body.position = {0.0F, 10.0F, 0.0F};
    body.mass = mass;
    body.collision_radius = 0.3F;
    body.principal_inertia = {10.0F, 10.0F, 10.0F};
    body.drag_coefficient = 0.0F;
    body.linear_damping = 0.0F;
    body.angular_damping = 0.0F;
    return body;
}

void test_pedestrian_follows_waypoints_and_turns() {
    constexpr float delta = 1.0F / 120.0F;
    auto world = make_world();
    const auto id = world.add_body(make_agent_body());
    PedestrianAgent pedestrian{
        world,
        id,
        {{{8.0F, 10.0F, 0.0F}, 0.5F, 0.0F}},
        false
    };

    for (int frame = 0; frame < 120; ++frame) {
        pedestrian.update(delta);
        (void)world.step(delta);
    }

    expect(world.body(id).position().x > 0.75F,
           "pedestrian agent moves toward its route waypoint");
    expect(world.body(id).orientation().rotate({0.0F, 0.0F, -1.0F}).x > 0.5F,
           "pedestrian turns to face its travel direction");
}

void test_pedestrian_waits_then_completes_route() {
    constexpr float delta = 0.1F;
    auto world = make_world();
    auto body = make_agent_body();
    body.position = {0.0F, 10.0F, 0.0F};
    const auto id = world.add_body(body);
    PedestrianAgent pedestrian{
        world,
        id,
        {{{0.0F, 10.0F, 0.0F}, 0.5F, 0.2F}},
        false
    };

    pedestrian.update(delta);
    expect(pedestrian.state() == AgentState::WaitingAtWaypoint,
           "pedestrian enters waypoint dwell state");
    pedestrian.update(delta);
    expect(pedestrian.state() == AgentState::WaitingAtWaypoint,
           "pedestrian remains waiting while dwell time remains");
    pedestrian.update(delta);
    expect(pedestrian.state() == AgentState::RouteComplete,
           "non-looping pedestrian route completes after dwell");
}

void test_traffic_agent_drives_toward_waypoints() {
    constexpr float delta = 1.0F / 120.0F;
    auto world = make_world();
    auto body = make_agent_body(1200.0F);
    body.collision_radius = 1.0F;
    body.principal_inertia = {200.0F, 200.0F, 200.0F};
    const auto id = world.add_body(body);

    TrafficTuning tuning;
    tuning.target_speed = 8.0F;
    tuning.braking_distance = 5.0F;
    tuning.vehicle.maximum_forward_force = 15000.0F;
    tuning.vehicle.maximum_brake_force = 18000.0F;

    TrafficAgent traffic{
        world,
        id,
        {{{0.0F, 10.0F, -30.0F}, 2.0F, 0.0F}},
        false,
        tuning
    };

    for (int frame = 0; frame < 120; ++frame) {
        traffic.update(delta);
        (void)world.step(delta);
    }

    expect(world.body(id).position().z < -3.0F,
           "traffic agent accelerates toward its route waypoint");
}

void test_traffic_agent_respects_waypoint_dwell() {
    auto world = make_world();
    auto body = make_agent_body(1200.0F);
    body.collision_radius = 1.0F;
    const auto id = world.add_body(body);

    TrafficAgent traffic{
        world,
        id,
        {{{0.0F, 10.0F, 0.0F}, 1.0F, 0.2F}},
        false
    };

    traffic.update(0.1F);
    expect(traffic.state() == AgentState::WaitingAtWaypoint,
           "traffic enters a dwell state at a waypoint");
    traffic.update(0.1F);
    expect(traffic.state() == AgentState::WaitingAtWaypoint,
           "traffic remains stopped for the configured dwell");
    traffic.update(0.1F);
    expect(traffic.state() == AgentState::RouteComplete,
           "traffic completes a non-looping route after dwell");
}

void test_traffic_agent_stops_at_red_light_and_resumes_on_green() {
    constexpr float delta = 1.0F / 120.0F;
    auto world = make_world();
    auto body = make_agent_body(1200.0F);
    body.position = {0.0F, 10.0F, 0.0F};
    body.linear_velocity = {0.0F, 0.0F, -4.0F};
    body.collision_radius = 1.0F;
    body.principal_inertia = {200.0F, 200.0F, 200.0F};
    const auto body_id = world.add_body(body);

    shellshock::world::TrafficSignalNetwork signals;
    const auto signal_id = signals.register_signal({
        {shellshock::world::TrafficSignalColor::Red, 10.0F},
        {shellshock::world::TrafficSignalColor::Amber, 1.0F},
        {shellshock::world::TrafficSignalColor::Green, 30.0F}
    });

    TrafficTuning tuning;
    tuning.target_speed = 7.0F;
    tuning.braking_distance = 10.0F;
    tuning.vehicle.maximum_brake_force = 20000.0F;
    tuning.vehicle.maximum_forward_force = 8000.0F;
    TrafficAgent traffic{
        world,
        body_id,
        {
            {{0.0F, 10.0F, -6.0F}, 0.8F, 0.0F, signal_id},
            {{0.0F, 10.0F, -16.0F}, 1.0F, 0.0F}
        },
        false,
        tuning
    };
    traffic.set_signal_network(signals);

    for (int frame = 0; frame < 360; ++frame) {
        signals.update(delta);
        traffic.update(delta);
        (void)world.step(delta);
    }

    const float red_light_position = world.body(body_id).position().z;
    expect(red_light_position > -6.8F,
           "traffic agent does not cross the junction stop line on red");
    expect(std::fabs(world.body(body_id).linear_velocity().z) < 1.0F,
           "traffic agent slows near the red-light stop line");

    signals.set_offset(signal_id, 11.1);
    expect(signals.state(signal_id).color ==
               shellshock::world::TrafficSignalColor::Green,
           "test changes the junction signal to green");

    for (int frame = 0; frame < 360; ++frame) {
        traffic.update(delta);
        (void)world.step(delta);
    }

    expect(world.body(body_id).position().z < -6.8F,
           "traffic resumes through the junction after the signal turns green");
}

void test_traffic_agent_respects_lane_speed_limit() {
    constexpr float delta = 1.0F / 120.0F;
    auto world = make_world();
    auto body = make_agent_body(1200.0F);
    body.position = {0.0F, 10.0F, 0.0F};
    body.collision_radius = 1.0F;
    body.principal_inertia = {200.0F, 200.0F, 200.0F};
    const auto body_id = world.add_body(body);

    TrafficTuning tuning;
    tuning.target_speed = 25.0F;
    tuning.vehicle.maximum_forward_force = 12000.0F;
    TrafficAgent traffic{
        world,
        body_id,
        {{{0.0F, 10.0F, -100.0F}, 1.0F, 0.0F, 0U, 2.0F}},
        false,
        tuning
    };

    for (int frame = 0; frame < 180; ++frame) {
        traffic.update(delta);
        (void)world.step(delta);
    }

    expect(std::fabs(world.body(body_id).linear_velocity().z) < 2.8F,
           "traffic agent caps its cruise speed to the road lane limit");
}

void test_route_agents_reject_invalid_routes_and_deltas() {
    auto world = make_world();
    const auto id = world.add_body(make_agent_body());

    bool rejected_empty = false;
    try {
        PedestrianAgent invalid{world, id, {}, false};
        (void)invalid;
    } catch (const std::invalid_argument&) {
        rejected_empty = true;
    }
    expect(rejected_empty, "empty pedestrian route is rejected");

    PedestrianAgent pedestrian{
        world, id, {{{0.0F, 10.0F, -4.0F}, 1.0F, 0.0F}}, false
    };
    bool rejected_delta = false;
    try {
        pedestrian.update(0.0F);
    } catch (const std::invalid_argument&) {
        rejected_delta = true;
    }
    expect(rejected_delta, "route agent rejects non-positive update delta");

    bool rejected_waypoint = false;
    try {
        TrafficAgent invalid{
            world, id, {{{0.0F, 10.0F, 0.0F}, -1.0F, 0.0F}}, false
        };
        (void)invalid;
    } catch (const std::invalid_argument&) {
        rejected_waypoint = true;
    }
    expect(rejected_waypoint, "invalid traffic waypoint is rejected");
}

} // namespace

int main() {
    test_pedestrian_follows_waypoints_and_turns();
    test_pedestrian_waits_then_completes_route();
    test_traffic_agent_drives_toward_waypoints();
    test_traffic_agent_respects_waypoint_dwell();
    test_traffic_agent_stops_at_red_light_and_resumes_on_green();
    test_traffic_agent_respects_lane_speed_limit();
    test_route_agents_reject_invalid_routes_and_deltas();

    std::cout << "All ShellShock NPC-agent tests passed.\n";
    return EXIT_SUCCESS;
}
