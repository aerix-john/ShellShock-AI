#include "shellshock/physics/physics_world.hpp"

#include <algorithm>
#include <cstddef>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace shellshock::physics {
namespace {

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

[[nodiscard]] bool finite(const geometry::Quaternion& value) noexcept {
    return std::isfinite(value.w) && std::isfinite(value.x) &&
           std::isfinite(value.y) && std::isfinite(value.z);
}

[[nodiscard]] bool all_zero(const geometry::Vec3& value) noexcept {
    return value.x == 0.0F && value.y == 0.0F && value.z == 0.0F;
}

[[nodiscard]] geometry::Vec3 divide_components(
    const geometry::Vec3& numerator,
    const geometry::Vec3& denominator) noexcept {
    return {
        numerator.x / denominator.x,
        numerator.y / denominator.y,
        numerator.z / denominator.z
    };
}

[[nodiscard]] geometry::Vec3 angular_acceleration(
    const geometry::Quaternion& orientation,
    const geometry::Vec3& world_torque,
    const geometry::Vec3& local_inertia) noexcept {
    const geometry::Vec3 local_torque = orientation.conjugate().rotate(world_torque);
    const geometry::Vec3 local_acceleration = divide_components(local_torque, local_inertia);
    return orientation.rotate(local_acceleration);
}

void validate_settings(const PhysicsSettings& settings) {
    if (!finite(settings.gravity) ||
        !finite(settings.wind_velocity) ||
        !std::isfinite(settings.fixed_delta_seconds) ||
        settings.fixed_delta_seconds <= 0.0F ||
        !std::isfinite(settings.ground_height) ||
        !std::isfinite(settings.ground_friction) ||
        settings.ground_friction < 0.0F ||
        !std::isfinite(settings.max_frame_delta_seconds) ||
        settings.max_frame_delta_seconds < settings.fixed_delta_seconds ||
        settings.max_substeps == 0U) {
        throw std::invalid_argument("Invalid physics world settings");
    }
}

void validate_body(const RigidBodyDesc& description) {
    const bool valid_inertia = all_zero(description.principal_inertia) ||
        (finite(description.principal_inertia) &&
         description.principal_inertia.x > 0.0F &&
         description.principal_inertia.y > 0.0F &&
         description.principal_inertia.z > 0.0F);

    if (!finite(description.position) ||
        !finite(description.linear_velocity) ||
        !finite(description.orientation) ||
        description.orientation.length_squared() <= 1.0e-14F ||
        !finite(description.angular_velocity) ||
        !valid_inertia ||
        !std::isfinite(description.mass) ||
        description.mass <= 0.0F ||
        !std::isfinite(description.collision_radius) ||
        description.collision_radius <= 0.0F ||
        !std::isfinite(description.restitution) ||
        description.restitution < 0.0F ||
        description.restitution > 1.0F ||
        !std::isfinite(description.friction) ||
        description.friction < 0.0F ||
        !std::isfinite(description.linear_damping) ||
        description.linear_damping < 0.0F ||
        !std::isfinite(description.angular_damping) ||
        description.angular_damping < 0.0F ||
        !std::isfinite(description.drag_coefficient) ||
        description.drag_coefficient < 0.0F ||
        !std::isfinite(description.frontal_area) ||
        description.frontal_area < 0.0F ||
        !std::isfinite(description.air_density) ||
        description.air_density < 0.0F) {
        throw std::invalid_argument("Invalid rigid body description");
    }
}

} // namespace

RigidBody::RigidBody(const RigidBodyDesc& description)
    : position_(description.position),
      previous_position_(description.position),
      linear_velocity_(description.is_static ? geometry::Vec3{} : description.linear_velocity),
      orientation_(description.orientation.normalized()),
      previous_orientation_(description.orientation.normalized()),
      angular_velocity_(description.is_static ? geometry::Vec3{} : description.angular_velocity),
      principal_inertia_(all_zero(description.principal_inertia)
          ? geometry::Vec3{
                0.4F * description.mass * description.collision_radius * description.collision_radius,
                0.4F * description.mass * description.collision_radius * description.collision_radius,
                0.4F * description.mass * description.collision_radius * description.collision_radius
            }
          : description.principal_inertia),
      inverse_mass_(description.is_static ? 0.0F : 1.0F / description.mass),
      collision_radius_(description.collision_radius),
      restitution_(description.restitution),
      friction_(description.friction),
      linear_damping_(description.linear_damping),
      angular_damping_(description.angular_damping),
      drag_coefficient_(description.drag_coefficient),
      frontal_area_(description.frontal_area),
      air_density_(description.air_density),
      affected_by_gravity_(description.affected_by_gravity),
      is_static_(description.is_static) {}

PhysicsWorld::PhysicsWorld(PhysicsSettings settings)
    : settings_(settings) {
    validate_settings(settings_);
}

BodyId PhysicsWorld::add_body(const RigidBodyDesc& description) {
    validate_body(description);
    if (bodies_.size() >= static_cast<std::size_t>(std::numeric_limits<BodyId>::max())) {
        throw std::length_error("Physics world has reached its body limit");
    }

    const auto id = static_cast<BodyId>(bodies_.size());
    bodies_.push_back(RigidBody{description});
    return id;
}

RigidBody& PhysicsWorld::body(BodyId id) {
    const auto index = static_cast<std::size_t>(id);
    if (index >= bodies_.size()) {
        throw std::out_of_range("Rigid body ID is out of range");
    }
    return bodies_[index];
}

const RigidBody& PhysicsWorld::body(BodyId id) const {
    const auto index = static_cast<std::size_t>(id);
    if (index >= bodies_.size()) {
        throw std::out_of_range("Rigid body ID is out of range");
    }
    return bodies_[index];
}

void PhysicsWorld::apply_force(BodyId id, const geometry::Vec3& force) {
    if (!finite(force)) {
        throw std::invalid_argument("Force must contain finite values");
    }
    auto& target = body(id);
    if (target.is_static_) {
        return;
    }
    target.accumulated_force_ = target.accumulated_force_ + force;
}

void PhysicsWorld::apply_force_at_point(
    BodyId id,
    const geometry::Vec3& force,
    const geometry::Vec3& world_offset_from_center) {
    if (!finite(force) || !finite(world_offset_from_center)) {
        throw std::invalid_argument("Force and offset must contain finite values");
    }
    auto& target = body(id);
    if (target.is_static_) {
        return;
    }
    target.accumulated_force_ = target.accumulated_force_ + force;
    target.accumulated_torque_ =
        target.accumulated_torque_ + world_offset_from_center.cross(force);
}

void PhysicsWorld::apply_torque(BodyId id, const geometry::Vec3& torque) {
    if (!finite(torque)) {
        throw std::invalid_argument("Torque must contain finite values");
    }
    auto& target = body(id);
    if (target.is_static_) {
        return;
    }
    target.accumulated_torque_ = target.accumulated_torque_ + torque;
}

void PhysicsWorld::apply_impulse(BodyId id, const geometry::Vec3& impulse) {
    if (!finite(impulse)) {
        throw std::invalid_argument("Impulse must contain finite values");
    }
    auto& target = body(id);
    if (target.is_static_) {
        return;
    }
    target.linear_velocity_ = target.linear_velocity_ + impulse * target.inverse_mass_;
}

void PhysicsWorld::apply_angular_impulse(BodyId id, const geometry::Vec3& angular_impulse) {
    if (!finite(angular_impulse)) {
        throw std::invalid_argument("Angular impulse must contain finite values");
    }
    auto& target = body(id);
    if (target.is_static_) {
        return;
    }
    target.angular_velocity_ = target.angular_velocity_ +
        angular_acceleration(target.orientation_, angular_impulse, target.principal_inertia_);
}

std::uint32_t PhysicsWorld::step(float frame_delta_seconds) {
    if (!std::isfinite(frame_delta_seconds) || frame_delta_seconds < 0.0F) {
        throw std::invalid_argument("Frame delta must be finite and non-negative");
    }
    if (frame_delta_seconds == 0.0F) {
        return 0U;
    }

    accumulator_ += std::min(frame_delta_seconds, settings_.max_frame_delta_seconds);

    std::uint32_t steps = 0U;
    while (accumulator_ >= settings_.fixed_delta_seconds && steps < settings_.max_substeps) {
        simulate_fixed_step(settings_.fixed_delta_seconds);
        accumulator_ -= settings_.fixed_delta_seconds;
        ++steps;
    }

    if (steps == settings_.max_substeps &&
        accumulator_ >= settings_.fixed_delta_seconds) {
        accumulator_ = std::fmod(accumulator_, settings_.fixed_delta_seconds);
    }

    return steps;
}

float PhysicsWorld::interpolation_alpha() const noexcept {
    return std::clamp(accumulator_ / settings_.fixed_delta_seconds, 0.0F, 1.0F);
}

RigidBodyTransform PhysicsWorld::interpolated_transform(BodyId id) const {
    const auto& target = body(id);
    const float alpha = interpolation_alpha();
    return {
        target.previous_position_ +
            (target.position_ - target.previous_position_) * alpha,
        geometry::Quaternion::slerp(
            target.previous_orientation_,
            target.orientation_,
            alpha)
    };
}

void PhysicsWorld::simulate_fixed_step(float delta_seconds) {
    for (auto& rigid_body : bodies_) {
        rigid_body.grounded_ = false;
        if (rigid_body.is_static_) {
            rigid_body.accumulated_force_ = {};
            rigid_body.accumulated_torque_ = {};
            continue;
        }

        geometry::Vec3 acceleration = rigid_body.affected_by_gravity_
            ? settings_.gravity
            : geometry::Vec3{};

        acceleration = acceleration +
            rigid_body.accumulated_force_ * rigid_body.inverse_mass_;

        const geometry::Vec3 air_relative_velocity =
            rigid_body.linear_velocity_ - settings_.wind_velocity;
        const float air_relative_speed = air_relative_velocity.length();
        if (air_relative_speed > 1.0e-6F &&
            rigid_body.drag_coefficient_ > 0.0F &&
            rigid_body.frontal_area_ > 0.0F &&
            rigid_body.air_density_ > 0.0F) {
            const float drag_scale = 0.5F *
                rigid_body.air_density_ *
                rigid_body.drag_coefficient_ *
                rigid_body.frontal_area_ *
                air_relative_speed *
                rigid_body.inverse_mass_;
            acceleration = acceleration - air_relative_velocity * drag_scale;
        }

        rigid_body.linear_velocity_ = rigid_body.linear_velocity_ + acceleration * delta_seconds;
        rigid_body.linear_velocity_ =
            rigid_body.linear_velocity_ * std::exp(-rigid_body.linear_damping_ * delta_seconds);
        rigid_body.previous_position_ = rigid_body.position_;
        rigid_body.previous_orientation_ = rigid_body.orientation_;
        rigid_body.position_ =
            rigid_body.position_ + rigid_body.linear_velocity_ * delta_seconds;

        // Euler's rigid-body equation includes gyroscopic precession:
        // torque = I * angular_acceleration + omega x (I * omega).
        const geometry::Vec3 local_angular_velocity =
            rigid_body.orientation_.conjugate().rotate(rigid_body.angular_velocity_);
        const geometry::Vec3 local_angular_momentum{
            rigid_body.principal_inertia_.x * local_angular_velocity.x,
            rigid_body.principal_inertia_.y * local_angular_velocity.y,
            rigid_body.principal_inertia_.z * local_angular_velocity.z
        };
        const geometry::Vec3 world_angular_momentum =
            rigid_body.orientation_.rotate(local_angular_momentum);
        const geometry::Vec3 gyroscopic_torque =
            rigid_body.angular_velocity_.cross(world_angular_momentum);
        const geometry::Vec3 net_torque =
            rigid_body.accumulated_torque_ - gyroscopic_torque;
        const geometry::Vec3 angular_accel = angular_acceleration(
            rigid_body.orientation_,
            net_torque,
            rigid_body.principal_inertia_);
        rigid_body.angular_velocity_ =
            rigid_body.angular_velocity_ + angular_accel * delta_seconds;
        rigid_body.angular_velocity_ =
            rigid_body.angular_velocity_ * std::exp(-rigid_body.angular_damping_ * delta_seconds);

        const float angular_speed = rigid_body.angular_velocity_.length();
        if (angular_speed > 1.0e-7F) {
            const geometry::Quaternion rotation_delta = geometry::Quaternion::from_axis_angle(
                rigid_body.angular_velocity_ * (1.0F / angular_speed),
                angular_speed * delta_seconds);
            rigid_body.orientation_ =
                (rotation_delta * rigid_body.orientation_).normalized();
        }

        const float floor_height = settings_.ground_height + rigid_body.collision_radius_;
        if (rigid_body.position_.y < floor_height) {
            rigid_body.position_.y = floor_height;

            // Resolve the normal contact impulse first. Small downward speeds
            // are treated as resting support, avoiding tiny perpetual bounces.
            float normal_impulse_magnitude = 0.0F;
            if (rigid_body.linear_velocity_.y < 0.0F) {
                if (std::fabs(rigid_body.linear_velocity_.y) < 0.15F) {
                    normal_impulse_magnitude =
                        -rigid_body.linear_velocity_.y / rigid_body.inverse_mass_;
                    rigid_body.linear_velocity_.y = 0.0F;
                    rigid_body.grounded_ = true;
                } else {
                    normal_impulse_magnitude =
                        -(1.0F + rigid_body.restitution_) *
                        rigid_body.linear_velocity_.y / rigid_body.inverse_mass_;
                    rigid_body.linear_velocity_.y +=
                        normal_impulse_magnitude * rigid_body.inverse_mass_;
                }
            }

            // Coulomb friction acts at the sphere/plane contact point and
            // therefore changes both centre velocity and angular velocity.
            if (normal_impulse_magnitude > 0.0F) {
                const geometry::Vec3 ground_normal{0.0F, 1.0F, 0.0F};
                const geometry::Vec3 contact_offset{
                    0.0F, -rigid_body.collision_radius_, 0.0F
                };
                const geometry::Vec3 contact_velocity =
                    rigid_body.linear_velocity_ +
                    rigid_body.angular_velocity_.cross(contact_offset);
                const geometry::Vec3 tangent_velocity =
                    contact_velocity -
                    ground_normal * contact_velocity.dot(ground_normal);
                const float tangent_speed_squared =
                    tangent_velocity.dot(tangent_velocity);

                if (tangent_speed_squared > 1.0e-10F) {
                    const geometry::Vec3 tangent =
                        tangent_velocity * (1.0F / std::sqrt(tangent_speed_squared));
                    const geometry::Vec3 angular_arm =
                        angular_acceleration(rigid_body.orientation_,
                                             contact_offset.cross(tangent),
                                             rigid_body.principal_inertia_);
                    const float angular_effect =
                        tangent.dot(angular_arm.cross(contact_offset));
                    const float denominator =
                        rigid_body.inverse_mass_ + angular_effect;

                    if (denominator > 1.0e-8F) {
                        const float unconstrained_friction =
                            -contact_velocity.dot(tangent) / denominator;
                        const float friction_coefficient =
                            std::sqrt(rigid_body.friction_ * settings_.ground_friction);
                        const float maximum_friction =
                            normal_impulse_magnitude * friction_coefficient;
                        const float friction_impulse_magnitude = std::clamp(
                            unconstrained_friction,
                            -maximum_friction,
                            maximum_friction);
                        const geometry::Vec3 friction_impulse =
                            tangent * friction_impulse_magnitude;

                        rigid_body.linear_velocity_ =
                            rigid_body.linear_velocity_ +
                            friction_impulse * rigid_body.inverse_mass_;
                        rigid_body.angular_velocity_ =
                            rigid_body.angular_velocity_ +
                            angular_acceleration(rigid_body.orientation_,
                                                 contact_offset.cross(friction_impulse),
                                                 rigid_body.principal_inertia_);
                    }
                }
            }
        }

        rigid_body.accumulated_force_ = {};
        rigid_body.accumulated_torque_ = {};
    }

    resolve_body_collisions(delta_seconds);
}

void PhysicsWorld::resolve_body_collisions(float delta_seconds) {
    constexpr float position_slop = 1.0e-3F;
    constexpr float position_correction_percent = 0.8F;

    // Sweep-and-prune broad phase: sort sphere bounds on X, then only run
    // the narrow phase for pairs whose X intervals overlap.
    std::vector<std::size_t> sorted_body_indices(bodies_.size());
    for (std::size_t index = 0; index < sorted_body_indices.size(); ++index) {
        sorted_body_indices[index] = index;
    }
    std::sort(
        sorted_body_indices.begin(),
        sorted_body_indices.end(),
        [this](std::size_t lhs, std::size_t rhs) {
            const float lhs_min_x =
                std::min(bodies_[lhs].previous_position_.x, bodies_[lhs].position_.x) -
                bodies_[lhs].collision_radius_;
            const float rhs_min_x =
                std::min(bodies_[rhs].previous_position_.x, bodies_[rhs].position_.x) -
                bodies_[rhs].collision_radius_;
            return lhs_min_x == rhs_min_x ? lhs < rhs : lhs_min_x < rhs_min_x;
        });

    for (std::size_t sorted_first = 0; sorted_first < sorted_body_indices.size(); ++sorted_first) {
        auto& first = bodies_[sorted_body_indices[sorted_first]];
        const float first_max_x =
            std::max(first.previous_position_.x, first.position_.x) + first.collision_radius_;

        for (std::size_t sorted_second = sorted_first + 1U;
             sorted_second < sorted_body_indices.size(); ++sorted_second) {
            auto& second = bodies_[sorted_body_indices[sorted_second]];
            const float second_min_x =
                std::min(second.previous_position_.x, second.position_.x) - second.collision_radius_;
            if (second_min_x > first_max_x) {
                break;
            }

            const float radius_sum = first.collision_radius_ + second.collision_radius_;
            const float first_min_y =
                std::min(first.previous_position_.y, first.position_.y) - first.collision_radius_;
            const float first_max_y =
                std::max(first.previous_position_.y, first.position_.y) + first.collision_radius_;
            const float second_min_y =
                std::min(second.previous_position_.y, second.position_.y) - second.collision_radius_;
            const float second_max_y =
                std::max(second.previous_position_.y, second.position_.y) + second.collision_radius_;
            const float first_min_z =
                std::min(first.previous_position_.z, first.position_.z) - first.collision_radius_;
            const float first_max_z =
                std::max(first.previous_position_.z, first.position_.z) + first.collision_radius_;
            const float second_min_z =
                std::min(second.previous_position_.z, second.position_.z) - second.collision_radius_;
            const float second_max_z =
                std::max(second.previous_position_.z, second.position_.z) + second.collision_radius_;
            if (first_max_y < second_min_y || second_max_y < first_min_y ||
                first_max_z < second_min_z || second_max_z < first_min_z) {
                continue;
            }

            const geometry::Vec3 first_displacement =
                first.position_ - first.previous_position_;
            const geometry::Vec3 second_displacement =
                second.position_ - second.previous_position_;
            geometry::Vec3 separation = second.position_ - first.position_;
            float distance_squared = separation.dot(separation);
            bool swept_collision = false;
            float impact_fraction = 1.0F;

            if (distance_squared >= radius_sum * radius_sum) {
                // Solve |relative_start + relative_displacement * t|^2 = r^2.
                // This catches fast spheres that cross between fixed updates.
                const geometry::Vec3 relative_start =
                    second.previous_position_ - first.previous_position_;
                const geometry::Vec3 relative_displacement =
                    second_displacement - first_displacement;
                const float quadratic_a = relative_displacement.dot(relative_displacement);
                const float quadratic_b = 2.0F * relative_start.dot(relative_displacement);
                const float quadratic_c = relative_start.dot(relative_start) - radius_sum * radius_sum;
                const float discriminant =
                    quadratic_b * quadratic_b - 4.0F * quadratic_a * quadratic_c;

                if (quadratic_a <= 1.0e-8F || discriminant < 0.0F) {
                    continue;
                }

                const float impact_root =
                    (-quadratic_b - std::sqrt(discriminant)) / (2.0F * quadratic_a);
                if (impact_root < 0.0F || impact_root > 1.0F) {
                    continue;
                }

                impact_fraction = impact_root;
                swept_collision = true;
                first.position_ =
                    first.previous_position_ + first_displacement * impact_fraction;
                second.position_ =
                    second.previous_position_ + second_displacement * impact_fraction;
                separation = relative_start + relative_displacement * impact_fraction;
                distance_squared = separation.dot(separation);
            }

            const float distance = std::sqrt(distance_squared);
            const geometry::Vec3 normal = distance > 1.0e-6F
                ? separation * (1.0F / distance)
                : geometry::Vec3{1.0F, 0.0F, 0.0F};
            const float penetration = swept_collision ? 0.0F : radius_sum - distance;
            const geometry::Vec3 first_offset = normal * first.collision_radius_;
            const geometry::Vec3 second_offset = normal * -second.collision_radius_;
            const float inverse_mass_sum = first.inverse_mass_ + second.inverse_mass_;

            const geometry::Vec3 first_contact_velocity =
                first.linear_velocity_ + first.angular_velocity_.cross(first_offset);
            const geometry::Vec3 second_contact_velocity =
                second.linear_velocity_ + second.angular_velocity_.cross(second_offset);
            geometry::Vec3 relative_velocity = second_contact_velocity - first_contact_velocity;
            const float normal_speed = relative_velocity.dot(normal);
            float normal_impulse_magnitude = 0.0F;

            if (normal_speed < 0.0F) {
                const geometry::Vec3 first_normal_arm = first.is_static_
                    ? geometry::Vec3{}
                    : angular_acceleration(first.orientation_,
                                           first_offset.cross(normal),
                                           first.principal_inertia_);
                const geometry::Vec3 second_normal_arm = second.is_static_
                    ? geometry::Vec3{}
                    : angular_acceleration(second.orientation_,
                                           second_offset.cross(normal),
                                           second.principal_inertia_);
                const float angular_effect = normal.dot(
                    first_normal_arm.cross(first_offset) +
                    second_normal_arm.cross(second_offset));
                const float denominator = inverse_mass_sum + angular_effect;
                if (denominator > 1.0e-8F) {
                    const float restitution = std::min(first.restitution_, second.restitution_);
                    normal_impulse_magnitude =
                        -(1.0F + restitution) * normal_speed / denominator;
                    const geometry::Vec3 normal_impulse = normal * normal_impulse_magnitude;

                    first.linear_velocity_ =
                        first.linear_velocity_ - normal_impulse * first.inverse_mass_;
                    second.linear_velocity_ =
                        second.linear_velocity_ + normal_impulse * second.inverse_mass_;
                    if (!first.is_static_) {
                        first.angular_velocity_ =
                            first.angular_velocity_ -
                            angular_acceleration(first.orientation_,
                                                 first_offset.cross(normal_impulse),
                                                 first.principal_inertia_);
                    }
                    if (!second.is_static_) {
                        second.angular_velocity_ =
                            second.angular_velocity_ +
                            angular_acceleration(second.orientation_,
                                                 second_offset.cross(normal_impulse),
                                                 second.principal_inertia_);
                    }

                    const geometry::Vec3 first_after =
                        first.linear_velocity_ + first.angular_velocity_.cross(first_offset);
                    const geometry::Vec3 second_after =
                        second.linear_velocity_ + second.angular_velocity_.cross(second_offset);
                    relative_velocity = second_after - first_after;

                    const geometry::Vec3 tangent_velocity =
                        relative_velocity - normal * relative_velocity.dot(normal);
                    const float tangent_speed_squared = tangent_velocity.dot(tangent_velocity);
                    if (tangent_speed_squared > 1.0e-10F) {
                        const geometry::Vec3 tangent =
                            tangent_velocity * (1.0F / std::sqrt(tangent_speed_squared));
                        const geometry::Vec3 first_tangent_arm = first.is_static_
                            ? geometry::Vec3{}
                            : angular_acceleration(first.orientation_,
                                                   first_offset.cross(tangent),
                                                   first.principal_inertia_);
                        const geometry::Vec3 second_tangent_arm = second.is_static_
                            ? geometry::Vec3{}
                            : angular_acceleration(second.orientation_,
                                                   second_offset.cross(tangent),
                                                   second.principal_inertia_);
                        const float tangent_angular_effect = tangent.dot(
                            first_tangent_arm.cross(first_offset) +
                            second_tangent_arm.cross(second_offset));
                        const float tangent_denominator =
                            inverse_mass_sum + tangent_angular_effect;
                        if (tangent_denominator > 1.0e-8F) {
                            const float unconstrained_friction =
                                -relative_velocity.dot(tangent) / tangent_denominator;
                            const float friction_coefficient =
                                std::sqrt(first.friction_ * second.friction_);
                            const float maximum_friction =
                                normal_impulse_magnitude * friction_coefficient;
                            const float friction_impulse_magnitude = std::clamp(
                                unconstrained_friction,
                                -maximum_friction,
                                maximum_friction);
                            const geometry::Vec3 friction_impulse =
                                tangent * friction_impulse_magnitude;

                            first.linear_velocity_ =
                                first.linear_velocity_ - friction_impulse * first.inverse_mass_;
                            second.linear_velocity_ =
                                second.linear_velocity_ + friction_impulse * second.inverse_mass_;
                            if (!first.is_static_) {
                                first.angular_velocity_ =
                                    first.angular_velocity_ -
                                    angular_acceleration(first.orientation_,
                                                         first_offset.cross(friction_impulse),
                                                         first.principal_inertia_);
                            }
                            if (!second.is_static_) {
                                second.angular_velocity_ =
                                    second.angular_velocity_ +
                                    angular_acceleration(second.orientation_,
                                                         second_offset.cross(friction_impulse),
                                                         second.principal_inertia_);
                            }
                        }
                    }
                }
            }

            const float correction_depth =
                std::max(penetration - position_slop, 0.0F);
            if (correction_depth > 0.0F && inverse_mass_sum > 0.0F) {
                const geometry::Vec3 correction =
                    normal * (correction_depth * position_correction_percent /
                              inverse_mass_sum);
                first.position_ =
                    first.position_ - correction * first.inverse_mass_;
                second.position_ =
                    second.position_ + correction * second.inverse_mass_;
            }

            if (swept_collision) {
                const float remaining_seconds =
                    delta_seconds * (1.0F - impact_fraction);
                if (!first.is_static_) {
                    first.position_ =
                        first.position_ + first.linear_velocity_ * remaining_seconds;
                }
                if (!second.is_static_) {
                    second.position_ =
                        second.position_ + second.linear_velocity_ * remaining_seconds;
                }
            }
        }
    }
}

} // namespace shellshock::physics
