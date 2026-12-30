#pragma once

#include "shellshock/gameplay/vehicle_suspension.hpp"
#include "shellshock/renderer/mesh.hpp"

#include <array>
#include <filesystem>
#include <memory>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace shellshock::gameplay {

enum class VehicleDriveLayout : std::uint8_t {
    FrontWheelDrive,
    RearWheelDrive,
    AllWheelDrive
};

enum class VehicleAssetStatus : std::uint8_t {
    LocalGlbReadyToImport,
    BlenderExportRequired,
    ExportAndLicenseReviewRequired
};

// Mass and handling figures are ShellShock gameplay presets, not claimed
// factory specifications for the real-world vehicles that inspired the art.
struct VehicleDefinition final {
    std::string_view id;
    std::string_view display_name;
    std::string_view source_filename;
    std::string_view cooked_mesh_path;
    std::string_view material_path;
    std::string_view attribution;
    std::string_view license_note;
    VehicleAssetStatus asset_status{VehicleAssetStatus::LocalGlbReadyToImport};
    VehicleDriveLayout drive_layout{VehicleDriveLayout::RearWheelDrive};
    float visual_scale{2.2F};
    float mass_kg{1500.0F};
    float wheelbase_m{2.65F};
    float track_width_m{1.62F};
    float wheel_radius_m{0.34F};
    float collision_radius_m{0.65F};
    float suspension_rest_length_m{0.42F};
    float spring_rate_n_per_m{32000.0F};
    float damper_rate_ns_per_m{4400.0F};
    float tire_friction{1.12F};
    float drive_force_per_wheel_n{3000.0F};
    float brake_force_per_wheel_n{4200.0F};
    float lateral_stiffness_n_per_m{9000.0F};
    float maximum_steering_angle_radians{0.58F};
    float maximum_forward_speed_mps{55.0F};
    float maximum_reverse_speed_mps{18.0F};
};

[[nodiscard]] std::array<VehicleDefinition, 10U> make_default_vehicle_catalog();
[[nodiscard]] const VehicleDefinition& find_vehicle_definition(
    std::string_view id);

// These helpers create a six-DOF physics chassis and four wheel contact
// definitions for VehicleSuspensionController.
[[nodiscard]] physics::RigidBodyDesc make_vehicle_body_description(
    const VehicleDefinition& definition,
    const geometry::Vec3& spawn_position);
[[nodiscard]] std::array<WheelDefinition, 4U> make_vehicle_wheel_definitions(
    const VehicleDefinition& definition);
[[nodiscard]] VehicleTuning make_vehicle_arcade_tuning(
    const VehicleDefinition& definition);
[[nodiscard]] std::shared_ptr<const renderer::MeshData> load_vehicle_mesh(
    const VehicleDefinition& definition,
    const std::filesystem::path& assets_root);

[[nodiscard]] const char* vehicle_asset_status_name(
    VehicleAssetStatus status) noexcept;

} // namespace shellshock::gameplay
