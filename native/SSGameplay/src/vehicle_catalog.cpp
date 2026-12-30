#include "shellshock/gameplay/vehicle_catalog.hpp"
#include "shellshock/renderer/mesh_package.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace shellshock::gameplay {
namespace {

constexpr std::array<VehicleDefinition, 10U> definitions{{
    {
        "white-electric-car",
        "Electric Commuter",
        "white-electric-car.glb",
        "white-electric-car/vehicle.ssmesh",
        "white-electric-car/material.json",
        "User-supplied GLB; source licence not included.",
        "Keep source local until its licence is confirmed.",
        VehicleAssetStatus::LocalGlbReadyToImport,
        VehicleDriveLayout::AllWheelDrive,
        2.2F, 1980.0F, 2.85F, 1.66F, 0.35F, 0.68F,
        0.44F, 31000.0F, 4700.0F, 1.10F, 2850.0F, 4400.0F,
        9500.0F, 0.52F, 52.0F, 17.0F
    },
    {
        "cyberpunk-sports-car",
        "Cyberpunk Sports Coupe",
        "cyberpunk-sports-car.glb",
        "cyberpunk-sports-car/vehicle.ssmesh",
        "cyberpunk-sports-car/material.json",
        "User-supplied GLB; source licence not included.",
        "Keep source local until its licence is confirmed.",
        VehicleAssetStatus::LocalGlbReadyToImport,
        VehicleDriveLayout::AllWheelDrive,
        2.2F, 1640.0F, 2.62F, 1.68F, 0.34F, 0.66F,
        0.39F, 39000.0F, 5200.0F, 1.22F, 3900.0F, 4700.0F,
        11000.0F, 0.55F, 68.0F, 20.0F
    },
    {
        "luxury-coupe",
        "Luxury GT Coupe",
        "luxury-coupe.glb",
        "luxury-coupe/vehicle.ssmesh",
        "luxury-coupe/material.json",
        "User-supplied GLB; source licence not included.",
        "Keep source local until its licence is confirmed.",
        VehicleAssetStatus::LocalGlbReadyToImport,
        VehicleDriveLayout::RearWheelDrive,
        2.2F, 1810.0F, 2.78F, 1.66F, 0.35F, 0.68F,
        0.45F, 33000.0F, 4900.0F, 1.14F, 3400.0F, 4550.0F,
        9800.0F, 0.50F, 62.0F, 18.0F
    },
    {
        "jdm-tuner-sports-car",
        "JDM Tuner",
        "jdm-tuner-sports-car.glb",
        "jdm-tuner-sports-car/vehicle.ssmesh",
        "jdm-tuner-sports-car/material.json",
        "User-supplied GLB; source licence not included.",
        "Keep source local until its licence is confirmed.",
        VehicleAssetStatus::LocalGlbReadyToImport,
        VehicleDriveLayout::RearWheelDrive,
        2.2F, 1490.0F, 2.58F, 1.64F, 0.34F, 0.64F,
        0.38F, 37000.0F, 5000.0F, 1.20F, 3600.0F, 4300.0F,
        10500.0F, 0.60F, 64.0F, 19.0F
    },
    {
        "1960s-fastback-coupe",
        "Classic Fastback",
        "1960s-fastback-coupe.glb",
        "1960s-fastback-coupe/vehicle.ssmesh",
        "1960s-fastback-coupe/material.json",
        "User-supplied GLB; source licence not included.",
        "Keep source local until its licence is confirmed.",
        VehicleAssetStatus::LocalGlbReadyToImport,
        VehicleDriveLayout::RearWheelDrive,
        2.2F, 1700.0F, 2.72F, 1.62F, 0.36F, 0.70F,
        0.48F, 27000.0F, 3900.0F, 0.98F, 3150.0F, 4300.0F,
        8200.0F, 0.43F, 53.0F, 18.0F
    },
    {
        "red-sports-car",
        "Red Sports Coupe",
        "red-sports-car.glb",
        "red-sports-car/vehicle.ssmesh",
        "red-sports-car/material.json",
        "User-supplied GLB; source licence not included.",
        "Keep source local until its licence is confirmed.",
        VehicleAssetStatus::LocalGlbReadyToImport,
        VehicleDriveLayout::RearWheelDrive,
        2.2F, 1460.0F, 2.58F, 1.65F, 0.34F, 0.64F,
        0.38F, 39000.0F, 5100.0F, 1.21F, 3900.0F, 4300.0F,
        10800.0F, 0.59F, 67.0F, 19.0F
    },
    {
        "realistic-modern-car",
        "Modern Performance Sedan",
        "realistic-modern-car.glb",
        "realistic-modern-car/vehicle.ssmesh",
        "realistic-modern-car/material.json",
        "User-supplied GLB; source licence not included.",
        "Keep source local until its licence is confirmed.",
        VehicleAssetStatus::LocalGlbReadyToImport,
        VehicleDriveLayout::FrontWheelDrive,
        2.2F, 1570.0F, 2.75F, 1.64F, 0.34F, 0.66F,
        0.43F, 31000.0F, 4500.0F, 1.06F, 2450.0F, 4300.0F,
        9000.0F, 0.50F, 56.0F, 18.0F
    },
    {
        "black-sports-car",
        "Black Sports Coupe",
        "black-sports-car.glb",
        "black-sports-car/vehicle.ssmesh",
        "black-sports-car/material.json",
        "User-supplied GLB; source licence not included.",
        "Keep source local until its licence is confirmed.",
        VehicleAssetStatus::LocalGlbReadyToImport,
        VehicleDriveLayout::AllWheelDrive,
        2.2F, 1580.0F, 2.60F, 1.67F, 0.34F, 0.65F,
        0.39F, 38000.0F, 5150.0F, 1.20F, 3700.0F, 4400.0F,
        10600.0F, 0.57F, 66.0F, 19.0F
    },
    {
        "laferrari-2013-concept-restyled",
        "La Ferrari 2013 Concept Restyled",
        "La ferrari 2013 concept restyled.zip",
        "",
        "",
        "Model credit: zenox3d. Source archive states Creative Commons Attribution-ShareAlike 3.0.",
        "Export the included Blender model to GLB; retain attribution and ShareAlike terms.",
        VehicleAssetStatus::BlenderExportRequired,
        VehicleDriveLayout::RearWheelDrive,
        2.2F, 1500.0F, 2.65F, 1.67F, 0.34F, 0.65F,
        0.38F, 40000.0F, 5300.0F, 1.22F, 4100.0F, 4400.0F,
        11200.0F, 0.60F, 70.0F, 20.0F
    },
    {
        "bugatti-chiron-2017",
        "Bugatti Chiron 2017",
        "Bugatti Chiron 2017.zip",
        "",
        "",
        "Model credit requested by source README: Bob Kimani (Kimz Auto).",
        "Source ZIP contains OBJ/MTL but no explicit redistribution licence; confirm rights and export to GLB before distribution.",
        VehicleAssetStatus::ExportAndLicenseReviewRequired,
        VehicleDriveLayout::AllWheelDrive,
        2.2F, 1900.0F, 2.75F, 1.70F, 0.36F, 0.70F,
        0.43F, 41000.0F, 5500.0F, 1.23F, 4400.0F, 4800.0F,
        11800.0F, 0.56F, 72.0F, 20.0F
    }
}};

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

void validate_definition(const VehicleDefinition& definition) {
    if (definition.id.empty() ||
        definition.display_name.empty() ||
        definition.source_filename.empty() ||
        !std::isfinite(definition.visual_scale) ||
        definition.visual_scale <= 0.0F ||
        !std::isfinite(definition.mass_kg) ||
        definition.mass_kg <= 0.0F ||
        !std::isfinite(definition.wheelbase_m) ||
        definition.wheelbase_m <= 0.0F ||
        !std::isfinite(definition.track_width_m) ||
        definition.track_width_m <= 0.0F ||
        !std::isfinite(definition.wheel_radius_m) ||
        definition.wheel_radius_m <= 0.0F ||
        !std::isfinite(definition.collision_radius_m) ||
        definition.collision_radius_m <= 0.0F ||
        !std::isfinite(definition.suspension_rest_length_m) ||
        definition.suspension_rest_length_m <= 0.0F ||
        !std::isfinite(definition.spring_rate_n_per_m) ||
        definition.spring_rate_n_per_m <= 0.0F ||
        !std::isfinite(definition.damper_rate_ns_per_m) ||
        definition.damper_rate_ns_per_m < 0.0F ||
        !std::isfinite(definition.tire_friction) ||
        definition.tire_friction < 0.0F ||
        !std::isfinite(definition.drive_force_per_wheel_n) ||
        definition.drive_force_per_wheel_n < 0.0F ||
        !std::isfinite(definition.brake_force_per_wheel_n) ||
        definition.brake_force_per_wheel_n < 0.0F ||
        !std::isfinite(definition.lateral_stiffness_n_per_m) ||
        definition.lateral_stiffness_n_per_m < 0.0F ||
        !std::isfinite(definition.maximum_steering_angle_radians) ||
        definition.maximum_steering_angle_radians < 0.0F ||
        definition.maximum_steering_angle_radians >= 1.5707963F ||
        !std::isfinite(definition.maximum_forward_speed_mps) ||
        definition.maximum_forward_speed_mps <= 0.0F ||
        !std::isfinite(definition.maximum_reverse_speed_mps) ||
        definition.maximum_reverse_speed_mps <= 0.0F) {
        throw std::invalid_argument("Vehicle definition contains invalid tuning data");
    }
}

} // namespace

std::array<VehicleDefinition, 10U> make_default_vehicle_catalog() {
    return definitions;
}

const VehicleDefinition& find_vehicle_definition(std::string_view id) {
    const auto iterator = std::find_if(
        definitions.begin(),
        definitions.end(),
        [id](const VehicleDefinition& definition) {
            return definition.id == id;
        });
    if (iterator == definitions.end()) {
        throw std::out_of_range("Vehicle ID is not present in the game catalogue");
    }
    return *iterator;
}

physics::RigidBodyDesc make_vehicle_body_description(
    const VehicleDefinition& definition,
    const geometry::Vec3& spawn_position) {
    validate_definition(definition);
    if (!finite(spawn_position)) {
        throw std::invalid_argument("Vehicle spawn position must be finite");
    }

    // Treat the chassis as a cuboid for inertia estimation. This is a
    // game-ready approximation until the collision-mesh/compound solver lands.
    constexpr float chassis_width_m = 1.92F;
    constexpr float chassis_height_m = 1.28F;
    const float length = definition.wheelbase_m + 1.25F;
    const float mass = definition.mass_kg;

    physics::RigidBodyDesc body;
    body.position = spawn_position;
    body.mass = mass;
    body.collision_radius = definition.collision_radius_m;
    body.principal_inertia = {
        mass * (chassis_height_m * chassis_height_m + length * length) / 12.0F,
        mass * (chassis_width_m * chassis_width_m + length * length) / 12.0F,
        mass * (chassis_width_m * chassis_width_m + chassis_height_m * chassis_height_m) / 12.0F
    };
    body.restitution = 0.08F;
    body.friction = 0.95F;
    body.linear_damping = 0.015F;
    body.angular_damping = 0.08F;
    body.drag_coefficient = 0.32F;
    body.frontal_area = chassis_width_m * chassis_height_m;
    body.air_density = 1.225F;
    body.affected_by_gravity = true;
    return body;
}

std::array<WheelDefinition, 4U> make_vehicle_wheel_definitions(
    const VehicleDefinition& definition) {
    validate_definition(definition);
    const float half_track = definition.track_width_m * 0.5F;
    const float front_z = -definition.wheelbase_m * 0.5F;
    const float rear_z = definition.wheelbase_m * 0.5F;
    const bool front_driven =
        definition.drive_layout == VehicleDriveLayout::FrontWheelDrive ||
        definition.drive_layout == VehicleDriveLayout::AllWheelDrive;
    const bool rear_driven =
        definition.drive_layout == VehicleDriveLayout::RearWheelDrive ||
        definition.drive_layout == VehicleDriveLayout::AllWheelDrive;

    const auto make_wheel = [&definition](
        float x,
        float z,
        bool steerable,
        bool driven,
        bool handbrake) {
        WheelDefinition wheel;
        wheel.local_hardpoint = {x, -0.28F, z};
        wheel.radius = definition.wheel_radius_m;
        wheel.rest_length = definition.suspension_rest_length_m;
        wheel.maximum_droop = 0.18F;
        wheel.spring_rate = definition.spring_rate_n_per_m;
        wheel.damper_rate = definition.damper_rate_ns_per_m;
        wheel.tire_friction = definition.tire_friction;
        wheel.lateral_stiffness = definition.lateral_stiffness_n_per_m;
        wheel.maximum_drive_force = definition.drive_force_per_wheel_n;
        wheel.maximum_brake_force = definition.brake_force_per_wheel_n;
        wheel.steerable = steerable;
        wheel.driven = driven;
        wheel.handbrake_capable = handbrake;
        return wheel;
    };

    return {{
        make_wheel(-half_track, front_z, true, front_driven, false),
        make_wheel( half_track, front_z, true, front_driven, false),
        make_wheel(-half_track, rear_z, false, rear_driven, true),
        make_wheel( half_track, rear_z, false, rear_driven, true)
    }};
}

VehicleTuning make_vehicle_arcade_tuning(
    const VehicleDefinition& definition) {
    validate_definition(definition);
    std::size_t driven_wheels = 0U;
    switch (definition.drive_layout) {
    case VehicleDriveLayout::FrontWheelDrive:
    case VehicleDriveLayout::RearWheelDrive:
        driven_wheels = 2U;
        break;
    case VehicleDriveLayout::AllWheelDrive:
        driven_wheels = 4U;
        break;
    }

    VehicleTuning tuning;
    tuning.maximum_forward_force =
        definition.drive_force_per_wheel_n *
        static_cast<float>(driven_wheels);
    tuning.maximum_reverse_force = tuning.maximum_forward_force * 0.45F;
    tuning.maximum_brake_force =
        definition.brake_force_per_wheel_n * 4.0F;
    tuning.lateral_grip_rate =
        std::max(3.0F, definition.tire_friction * 6.0F);
    tuning.handbrake_grip_rate =
        std::max(0.5F, definition.tire_friction * 1.5F);
    tuning.maximum_steering_torque = definition.mass_kg * 1.35F;
    tuning.steering_reference_speed = 18.0F;
    tuning.maximum_forward_speed = definition.maximum_forward_speed_mps;
    tuning.maximum_reverse_speed = definition.maximum_reverse_speed_mps;
    return tuning;
}

std::shared_ptr<const renderer::MeshData> load_vehicle_mesh(
    const VehicleDefinition& definition,
    const std::filesystem::path& assets_root) {
    validate_definition(definition);
    if (definition.asset_status != VehicleAssetStatus::LocalGlbReadyToImport ||
        definition.cooked_mesh_path.empty()) {
        throw std::logic_error(
            "Vehicle source must be exported/imported and cleared for use before loading");
    }
    if (assets_root.empty()) {
        throw std::invalid_argument("Vehicle assets root path cannot be empty");
    }
    auto mesh = renderer::MeshPackage::load(
        assets_root / std::filesystem::path(definition.cooked_mesh_path));
    return std::make_shared<const renderer::MeshData>(std::move(mesh));
}

const char* vehicle_asset_status_name(VehicleAssetStatus status) noexcept {
    switch (status) {
    case VehicleAssetStatus::LocalGlbReadyToImport:
        return "local_glb_ready_to_import";
    case VehicleAssetStatus::BlenderExportRequired:
        return "blender_export_required";
    case VehicleAssetStatus::ExportAndLicenseReviewRequired:
        return "export_and_license_review_required";
    }
    return "unknown";
}

} // namespace shellshock::gameplay
