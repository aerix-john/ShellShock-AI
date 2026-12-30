#include "shellshock/geometry/quaternion.hpp"
#include "shellshock/physics/physics_world.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace {

using shellshock::geometry::Quaternion;
using shellshock::geometry::Vec3;
using shellshock::physics::PhysicsSettings;
using shellshock::physics::PhysicsWorld;
using shellshock::physics::RigidBodyDesc;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float lhs, float rhs, float tolerance = 1.0e-3F) {
    return std::fabs(lhs - rhs) <= tolerance;
}

RigidBodyDesc low_drag_body() {
    RigidBodyDesc description;
    description.drag_coefficient = 0.0F;
    description.linear_damping = 0.0F;
    description.angular_damping = 0.0F;
    return description;
}

void test_fixed_timestep_and_gravity() {
    PhysicsSettings settings;
    settings.ground_height = -1000.0F;
    PhysicsWorld world{settings};

    auto description = low_drag_body();
    description.position = {0.0F, 10.0F, 0.0F};
    const auto id = world.add_body(description);

    for (int frame = 0; frame < 120; ++frame) {
        expect(world.step(1.0F / 120.0F) == 1U, "one fixed step per 120 Hz frame");
    }

    expect(near(world.body(id).linear_velocity().y, -9.81F, 2.0e-3F),
           "gravity integrates velocity");
    expect(near(world.body(id).position().y, 5.0541F, 2.0e-2F),
           "semi-implicit integration updates position");
}

void test_force_and_impulse() {
    PhysicsSettings settings;
    settings.gravity = {};
    settings.ground_height = -1000.0F;
    PhysicsWorld world{settings};

    auto description = low_drag_body();
    description.mass = 2.0F;
    const auto id = world.add_body(description);

    world.apply_force(id, {4.0F, 0.0F, 0.0F});
    (void)world.step(settings.fixed_delta_seconds);
    expect(near(world.body(id).linear_velocity().x, 1.0F / 60.0F),
           "force is scaled by inverse mass");

    (void)world.step(settings.fixed_delta_seconds);
    expect(near(world.body(id).linear_velocity().x, 1.0F / 60.0F),
           "accumulated force clears after a simulation step");

    world.apply_impulse(id, {2.0F, 0.0F, 0.0F});
    expect(near(world.body(id).linear_velocity().x, 1.0F + 1.0F / 60.0F),
           "impulse changes velocity immediately");
}

void test_aerodynamic_drag() {
    PhysicsSettings settings;
    settings.gravity = {};
    settings.ground_height = -1000.0F;
    PhysicsWorld world{settings};

    RigidBodyDesc description;
    description.linear_velocity = {20.0F, 0.0F, 0.0F};
    description.drag_coefficient = 1.0F;
    description.frontal_area = 2.0F;
    description.linear_damping = 0.0F;
    const auto id = world.add_body(description);

    for (int frame = 0; frame < 120; ++frame) {
        (void)world.step(settings.fixed_delta_seconds);
    }

    expect(world.body(id).linear_velocity().x > 0.0F,
           "drag does not reverse a moving body");
    expect(world.body(id).linear_velocity().x < 20.0F,
           "quadratic aerodynamic drag reduces speed");
}

void test_ground_impact_and_restitution() {
    PhysicsSettings settings;
    settings.gravity = {};
    settings.ground_friction = 0.0F;
    PhysicsWorld world{settings};

    auto description = low_drag_body();
    description.position = {0.0F, 0.6F, 0.0F};
    description.linear_velocity = {0.0F, -5.0F, 0.0F};
    description.restitution = 0.5F;
    description.collision_radius = 0.5F;
    const auto id = world.add_body(description);

    for (int frame = 0; frame < 30; ++frame) {
        (void)world.step(settings.fixed_delta_seconds);
    }

    expect(world.body(id).position().y >= 0.5F,
           "ground collision prevents sphere penetration");
    expect(world.body(id).linear_velocity().y > 0.0F,
           "restitution produces a bounce after impact");
}

void test_resting_contact_and_friction() {
    PhysicsSettings settings;
    settings.ground_friction = 10.0F;
    PhysicsWorld world{settings};

    auto description = low_drag_body();
    description.position = {0.0F, 0.5F, 0.0F};
    description.linear_velocity = {4.0F, 0.0F, 0.0F};
    description.collision_radius = 0.5F;
    description.restitution = 0.0F;
    const auto id = world.add_body(description);

    for (int frame = 0; frame < 360; ++frame) {
        (void)world.step(1.0F / 120.0F);
    }

    expect(near(world.body(id).position().y, 0.5F),
           "resting body remains above the ground plane");
    expect(world.body(id).is_grounded(), "resting contact is reported");
    expect(near(world.body(id).linear_velocity().y, 0.0F),
           "resting body has no vertical velocity");
    expect(world.body(id).linear_velocity().x < 4.0F,
           "ground friction reduces horizontal speed");
}

void test_ground_friction_transitions_sliding_into_rolling() {
    PhysicsSettings settings;
    settings.ground_friction = 0.8F;
    PhysicsWorld world{settings};

    auto description = low_drag_body();
    description.position = {0.0F, 0.5F, 0.0F};
    description.linear_velocity = {4.0F, 0.0F, 0.0F};
    description.collision_radius = 0.5F;
    description.restitution = 0.0F;
    description.friction = 0.8F;
    const auto id = world.add_body(description);

    for (int frame = 0; frame < 120; ++frame) {
        (void)world.step(settings.fixed_delta_seconds);
    }

    const Vec3 contact_offset{0.0F, -0.5F, 0.0F};
    const Vec3 contact_velocity =
        world.body(id).linear_velocity() +
        world.body(id).angular_velocity().cross(contact_offset);

    expect(world.body(id).linear_velocity().x < 4.0F,
           "ground friction reduces sliding speed");
    expect(world.body(id).angular_velocity().z < 0.0F,
           "ground friction spins the body in the rolling direction");
    expect(std::fabs(contact_velocity.x) < 0.1F,
           "static friction approaches a no-slip rolling contact");
}

void test_render_transform_interpolates_position_and_rotation() {
    PhysicsSettings settings;
    settings.gravity = {};
    settings.ground_height = -1000.0F;
    settings.fixed_delta_seconds = 0.1F;
    settings.max_frame_delta_seconds = 0.25F;
    PhysicsWorld world{settings};

    auto description = low_drag_body();
    description.position = {0.0F, 10.0F, 0.0F};
    description.linear_velocity = {10.0F, 0.0F, 0.0F};
    description.angular_velocity = {0.0F, 0.0F, 1.0F};
    description.principal_inertia = {1.0F, 1.0F, 1.0F};
    const auto id = world.add_body(description);

    (void)world.step(0.15F);
    const auto interpolated = world.interpolated_transform(id);

    expect(near(world.interpolation_alpha(), 0.5F),
           "remainder produces half-step interpolation alpha");
    expect(near(world.body(id).position().x, 1.0F) &&
               near(interpolated.position.x, 0.5F),
           "render position interpolates between fixed simulation states");

    const Vec3 rendered_forward =
        interpolated.orientation.rotate({1.0F, 0.0F, 0.0F});
    expect(near(rendered_forward.y, std::sin(0.05F), 1.0e-4F),
           "render orientation uses quaternion spherical interpolation");
}

void test_quaternion_slerp_uses_shortest_path() {
    const Quaternion identity{};
    const Quaternion same_orientation{-1.0F, 0.0F, 0.0F, 0.0F};
    const Quaternion halfway = Quaternion::slerp(identity, same_orientation, 0.5F);
    expect(near(std::fabs(halfway.w), 1.0F) &&
               near(halfway.length(), 1.0F),
           "equivalent quaternion signs interpolate along the shortest path");
}

void test_fixed_step_determinism() {
    PhysicsSettings settings;
    settings.ground_height = -1000.0F;
    PhysicsWorld single_frame{settings};
    PhysicsWorld split_frames{settings};

    auto description = low_drag_body();
    description.position = {0.0F, 5.0F, 0.0F};
    const auto a = single_frame.add_body(description);
    const auto b = split_frames.add_body(description);

    expect(single_frame.step(1.0F / 60.0F) == 2U,
           "60 Hz frame is split into two 120 Hz simulation steps");
    (void)split_frames.step(1.0F / 120.0F);
    (void)split_frames.step(1.0F / 120.0F);

    expect(single_frame.body(a).position() == split_frames.body(b).position(),
           "fixed timestep gives matching positions across render rates");
    expect(single_frame.body(a).linear_velocity() ==
               split_frames.body(b).linear_velocity(),
           "fixed timestep gives matching velocities across render rates");
}

void test_quaternion_rotation() {
    const Quaternion quarter_turn = Quaternion::from_axis_angle(
        {0.0F, 1.0F, 0.0F}, 1.57079632679F);
    const Vec3 rotated = quarter_turn.rotate({1.0F, 0.0F, 0.0F});
    expect(near(rotated.x, 0.0F) && near(rotated.z, -1.0F),
           "quaternion rotates vectors around an arbitrary axis");
    expect(near(quarter_turn.normalized().length(), 1.0F),
           "quaternion normalization preserves unit length");
}

void test_torque_and_angular_impulse() {
    PhysicsSettings settings;
    settings.gravity = {};
    settings.ground_height = -1000.0F;
    PhysicsWorld world{settings};

    auto description = low_drag_body();
    description.principal_inertia = {2.0F, 2.0F, 2.0F};
    const auto id = world.add_body(description);

    world.apply_torque(id, {0.0F, 0.0F, 4.0F});
    (void)world.step(settings.fixed_delta_seconds);
    expect(near(world.body(id).angular_velocity().z, 1.0F / 60.0F),
           "torque produces angular acceleration using inertia");

    world.apply_angular_impulse(id, {0.0F, 0.0F, 2.0F});
    expect(near(world.body(id).angular_velocity().z, 1.0F + 1.0F / 60.0F),
           "angular impulse changes angular velocity immediately");
}

void test_off_center_force_creates_torque() {
    PhysicsSettings settings;
    settings.gravity = {};
    settings.ground_height = -1000.0F;
    PhysicsWorld world{settings};

    auto description = low_drag_body();
    description.principal_inertia = {2.0F, 2.0F, 2.0F};
    const auto id = world.add_body(description);

    world.apply_force_at_point(id, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F});
    (void)world.step(settings.fixed_delta_seconds);

    expect(near(world.body(id).angular_velocity().z, -1.0F / 240.0F),
           "off-centre force produces torque through the lever arm");
    expect(world.body(id).linear_velocity().x > 0.0F,
           "off-centre force also translates the centre of mass");
}

void test_sphere_collision_and_restitution() {
    PhysicsSettings settings;
    settings.gravity = {};
    settings.ground_height = -1000.0F;
    PhysicsWorld world{settings};

    auto first_desc = low_drag_body();
    first_desc.position = {-0.505F, 0.0F, 0.0F};
    first_desc.linear_velocity = {1.0F, 0.0F, 0.0F};
    first_desc.collision_radius = 0.5F;
    first_desc.restitution = 1.0F;
    first_desc.friction = 0.0F;
    const auto first = world.add_body(first_desc);

    auto second_desc = first_desc;
    second_desc.position = {0.505F, 0.0F, 0.0F};
    second_desc.linear_velocity = {-1.0F, 0.0F, 0.0F};
    const auto second = world.add_body(second_desc);

    (void)world.step(settings.fixed_delta_seconds);

    expect(world.body(first).linear_velocity().x < 0.0F,
           "sphere collision reverses the first body's velocity");
    expect(world.body(second).linear_velocity().x > 0.0F,
           "sphere collision reverses the second body's velocity");
    const float distance =
        (world.body(second).position() - world.body(first).position()).length();
    expect(distance >= 0.996F, "collision correction reduces sphere penetration");
}

void test_sphere_contact_friction() {
    PhysicsSettings settings;
    settings.gravity = {};
    settings.ground_height = -1000.0F;
    PhysicsWorld world{settings};

    auto first_desc = low_drag_body();
    first_desc.position = {-0.49F, 0.0F, 0.0F};
    first_desc.linear_velocity = {1.0F, 0.0F, 0.0F};
    first_desc.collision_radius = 0.5F;
    first_desc.restitution = 0.0F;
    first_desc.friction = 0.8F;
    const auto first = world.add_body(first_desc);

    auto second_desc = first_desc;
    second_desc.position = {0.49F, 0.0F, 0.0F};
    second_desc.linear_velocity = {-1.0F, 0.0F, 2.0F};
    const auto second = world.add_body(second_desc);

    (void)world.step(settings.fixed_delta_seconds);

    const float relative_tangent_speed = std::fabs(
        world.body(second).linear_velocity().z -
        world.body(first).linear_velocity().z);
    expect(relative_tangent_speed < 2.0F,
           "contact friction reduces tangential relative motion");
    expect(world.body(first).angular_velocity().y != 0.0F ||
               world.body(second).angular_velocity().y != 0.0F,
           "friction impulse can generate body spin");
}

void test_non_colliding_bodies_remain_independent() {
    PhysicsSettings settings;
    settings.gravity = {};
    settings.ground_height = -1000.0F;
    PhysicsWorld world{settings};

    auto description = low_drag_body();
    description.position = {-5.0F, 0.0F, 0.0F};
    const auto first = world.add_body(description);
    description.position = {5.0F, 0.0F, 0.0F};
    const auto second = world.add_body(description);

    (void)world.step(settings.fixed_delta_seconds);
    expect(world.body(first).position().x < 0.0F &&
               world.body(second).position().x > 0.0F,
           "separated bodies do not influence one another");
}

void test_continuous_collision_prevents_tunneling() {
    PhysicsSettings settings;
    settings.gravity = {};
    settings.ground_height = -1000.0F;
    PhysicsWorld world{settings};

    auto first_description = low_drag_body();
    first_description.position = {-6.0F, 0.0F, 0.0F};
    first_description.linear_velocity = {900.0F, 0.0F, 0.0F};
    first_description.collision_radius = 0.5F;
    first_description.restitution = 1.0F;
    first_description.friction = 0.0F;
    const auto first = world.add_body(first_description);

    auto second_description = first_description;
    second_description.position = {6.0F, 0.0F, 0.0F};
    second_description.linear_velocity = {-900.0F, 0.0F, 0.0F};
    const auto second = world.add_body(second_description);

    (void)world.step(settings.fixed_delta_seconds);

    expect(world.body(first).linear_velocity().x < 0.0F &&
               world.body(second).linear_velocity().x > 0.0F,
           "swept collision catches bodies that cross within one fixed step");
    expect(world.body(first).position().x < world.body(second).position().x,
           "continuous collision keeps bodies on their correct sides after impact");
}

void test_sweep_and_prune_sparse_scene() {
    PhysicsSettings settings;
    settings.gravity = {};
    settings.ground_height = -1000.0F;
    PhysicsWorld world{settings};

    constexpr std::size_t body_count = 128U;
    for (std::size_t index = 0; index < body_count; ++index) {
        auto description = low_drag_body();
        description.position = {static_cast<float>(index) * 2.0F, 5.0F, 0.0F};
        (void)world.add_body(description);
    }

    (void)world.step(settings.fixed_delta_seconds);
    expect(near(world.body(0U).position().x, 0.0F) &&
               near(world.body(127U).position().x, 254.0F),
           "sweep-and-prune preserves independent sparse bodies");
}

void test_static_body_is_immovable_and_collidable() {
    PhysicsSettings settings;
    settings.gravity = {};
    settings.ground_height = -1000.0F;
    PhysicsWorld world{settings};

    auto moving_description = low_drag_body();
    moving_description.position = {-0.5025F, 0.0F, 0.0F};
    moving_description.linear_velocity = {1.0F, 0.0F, 0.0F};
    moving_description.collision_radius = 0.5F;
    moving_description.restitution = 1.0F;
    moving_description.friction = 0.0F;
    const auto moving = world.add_body(moving_description);

    auto obstacle_description = low_drag_body();
    obstacle_description.position = {0.5025F, 0.0F, 0.0F};
    obstacle_description.collision_radius = 0.5F;
    obstacle_description.restitution = 1.0F;
    obstacle_description.friction = 0.0F;
    obstacle_description.is_static = true;
    obstacle_description.linear_velocity = {50.0F, 0.0F, 0.0F};
    const auto obstacle = world.add_body(obstacle_description);

    (void)world.step(settings.fixed_delta_seconds);
    world.apply_impulse(obstacle, {100.0F, 0.0F, 0.0F});

    expect(world.body(moving).linear_velocity().x < 0.0F,
           "dynamic body bounces away from a static obstacle");
    expect(near(world.body(obstacle).position().x, 0.5025F) &&
               near(world.body(obstacle).linear_velocity().x, 0.0F),
           "static obstacle does not move or accept impulses");
    expect(world.body(obstacle).is_static() && std::isinf(world.body(obstacle).mass()),
           "static body reports immovable mass semantics");
}

void test_static_body_ignores_gravity() {
    PhysicsWorld world;
    auto description = low_drag_body();
    description.position = {0.0F, 10.0F, 0.0F};
    description.is_static = true;
    const auto id = world.add_body(description);

    (void)world.step(1.0F / 60.0F);
    expect(near(world.body(id).position().y, 10.0F) &&
               near(world.body(id).linear_velocity().y, 0.0F),
           "static body is unaffected by gravity");
}

void test_gyroscopic_precession_for_asymmetric_body() {
    PhysicsSettings settings;
    settings.gravity = {};
    settings.ground_height = -1000.0F;
    PhysicsWorld world{settings};

    auto description = low_drag_body();
    description.principal_inertia = {1.0F, 2.0F, 3.0F};
    description.angular_velocity = {1.0F, 1.0F, 0.0F};
    const auto id = world.add_body(description);

    (void)world.step(settings.fixed_delta_seconds);

    expect(near(world.body(id).angular_velocity().z, -1.0F / 360.0F, 1.0e-5F),
           "asymmetric spinning body develops gyroscopic precession");
}

void test_inertia_validation() {
    bool rejected = false;
    try {
        PhysicsWorld world;
        auto description = low_drag_body();
        description.principal_inertia = {1.0F, 0.0F, 1.0F};
        (void)world.add_body(description);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    expect(rejected, "partially specified zero inertia is rejected");
}

void test_invalid_input_is_rejected() {
    bool rejected_mass = false;
    try {
        PhysicsWorld world;
        auto description = low_drag_body();
        description.mass = 0.0F;
        (void)world.add_body(description);
    } catch (const std::invalid_argument&) {
        rejected_mass = true;
    }
    expect(rejected_mass, "zero mass is rejected");

    bool rejected_delta = false;
    try {
        PhysicsWorld world;
        (void)world.step(-0.1F);
    } catch (const std::invalid_argument&) {
        rejected_delta = true;
    }
    expect(rejected_delta, "negative frame delta is rejected");
}

} // namespace

int main() {
    test_fixed_timestep_and_gravity();
    test_force_and_impulse();
    test_aerodynamic_drag();
    test_ground_impact_and_restitution();
    test_resting_contact_and_friction();
    test_ground_friction_transitions_sliding_into_rolling();
    test_fixed_step_determinism();
    test_render_transform_interpolates_position_and_rotation();
    test_quaternion_slerp_uses_shortest_path();
    test_quaternion_rotation();
    test_torque_and_angular_impulse();
    test_off_center_force_creates_torque();
    test_sphere_collision_and_restitution();
    test_sphere_contact_friction();
    test_non_colliding_bodies_remain_independent();
    test_gyroscopic_precession_for_asymmetric_body();
    test_continuous_collision_prevents_tunneling();
    test_sweep_and_prune_sparse_scene();
    test_static_body_is_immovable_and_collidable();
    test_static_body_ignores_gravity();
    test_inertia_validation();
    test_invalid_input_is_rejected();

    std::cout << "All ShellShock physics tests passed.\n";
    return EXIT_SUCCESS;
}
