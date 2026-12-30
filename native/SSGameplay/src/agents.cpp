#include "shellshock/gameplay/agents.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace shellshock::gameplay {
namespace {

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

void validate_route(const std::vector<RouteWaypoint>& route) {
    if (route.empty()) {
        throw std::invalid_argument("Route-following agent requires at least one waypoint");
    }
    for (const auto& waypoint : route) {
        if (!finite(waypoint.position) ||
            !std::isfinite(waypoint.arrival_radius) ||
            waypoint.arrival_radius <= 0.0F ||
            !std::isfinite(waypoint.dwell_seconds) ||
            waypoint.dwell_seconds < 0.0F ||
            !std::isfinite(waypoint.speed_limit_mps) ||
            waypoint.speed_limit_mps < 0.0F) {
            throw std::invalid_argument("Route contains an invalid waypoint");
        }
    }
}

void validate_delta(float delta_seconds) {
    if (!std::isfinite(delta_seconds) || delta_seconds <= 0.0F) {
        throw std::invalid_argument("Agent update delta must be finite and positive");
    }
}

void validate_pedestrian_tuning(const PedestrianTuning& tuning) {
    if (!std::isfinite(tuning.walking_speed) || tuning.walking_speed <= 0.0F ||
        !std::isfinite(tuning.response_rate) || tuning.response_rate <= 0.0F ||
        !std::isfinite(tuning.turn_gain) || tuning.turn_gain < 0.0F ||
        !std::isfinite(tuning.turn_damping) || tuning.turn_damping < 0.0F ||
        !std::isfinite(tuning.maximum_turn_torque) ||
        tuning.maximum_turn_torque < 0.0F) {
        throw std::invalid_argument("Pedestrian tuning is invalid");
    }
}

void validate_traffic_tuning(const TrafficTuning& tuning) {
    if (!std::isfinite(tuning.target_speed) || tuning.target_speed <= 0.0F ||
        !std::isfinite(tuning.throttle_gain) || tuning.throttle_gain <= 0.0F ||
        !std::isfinite(tuning.steering_gain) || tuning.steering_gain <= 0.0F ||
        !std::isfinite(tuning.braking_distance) || tuning.braking_distance <= 0.0F ||
        !std::isfinite(tuning.overspeed_tolerance) ||
        tuning.overspeed_tolerance < 0.0F) {
        throw std::invalid_argument("Traffic tuning is invalid");
    }
}

[[nodiscard]] geometry::Vec3 horizontal(const geometry::Vec3& value) noexcept {
    return {value.x, 0.0F, value.z};
}

[[nodiscard]] float approach_zero(float value, float delta) noexcept {
    if (value > 0.0F) {
        return std::max(0.0F, value - delta);
    }
    return std::min(0.0F, value + delta);
}

} // namespace

PedestrianAgent::PedestrianAgent(
    physics::PhysicsWorld& world,
    physics::BodyId body_id,
    std::vector<RouteWaypoint> route,
    bool loop,
    PedestrianTuning tuning)
    : world_(&world),
      body_id_(body_id),
      route_(std::move(route)),
      loop_(loop),
      tuning_(tuning) {
    validate_route(route_);
    validate_pedestrian_tuning(tuning_);
    if (world_->body(body_id_).is_static()) {
        throw std::invalid_argument("Pedestrian agent requires a dynamic rigid body");
    }
}

void PedestrianAgent::advance_waypoint() {
    ++waypoint_index_;
    if (waypoint_index_ < route_.size()) {
        state_ = AgentState::FollowingRoute;
        return;
    }
    if (loop_) {
        waypoint_index_ = 0U;
        state_ = AgentState::FollowingRoute;
    } else {
        waypoint_index_ = route_.size() - 1U;
        state_ = AgentState::RouteComplete;
    }
}

void PedestrianAgent::update(float fixed_delta_seconds) {
    validate_delta(fixed_delta_seconds);
    if (state_ == AgentState::RouteComplete) {
        return;
    }

    if (state_ == AgentState::WaitingAtWaypoint) {
        wait_remaining_ = approach_zero(wait_remaining_, fixed_delta_seconds);
        if (wait_remaining_ <= 0.0F) {
            advance_waypoint();
        }
        if (state_ != AgentState::FollowingRoute) {
            return;
        }
    }

    auto& body = world_->body(body_id_);
    const auto& waypoint = route_[waypoint_index_];
    geometry::Vec3 to_waypoint =
        horizontal(waypoint.position - body.position());
    float distance = to_waypoint.length();

    if (distance <= waypoint.arrival_radius) {
        if (waypoint.dwell_seconds > 0.0F) {
            wait_remaining_ = waypoint.dwell_seconds;
            state_ = AgentState::WaitingAtWaypoint;
            return;
        }
        advance_waypoint();
        if (state_ != AgentState::FollowingRoute) {
            return;
        }
        to_waypoint =
            horizontal(route_[waypoint_index_].position - body.position());
        distance = to_waypoint.length();
    }

    if (distance <= 1.0e-6F) {
        return;
    }
    const geometry::Vec3 direction = to_waypoint * (1.0F / distance);
    const geometry::Vec3 current_horizontal_velocity =
        horizontal(body.linear_velocity());
    const geometry::Vec3 desired_velocity =
        direction * tuning_.walking_speed;
    world_->apply_force(
        body_id_,
        (desired_velocity - current_horizontal_velocity) *
            (body.mass() * tuning_.response_rate));

    if (direction.length() > 1.0e-6F) {
        geometry::Vec3 current_forward = horizontal(
            body.orientation().rotate({0.0F, 0.0F, -1.0F}));
        if (current_forward.length() > 1.0e-6F) {
            current_forward = current_forward.normalized();
        } else {
            current_forward = direction;
        }
        const float sine = current_forward.cross(direction).y;
        const float cosine = std::clamp(current_forward.dot(direction), -1.0F, 1.0F);
        const float yaw_error = std::atan2(sine, cosine);
        const float torque = std::clamp(
            yaw_error * tuning_.turn_gain -
                body.angular_velocity().y * tuning_.turn_damping,
            -tuning_.maximum_turn_torque,
            tuning_.maximum_turn_torque);
        world_->apply_torque(body_id_, {0.0F, torque, 0.0F});
    }
}

TrafficAgent::TrafficAgent(
    physics::PhysicsWorld& world,
    physics::BodyId body_id,
    std::vector<RouteWaypoint> route,
    bool loop,
    TrafficTuning tuning)
    : world_(&world),
      body_id_(body_id),
      route_(std::move(route)),
      loop_(loop),
      tuning_(tuning),
      vehicle_(world, body_id, tuning.vehicle) {
    validate_route(route_);
    validate_traffic_tuning(tuning_);
}

void TrafficAgent::advance_waypoint() {
    ++waypoint_index_;
    if (waypoint_index_ < route_.size()) {
        state_ = AgentState::FollowingRoute;
    } else if (loop_) {
        waypoint_index_ = 0U;
        state_ = AgentState::FollowingRoute;
    } else {
        waypoint_index_ = route_.size() - 1U;
        state_ = AgentState::RouteComplete;
    }
}

void TrafficAgent::update(float fixed_delta_seconds) {
    validate_delta(fixed_delta_seconds);
    const auto& body = world_->body(body_id_);
    if (state_ == AgentState::RouteComplete) {
        vehicle_.update({0.0F, 0.0F, 1.0F, false}, fixed_delta_seconds);
        return;
    }

    if (state_ == AgentState::WaitingAtWaypoint) {
        wait_remaining_ = approach_zero(wait_remaining_, fixed_delta_seconds);
        if (wait_remaining_ > 0.0F) {
            vehicle_.update({0.0F, 0.0F, 1.0F, false}, fixed_delta_seconds);
            return;
        }
        advance_waypoint();
        if (state_ == AgentState::RouteComplete) {
            vehicle_.update({0.0F, 0.0F, 1.0F, false}, fixed_delta_seconds);
            return;
        }
    }

    const auto& waypoint = route_[waypoint_index_];
    const geometry::Vec3 to_waypoint =
        horizontal(waypoint.position - body.position());
    const float distance = to_waypoint.length();

    bool signal_green = true;
    if (waypoint.traffic_signal_id != 0U) {
        if (signals_ == nullptr) {
            throw std::logic_error(
                "Traffic route references a signal but no signal network was assigned");
        }
        signal_green =
            signals_->state(waypoint.traffic_signal_id).color ==
            world::TrafficSignalColor::Green;
    }

    if (distance <= waypoint.arrival_radius && signal_green) {
        if (waypoint.dwell_seconds > 0.0F) {
            wait_remaining_ = waypoint.dwell_seconds;
            state_ = AgentState::WaitingAtWaypoint;
            vehicle_.update({0.0F, 0.0F, 1.0F, false}, fixed_delta_seconds);
            return;
        }
        advance_waypoint();
        if (state_ == AgentState::RouteComplete) {
            vehicle_.update({0.0F, 0.0F, 1.0F, false}, fixed_delta_seconds);
            return;
        }
    }

    const auto& target = route_[waypoint_index_];
    const geometry::Vec3 target_offset =
        horizontal(target.position - body.position());
    const float target_distance = target_offset.length();
    if (target_distance <= 1.0e-6F) {
        vehicle_.update({0.0F, 0.0F, 1.0F, false}, fixed_delta_seconds);
        return;
    }

    const geometry::Vec3 desired_direction =
        target_offset * (1.0F / target_distance);
    geometry::Vec3 forward =
        horizontal(body.orientation().rotate({0.0F, 0.0F, -1.0F}));
    if (forward.length() <= 1.0e-6F) {
        forward = desired_direction;
    } else {
        forward = forward.normalized();
    }
    const geometry::Vec3 right = forward.cross({0.0F, 1.0F, 0.0F}).normalized();
    const float forward_speed = horizontal(body.linear_velocity()).dot(forward);
    const float lateral_error = right.dot(desired_direction);

    const float corner_speed_scale = std::clamp(
        target_distance / tuning_.braking_distance, 0.35F, 1.0F);
    float target_speed = tuning_.target_speed * corner_speed_scale;
    if (target.speed_limit_mps > 0.0F) {
        target_speed = std::min(target_speed, target.speed_limit_mps);
    }

    if (!signal_green) {
        const float available_deceleration =
            tuning_.vehicle.maximum_brake_force / body.mass();
        const float remaining_to_stop =
            std::max(target_distance - waypoint.arrival_radius, 0.0F);
        const float signal_speed_limit =
            std::sqrt(2.0F * available_deceleration * remaining_to_stop);
        target_speed = std::min(target_speed, signal_speed_limit);
    }

    const float speed_error = target_speed - forward_speed;
    const float throttle = std::clamp(
        speed_error * tuning_.throttle_gain, 0.0F, 1.0F);
    float brake = std::clamp(
        (-speed_error - tuning_.overspeed_tolerance) * 0.25F,
        0.0F,
        1.0F);
    if (!signal_green) {
        const float signal_overspeed = forward_speed - target_speed;
        brake = std::clamp(
            signal_overspeed * 0.6F,
            0.0F,
            1.0F);
        if (target_speed <= 0.1F && forward_speed > 0.05F) {
            brake = 1.0F;
        }
    }
    const float steering = std::clamp(
        lateral_error * tuning_.steering_gain,
        -1.0F,
        1.0F);

    vehicle_.update(
        {throttle, steering, brake, false},
        fixed_delta_seconds);
}

} // namespace shellshock::gameplay
