#include "shellshock/physics/buoyancy.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {

using shellshock::geometry::Vec3;
using shellshock::physics::BuoyancyController;
using shellshock::physics::PhysicsSettings;
using shellshock::physics::PhysicsWorld;
using shellshock::physics::RigidBodyDesc;
using shellshock::physics::WaterEnvironment;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float lhs, float rhs, float tolerance = 1.0e-4F) {
    return std::fabs(lhs - rhs) <= tolerance;
}

PhysicsWorld make_world(Vec3 gravity = {0.0F, -9.81F, 0.0F}) {
    PhysicsSettings settings;
    settings.gravity = gravity;
    settings.ground_height = -100.0F;
    return PhysicsWorld{settings};
}

RigidBodyDesc make_boat_body() {
    RigidBodyDesc body;
    body.position = {0.0F, 0.0F, 0.0F};
    body.mass = 100.0F;
    body.collision_radius = 0.5F;
    body.principal_inertia = {20.0F, 30.0F, 20.0F};
    body.linear_damping = 0.0F;
    body.angular_damping = 0.0F;
    body.drag_coefficient = 0.0F;
    return body;
}

void test_sphere_submersion_volume_matches_half_and_full_cases() {
    auto world = make_world();
    auto body = make_boat_body();
    const auto id = world.add_body(body);

    WaterEnvironment water;
    water.surface_height = 0.0F;
    water.linear_drag_coefficient = 0.0F;
    water.angular_drag_coefficient = 0.0F;
    BuoyancyController buoyancy{world, id, water};

    buoyancy.update(1.0F / 120.0F);
    expect(near(buoyancy.state().submersion_fraction, 0.5F) &&
               near(buoyancy.state().displaced_volume, 0.2617994F),
           "sphere centered at the waterline displaces half its volume");

    water.surface_height = 1.0F;
    buoyancy.set_water_environment(water);
    buoyancy.update(1.0F / 120.0F);
    expect(near(buoyancy.state().submersion_fraction, 1.0F),
           "fully submerged sphere displaces its complete volume");
}

void test_dry_body_receives_no_buoyant_force() {
    auto world = make_world();
    auto body = make_boat_body();
    body.position.y = 2.0F;
    const auto id = world.add_body(body);
    BuoyancyController buoyancy{world, id};

    buoyancy.update(1.0F / 120.0F);
    expect(near(buoyancy.state().submersion_fraction, 0.0F) &&
               near(buoyancy.state().buoyant_force_newtons, 0.0F),
           "body above the water surface receives no buoyancy");
}

void test_buoyancy_pushes_submerged_body_toward_surface() {
    constexpr float delta = 1.0F / 120.0F;
    auto world = make_world();
    auto body = make_boat_body();
    body.position.y = -0.2F;
    const auto id = world.add_body(body);

    WaterEnvironment water;
    water.surface_height = 0.0F;
    water.linear_drag_coefficient = 0.0F;
    water.angular_drag_coefficient = 0.0F;
    BuoyancyController buoyancy{world, id, water};

    for (int frame = 0; frame < 120; ++frame) {
        buoyancy.update(delta);
        (void)world.step(delta);
    }

    expect(world.body(id).position().y > -0.2F &&
               world.body(id).linear_velocity().y > 0.0F,
           "net buoyancy moves a submerged low-density body upward");
}

void test_water_current_drag_reduces_relative_velocity() {
    constexpr float delta = 1.0F / 120.0F;
    auto world = make_world({});
    auto body = make_boat_body();
    body.linear_velocity = {10.0F, 0.0F, 0.0F};
    const auto id = world.add_body(body);

    WaterEnvironment water;
    water.surface_height = 1.0F;
    water.flow_velocity = {2.0F, 0.0F, 0.0F};
    water.linear_drag_coefficient = 500.0F;
    water.angular_drag_coefficient = 0.0F;
    BuoyancyController buoyancy{world, id, water};

    for (int frame = 0; frame < 24; ++frame) {
        buoyancy.update(delta);
        (void)world.step(delta);
    }

    expect(world.body(id).linear_velocity().x < 10.0F,
           "water drag reduces velocity relative to flowing water");
}

void test_buoyancy_validates_water_and_delta() {
    auto world = make_world();
    const auto id = world.add_body(make_boat_body());

    WaterEnvironment invalid;
    invalid.density = -1.0F;
    bool rejected_density = false;
    try {
        BuoyancyController buoyancy{world, id, invalid};
        (void)buoyancy;
    } catch (const std::invalid_argument&) {
        rejected_density = true;
    }
    expect(rejected_density, "negative water density is rejected");

    BuoyancyController buoyancy{world, id};
    bool rejected_delta = false;
    try {
        buoyancy.update(0.0F);
    } catch (const std::invalid_argument&) {
        rejected_delta = true;
    }
    expect(rejected_delta, "non-positive buoyancy update delta is rejected");
}

} // namespace

int main() {
    test_sphere_submersion_volume_matches_half_and_full_cases();
    test_dry_body_receives_no_buoyant_force();
    test_buoyancy_pushes_submerged_body_toward_surface();
    test_water_current_drag_reduces_relative_velocity();
    test_buoyancy_validates_water_and_delta();

    std::cout << "All ShellShock buoyancy tests passed.\n";
    return EXIT_SUCCESS;
}
