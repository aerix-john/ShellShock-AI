#include "shellshock/gameplay/vehicle_seats.hpp"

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

[[nodiscard]] bool valid_role(VehicleSeatRole role) noexcept {
    return role == VehicleSeatRole::Driver ||
           role == VehicleSeatRole::Passenger;
}

[[nodiscard]] bool valid_handle(world::EntityHandle handle) noexcept {
    return handle.generation != 0U;
}

} // namespace

world::WorldTransform VehicleSeatSystem::validate_transform(
    const world::WorldTransform& transform) {
    if (!finite(transform.position) ||
        !finite(transform.scale) ||
        transform.scale.x <= 0.0F ||
        transform.scale.y <= 0.0F ||
        transform.scale.z <= 0.0F ||
        !std::isfinite(transform.orientation.w) ||
        !std::isfinite(transform.orientation.x) ||
        !std::isfinite(transform.orientation.y) ||
        !std::isfinite(transform.orientation.z) ||
        !std::isfinite(transform.orientation.length_squared()) ||
        transform.orientation.length_squared() <= 1.0e-14F) {
        throw std::invalid_argument("Vehicle transform is invalid");
    }
    return {
        transform.position,
        transform.orientation.normalized(),
        transform.scale
    };
}

geometry::Vec3 VehicleSeatSystem::local_to_world(
    const world::WorldTransform& transform,
    const geometry::Vec3& local_position) noexcept {
    const geometry::Vec3 scaled{
        local_position.x * transform.scale.x,
        local_position.y * transform.scale.y,
        local_position.z * transform.scale.z
    };
    return transform.position + transform.orientation.rotate(scaled);
}

world::WorldTransform VehicleSeatSystem::make_character_transform(
    const world::WorldTransform& vehicle_transform,
    const geometry::Vec3& local_offset) noexcept {
    return {
        local_to_world(vehicle_transform, local_offset),
        vehicle_transform.orientation,
        {1.0F, 1.0F, 1.0F}
    };
}

VehicleSeatSystem::Vehicle& VehicleSeatSystem::find_vehicle(
    world::EntityHandle vehicle) {
    const auto iterator = std::find_if(
        vehicles_.begin(),
        vehicles_.end(),
        [vehicle](const Vehicle& candidate) {
            return candidate.id == vehicle;
        });
    if (iterator == vehicles_.end()) {
        throw std::out_of_range("Vehicle is not registered with the seat system");
    }
    return *iterator;
}

const VehicleSeatSystem::Vehicle& VehicleSeatSystem::find_vehicle(
    world::EntityHandle vehicle) const {
    const auto iterator = std::find_if(
        vehicles_.begin(),
        vehicles_.end(),
        [vehicle](const Vehicle& candidate) {
            return candidate.id == vehicle;
        });
    if (iterator == vehicles_.end()) {
        throw std::out_of_range("Vehicle is not registered with the seat system");
    }
    return *iterator;
}

VehicleSeatSystem::Occupancy& VehicleSeatSystem::find_occupancy(
    world::EntityHandle character) {
    const auto iterator = std::find_if(
        occupancies_.begin(),
        occupancies_.end(),
        [character](const Occupancy& candidate) {
            return candidate.character == character;
        });
    if (iterator == occupancies_.end()) {
        throw std::out_of_range("Character is not seated in a vehicle");
    }
    return *iterator;
}

const VehicleSeatSystem::Occupancy& VehicleSeatSystem::find_occupancy(
    world::EntityHandle character) const {
    const auto iterator = std::find_if(
        occupancies_.begin(),
        occupancies_.end(),
        [character](const Occupancy& candidate) {
            return candidate.character == character;
        });
    if (iterator == occupancies_.end()) {
        throw std::out_of_range("Character is not seated in a vehicle");
    }
    return *iterator;
}

void VehicleSeatSystem::register_vehicle(
    world::EntityHandle vehicle,
    const world::WorldTransform& transform,
    std::vector<VehicleSeatDefinition> seats,
    const geometry::Vec3& exit_local_offset) {
    if (!valid_handle(vehicle) ||
        std::any_of(
            vehicles_.begin(), vehicles_.end(),
            [vehicle](const Vehicle& candidate) {
                return candidate.id == vehicle;
            })) {
        throw std::invalid_argument("Vehicle handle is invalid or already registered");
    }

    if (seats.empty() || !finite(exit_local_offset)) {
        throw std::invalid_argument("Vehicle requires seats and a finite exit offset");
    }

    bool has_driver = false;
    for (const auto& seat : seats) {
        if (!valid_role(seat.role) || !finite(seat.local_offset)) {
            throw std::invalid_argument("Vehicle seat definition is invalid");
        }
        has_driver = has_driver || seat.role == VehicleSeatRole::Driver;
    }
    if (!has_driver) {
        throw std::invalid_argument("Vehicle requires at least one driver seat");
    }

    Vehicle entry;
    entry.id = vehicle;
    entry.transform = validate_transform(transform);
    entry.exit_local_offset = exit_local_offset;
    entry.seats.reserve(seats.size());
    for (const auto& seat : seats) {
        entry.seats.push_back({seat, std::nullopt});
    }
    vehicles_.push_back(std::move(entry));
}

void VehicleSeatSystem::unregister_vehicle(world::EntityHandle vehicle) {
    const auto& entry = find_vehicle(vehicle);
    const bool occupied = std::any_of(
        entry.seats.begin(), entry.seats.end(),
        [](const Seat& seat) { return seat.occupant.has_value(); });
    if (occupied) {
        throw std::logic_error("Cannot unregister a vehicle while characters are seated");
    }
    vehicles_.erase(
        std::remove_if(
            vehicles_.begin(), vehicles_.end(),
            [vehicle](const Vehicle& candidate) {
                return candidate.id == vehicle;
            }),
        vehicles_.end());
}

void VehicleSeatSystem::update_vehicle_transform(
    world::EntityHandle vehicle,
    const world::WorldTransform& transform) {
    find_vehicle(vehicle).transform = validate_transform(transform);
}

std::optional<VehicleSeatMount> VehicleSeatSystem::enter_vehicle(
    world::EntityHandle character,
    world::EntityHandle vehicle,
    VehicleSeatRole role) {
    if (!valid_handle(character) || !valid_role(role)) {
        throw std::invalid_argument("Character handle or requested seat role is invalid");
    }

    if (std::any_of(
            occupancies_.begin(), occupancies_.end(),
            [character](const Occupancy& entry) {
                return entry.character == character;
            })) {
        throw std::logic_error("Character is already occupying a vehicle");
    }

    auto& entry = find_vehicle(vehicle);
    for (std::size_t index = 0U; index < entry.seats.size(); ++index) {
        auto& seat = entry.seats[index];
        if (seat.occupant.has_value() || seat.definition.role != role) {
            continue;
        }

        occupancies_.push_back({character, vehicle, index});
        seat.occupant = character;
        return VehicleSeatMount{
            vehicle,
            index,
            role,
            make_character_transform(entry.transform, seat.definition.local_offset)
        };
    }
    return std::nullopt;
}

world::WorldTransform VehicleSeatSystem::mounted_transform(
    world::EntityHandle character) const {
    const auto& occupancy = find_occupancy(character);
    const auto& entry = find_vehicle(occupancy.vehicle);
    if (occupancy.seat_index >= entry.seats.size() ||
        entry.seats[occupancy.seat_index].occupant != character) {
        throw std::logic_error("Vehicle seat occupancy state is inconsistent");
    }
    return make_character_transform(
        entry.transform,
        entry.seats[occupancy.seat_index].definition.local_offset);
}

VehicleSeatExit VehicleSeatSystem::exit_vehicle(
    world::EntityHandle character) {
    auto& occupancy = find_occupancy(character);
    auto& entry = find_vehicle(occupancy.vehicle);
    if (occupancy.seat_index >= entry.seats.size() ||
        entry.seats[occupancy.seat_index].occupant != character) {
        throw std::logic_error("Vehicle seat occupancy state is inconsistent");
    }

    const std::size_t seat_index = occupancy.seat_index;
    const auto vehicle_id = occupancy.vehicle;
    const world::WorldTransform exit_transform =
        make_character_transform(entry.transform, entry.exit_local_offset);

    entry.seats[seat_index].occupant.reset();
    occupancies_.erase(
        std::remove_if(
            occupancies_.begin(), occupancies_.end(),
            [character](const Occupancy& candidate) {
                return candidate.character == character;
            }),
        occupancies_.end());

    return {vehicle_id, seat_index, exit_transform};
}

std::optional<world::EntityHandle> VehicleSeatSystem::vehicle_for(
    world::EntityHandle character) const {
    const auto iterator = std::find_if(
        occupancies_.begin(), occupancies_.end(),
        [character](const Occupancy& candidate) {
            return candidate.character == character;
        });
    if (iterator == occupancies_.end()) {
        return std::nullopt;
    }
    return iterator->vehicle;
}

std::optional<world::EntityHandle> VehicleSeatSystem::occupant(
    world::EntityHandle vehicle,
    std::size_t seat_index) const {
    const auto& entry = find_vehicle(vehicle);
    if (seat_index >= entry.seats.size()) {
        throw std::out_of_range("Vehicle seat index is out of range");
    }
    return entry.seats[seat_index].occupant;
}

bool VehicleSeatSystem::is_seat_occupied(
    world::EntityHandle vehicle,
    std::size_t seat_index) const {
    return occupant(vehicle, seat_index).has_value();
}

} // namespace shellshock::gameplay
