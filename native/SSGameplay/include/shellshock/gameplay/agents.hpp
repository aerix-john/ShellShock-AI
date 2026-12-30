#pragma once

#include "shellshock/gameplay/vehicle_controller.hpp"
#include "shellshock/world/traffic_signals.hpp"

#include <cstddef>
#include <vector>

namespace shellshock::gameplay {

struct RouteWaypoint final {
    geometry::Vec3 position{};
    float arrival_radius{1.0F};
    float dwell_seconds{0.0F};
    world::TrafficSignalId traffic_signal_id{0U};
    float speed_limit_mps{0.0F};
};

enum class AgentState {
    FollowingRoute,
    WaitingAtWaypoint,
    RouteComplete
};

struct PedestrianTuning final {
    float walking_speed{1.6F};
    float response_rate{5.0F};
    float turn_gain{120.0F};
    float turn_damping{18.0F};
    float maximum_turn_torque{180.0F};
};

class PedestrianAgent final {
public:
    PedestrianAgent(
        physics::PhysicsWorld& world,
        physics::BodyId body_id,
        std::vector<RouteWaypoint> route,
        bool loop = true,
        PedestrianTuning tuning = {});

    void update(float fixed_delta_seconds);

    [[nodiscard]] AgentState state() const noexcept { return state_; }
    [[nodiscard]] std::size_t waypoint_index() const noexcept { return waypoint_index_; }
    [[nodiscard]] physics::BodyId body_id() const noexcept { return body_id_; }

private:
    void advance_waypoint();

    physics::PhysicsWorld* world_;
    physics::BodyId body_id_;
    std::vector<RouteWaypoint> route_;
    bool loop_;
    PedestrianTuning tuning_;
    std::size_t waypoint_index_{0U};
    float wait_remaining_{0.0F};
    AgentState state_{AgentState::FollowingRoute};
};

struct TrafficTuning final {
    float target_speed{12.0F};
    float throttle_gain{0.35F};
    float steering_gain{2.2F};
    float braking_distance{12.0F};
    float overspeed_tolerance{1.5F};
    VehicleTuning vehicle{};
};

class TrafficAgent final {
public:
    TrafficAgent(
        physics::PhysicsWorld& world,
        physics::BodyId body_id,
        std::vector<RouteWaypoint> route,
        bool loop = true,
        TrafficTuning tuning = {});

    void update(float fixed_delta_seconds);
    void set_signal_network(const world::TrafficSignalNetwork& signals) noexcept {
        signals_ = &signals;
    }

    [[nodiscard]] AgentState state() const noexcept { return state_; }
    [[nodiscard]] std::size_t waypoint_index() const noexcept { return waypoint_index_; }
    [[nodiscard]] physics::BodyId body_id() const noexcept { return body_id_; }

private:
    void advance_waypoint();

    physics::PhysicsWorld* world_;
    physics::BodyId body_id_;
    std::vector<RouteWaypoint> route_;
    bool loop_;
    TrafficTuning tuning_;
    ArcadeVehicleController vehicle_;
    const world::TrafficSignalNetwork* signals_{nullptr};
    std::size_t waypoint_index_{0U};
    float wait_remaining_{0.0F};
    AgentState state_{AgentState::FollowingRoute};
};

} // namespace shellshock::gameplay
