#include "shellshock/gameplay/vehicle_catalog.hpp"

#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace {

using namespace shellshock::gameplay;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void test_catalog_contains_all_uploaded_car_entries() {
    const auto catalog = make_default_vehicle_catalog();
    expect(catalog.size() == 10U,
           "vehicle catalogue contains all eight GLBs and both archive vehicles");

    std::size_t glb_count = 0U;
    std::size_t export_required_count = 0U;
    std::size_t license_review_count = 0U;
    for (const auto& definition : catalog) {
        expect(!definition.id.empty() && !definition.display_name.empty(),
               "every car has a stable ID and display name");
        if (definition.asset_status == VehicleAssetStatus::LocalGlbReadyToImport) {
            ++glb_count;
            expect(!definition.cooked_mesh_path.empty(),
                   "GLB catalogue entries point to their converted mesh package");
        } else if (definition.asset_status == VehicleAssetStatus::BlenderExportRequired) {
            ++export_required_count;
            expect(definition.attribution.find("zenox3d") != std::string_view::npos,
                   "La Ferrari entry preserves the source attribution");
        } else if (definition.asset_status ==
                   VehicleAssetStatus::ExportAndLicenseReviewRequired) {
            ++license_review_count;
            expect(definition.attribution.find("Bob Kimani") != std::string_view::npos,
                   "Bugatti entry preserves the author credit request");
        }
    }
    expect(glb_count == 8U &&
               export_required_count == 1U &&
               license_review_count == 1U,
           "catalogue distinguishes importable GLBs from archive-only assets");
}

void test_catalog_lookup_returns_requested_vehicle() {
    const auto& vehicle = find_vehicle_definition("jdm-tuner-sports-car");
    expect(vehicle.display_name == "JDM Tuner",
           "vehicle lookup returns the selected car definition");

    bool rejected = false;
    try {
        (void)find_vehicle_definition("unknown-vehicle");
    } catch (const std::out_of_range&) {
        rejected = true;
    }
    expect(rejected, "unknown vehicle IDs are rejected");
}

void test_vehicle_chassis_and_four_wheel_layouts_are_created() {
    const auto& vehicle = find_vehicle_definition("red-sports-car");
    const auto body = make_vehicle_body_description(
        vehicle,
        {12.0F, 1.0F, -24.0F});
    expect(body.position.x == 12.0F &&
               body.position.y == 1.0F &&
               body.mass > 0.0F &&
               body.principal_inertia.x > 0.0F &&
               body.principal_inertia.y > 0.0F &&
               body.principal_inertia.z > 0.0F,
           "vehicle chassis factory creates a six-DOF body with plausible inertia");

    const auto wheels = make_vehicle_wheel_definitions(vehicle);
    expect(wheels.size() == 4U &&
               wheels[0U].steerable &&
               wheels[1U].steerable &&
               !wheels[2U].steerable &&
               !wheels[3U].steerable,
           "vehicle wheel factory creates two steering front wheels and two rear wheels");
    expect(!wheels[0U].driven && wheels[2U].driven &&
               wheels[3U].driven,
           "rear-wheel-drive vehicles power the rear axle");
    expect(wheels[2U].handbrake_capable &&
               wheels[3U].handbrake_capable,
           "rear wheels support handbrake input");
}

void test_drive_layout_and_tuning_differ_between_car_classes() {
    const auto& electric = find_vehicle_definition("white-electric-car");
    const auto& sedan = find_vehicle_definition("realistic-modern-car");
    const auto& tuner = find_vehicle_definition("jdm-tuner-sports-car");

    const auto electric_wheels = make_vehicle_wheel_definitions(electric);
    const auto sedan_wheels = make_vehicle_wheel_definitions(sedan);
    expect(electric_wheels[0U].driven && electric_wheels[2U].driven,
           "electric all-wheel-drive preset powers both axles");
    expect(sedan_wheels[0U].driven && !sedan_wheels[2U].driven,
           "front-wheel-drive preset powers only the front axle");
    expect(tuner.tire_friction > sedan.tire_friction &&
               tuner.spring_rate_n_per_m > sedan.spring_rate_n_per_m,
           "car classes have distinct grip and suspension tuning presets");
}

void test_vehicle_arcade_tuning_uses_drive_layout_and_class_presets() {
    const auto& electric = find_vehicle_definition("white-electric-car");
    const auto& modern = find_vehicle_definition("realistic-modern-car");
    const auto electric_tuning = make_vehicle_arcade_tuning(electric);
    const auto modern_tuning = make_vehicle_arcade_tuning(modern);

    expect(electric_tuning.maximum_forward_force >
               modern_tuning.maximum_forward_force,
           "all-wheel-drive vehicle receives force from four powered wheels");
    expect(electric_tuning.maximum_brake_force > 0.0F &&
               modern_tuning.maximum_forward_speed > 0.0F &&
               modern_tuning.maximum_reverse_speed > 0.0F,
           "arcade controller tuning includes braking and speed limits");
}

void test_vehicle_factories_reject_invalid_spawn_positions() {
    const auto& vehicle = find_vehicle_definition("luxury-coupe");
    bool rejected = false;
    try {
        (void)make_vehicle_body_description(
            vehicle,
            {std::numeric_limits<float>::quiet_NaN(), 0.0F, 0.0F});
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    expect(rejected, "vehicle chassis factory rejects non-finite spawn positions");
}

} // namespace

int main() {
    test_catalog_contains_all_uploaded_car_entries();
    test_catalog_lookup_returns_requested_vehicle();
    test_vehicle_chassis_and_four_wheel_layouts_are_created();
    test_drive_layout_and_tuning_differ_between_car_classes();
    test_vehicle_arcade_tuning_uses_drive_layout_and_class_presets();
    test_vehicle_factories_reject_invalid_spawn_positions();
    std::cout << "All ShellShock vehicle-catalog tests passed.\n";
    return EXIT_SUCCESS;
}
