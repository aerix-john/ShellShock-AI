#pragma once

#include "shellshock/geometry/vec3.hpp"
#include "shellshock/world/world.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace shellshock::gameplay {

enum class VehicleSeatRole {
    Driver,
    Passenger
};

struct VehicleSeatDefinition final {
    VehicleSeatRole role{VehicleSeatRole::Passenger};
    geometry::Vec3 local_offset{};
};

struct VehicleSeatMount final {
    world::EntityHandle vehicle{};
    std::size_t seat_index{0U};
    VehicleSeatRole role{VehicleSeatRole::Passenger};
    world::WorldTransform character_transform{};
};

struct VehicleSeatExit final {
    world::EntityHandle vehicle{};
    std::size_t seat_index{0U};
    world::WorldTransform character_transform{};
};

class VehicleSeatSystem final {
public:
    void register_vehicle(
        world::EntityHandle vehicle,
        const world::WorldTransform& transform,
        std::vector<VehicleSeatDefinition> seats,
        const geometry::Vec3& exit_local_offset);
    void unregister_vehicle(world::EntityHandle vehicle);
    void update_vehicle_transform(
        world::EntityHandle vehicle,
        const world::WorldTransform& transform);

    // Mounts a character into the first free seat matching the requested role.
    // The returned transform is the character's initial mounted world pose.
    [[nodiscard]] std::optional<VehicleSeatMount> enter_vehicle(
        world::EntityHandle character,
        world::EntityHandle vehicle,
        VehicleSeatRole role);

    // Re-evaluates the mounted character pose after the vehicle has moved.
    [[nodiscard]] world::WorldTransform mounted_transform(
        world::EntityHandle character) const;

    // Returns the current safe world-space dismount transform and frees the seat.
    [[nodiscard]] VehicleSeatExit exit_vehicle(world::EntityHandle character);

    [[nodiscard]] std::optional<world::EntityHandle> vehicle_for(
        world::EntityHandle character) const;
    [[nodiscard]] std::optional<world::EntityHandle> occupant(
        world::EntityHandle vehicle,
        std::size_t seat_index) const;
    [[nodiscard]] bool is_seat_occupied(
        world::EntityHandle vehicle,
        std::size_t seat_index) const;
    [[nodiscard]] std::size_t registered_vehicle_count() const noexcept {
        return vehicles_.size();
    }

private:
    struct Seat final {
        VehicleSeatDefinition definition;
        std::optional<world::EntityHandle> occupant;
    };

    struct Vehicle final {
        world::EntityHandle id{};
        world::WorldTransform transform{};
        geometry::Vec3 exit_local_offset{};
        std::vector<Seat> seats;
    };

    struct Occupancy final {
        world::EntityHandle character{};
        world::EntityHandle vehicle{};
        std::size_t seat_index{0U};
    };

    [[nodiscard]] Vehicle& find_vehicle(world::EntityHandle vehicle);
    [[nodiscard]] const Vehicle& find_vehicle(world::EntityHandle vehicle) const;
    [[nodiscard]] Occupancy& find_occupancy(world::EntityHandle character);
    [[nodiscard]] const Occupancy& find_occupancy(world::EntityHandle character) const;
    [[nodiscard]] static world::WorldTransform validate_transform(
        const world::WorldTransform& transform);
    [[nodiscard]] static geometry::Vec3 local_to_world(
        const world::WorldTransform& transform,
        const geometry::Vec3& local_position) noexcept;
    [[nodiscard]] static world::WorldTransform make_character_transform(
        const world::WorldTransform& vehicle_transform,
        const geometry::Vec3& local_offset) noexcept;

    std::vector<Vehicle> vehicles_;
    std::vector<Occupancy> occupancies_;
};

} // namespace shellshock::gameplay
