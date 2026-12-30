#include "shellshock/gameplay/vehicle_seats.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using shellshock::gameplay::VehicleSeatDefinition;
using shellshock::gameplay::VehicleSeatRole;
using shellshock::gameplay::VehicleSeatSystem;
using shellshock::geometry::Quaternion;
using shellshock::world::EntityHandle;
using shellshock::world::WorldTransform;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float lhs, float rhs, float tolerance = 1.0e-4F) {
    return std::fabs(lhs - rhs) <= tolerance;
}

std::vector<VehicleSeatDefinition> standard_seats() {
    return {
        {VehicleSeatRole::Driver, {-0.4F, 0.8F, 0.1F}},
        {VehicleSeatRole::Passenger, {0.4F, 0.8F, 0.1F}},
        {VehicleSeatRole::Passenger, {-0.4F, 0.8F, -0.8F}},
        {VehicleSeatRole::Passenger, {0.4F, 0.8F, -0.8F}}
    };
}

void test_driver_and_passengers_claim_unique_seats() {
    VehicleSeatSystem seats;
    const EntityHandle vehicle{20U, 1U};
    const EntityHandle driver{1U, 1U};
    const EntityHandle passenger{2U, 1U};
    WorldTransform transform;
    transform.position = {10.0F, 0.0F, 5.0F};
    seats.register_vehicle(
        vehicle, transform, standard_seats(), {1.0F, 0.0F, 1.5F});

    const auto driver_mount =
        seats.enter_vehicle(driver, vehicle, VehicleSeatRole::Driver);
    const auto passenger_mount =
        seats.enter_vehicle(passenger, vehicle, VehicleSeatRole::Passenger);

    expect(driver_mount.has_value() && driver_mount->seat_index == 0U,
           "driver receives the driver seat");
    expect(passenger_mount.has_value() && passenger_mount->seat_index == 1U,
           "passenger receives the first free passenger seat");
    expect(seats.is_seat_occupied(vehicle, 0U) &&
               seats.is_seat_occupied(vehicle, 1U),
           "seat occupancy queries reflect mounted characters");
    expect(seats.vehicle_for(driver) == vehicle &&
               seats.vehicle_for(passenger) == vehicle,
           "character-to-vehicle lookup tracks both occupants");
}

void test_full_vehicle_returns_no_available_seat() {
    VehicleSeatSystem seats;
    const EntityHandle vehicle{20U, 1U};
    WorldTransform transform;
    seats.register_vehicle(
        vehicle,
        transform,
        {{VehicleSeatRole::Driver, {0.0F, 0.5F, 0.0F}}},
        {0.0F, 0.0F, 2.0F});

    expect(seats.enter_vehicle(
               {1U, 1U}, vehicle, VehicleSeatRole::Driver).has_value(),
           "first character occupies the only driver seat");
    expect(!seats.enter_vehicle(
                {2U, 1U}, vehicle, VehicleSeatRole::Driver).has_value(),
           "full vehicle refuses an additional driver");
}

void test_enter_exit_returns_world_space_mount_and_dismount() {
    VehicleSeatSystem seats;
    const EntityHandle vehicle{5U, 1U};
    const EntityHandle character{9U, 1U};
    WorldTransform transform;
    transform.position = {10.0F, 2.0F, -4.0F};
    transform.orientation = Quaternion::from_axis_angle(
        {0.0F, 1.0F, 0.0F}, 1.57079632679F);
    transform.scale = {2.0F, 1.0F, 2.0F};

    seats.register_vehicle(
        vehicle,
        transform,
        {{VehicleSeatRole::Driver, {1.0F, 0.5F, 0.0F}}},
        {0.0F, 0.0F, 2.0F});

    const auto mounted =
        seats.enter_vehicle(character, vehicle, VehicleSeatRole::Driver);
    expect(mounted.has_value() &&
               near(mounted->character_transform.position.x, 10.0F) &&
               near(mounted->character_transform.position.z, -6.0F),
           "seat-local offset transforms into world space");

    WorldTransform moved_vehicle = transform;
    moved_vehicle.position.x = 20.0F;
    seats.update_vehicle_transform(vehicle, moved_vehicle);
    const auto moved_mount = seats.mounted_transform(character);
    expect(near(moved_mount.position.x, 20.0F) &&
               near(moved_mount.position.z, -6.0F),
           "mounted character pose follows the updated vehicle transform");

    const auto dismounted = seats.exit_vehicle(character);
    expect(dismounted.vehicle == vehicle &&
               near(dismounted.character_transform.position.x, 24.0F) &&
               near(dismounted.character_transform.position.z, -4.0F),
           "exit point is transformed using vehicle position, rotation, and scale");
    expect(!seats.vehicle_for(character).has_value() &&
               !seats.is_seat_occupied(vehicle, 0U),
           "exiting frees the seat and clears character occupancy");
}

void test_character_cannot_enter_two_vehicles() {
    VehicleSeatSystem seats;
    WorldTransform transform;
    const EntityHandle first_vehicle{20U, 1U};
    const EntityHandle second_vehicle{21U, 1U};
    seats.register_vehicle(
        first_vehicle, transform,
        {{VehicleSeatRole::Driver, {}}}, {0.0F, 0.0F, 2.0F});
    seats.register_vehicle(
        second_vehicle, transform,
        {{VehicleSeatRole::Driver, {}}}, {0.0F, 0.0F, 2.0F});

    const EntityHandle character{3U, 1U};
    (void)seats.enter_vehicle(character, first_vehicle, VehicleSeatRole::Driver);
    bool rejected = false;
    try {
        (void)seats.enter_vehicle(character, second_vehicle, VehicleSeatRole::Driver);
    } catch (const std::logic_error&) {
        rejected = true;
    }
    expect(rejected, "a character cannot occupy two vehicles at once");
}

void test_unregister_and_invalid_vehicle_definitions_are_guarded() {
    VehicleSeatSystem seats;
    WorldTransform transform;
    const EntityHandle vehicle{20U, 1U};
    seats.register_vehicle(
        vehicle, transform,
        {{VehicleSeatRole::Driver, {}}}, {0.0F, 0.0F, 2.0F});
    (void)seats.enter_vehicle({1U, 1U}, vehicle, VehicleSeatRole::Driver);

    bool rejected_occupied = false;
    try {
        seats.unregister_vehicle(vehicle);
    } catch (const std::logic_error&) {
        rejected_occupied = true;
    }
    expect(rejected_occupied, "occupied vehicle cannot be unregistered");

    (void)seats.exit_vehicle({1U, 1U});
    seats.unregister_vehicle(vehicle);
    expect(seats.registered_vehicle_count() == 0U,
           "empty vehicle can be unregistered");

    bool rejected_no_driver = false;
    try {
        seats.register_vehicle(
            {22U, 1U}, transform,
            {{VehicleSeatRole::Passenger, {}}}, {0.0F, 0.0F, 2.0F});
    } catch (const std::invalid_argument&) {
        rejected_no_driver = true;
    }
    expect(rejected_no_driver, "vehicle without a driver seat is rejected");
}

} // namespace

int main() {
    test_driver_and_passengers_claim_unique_seats();
    test_full_vehicle_returns_no_available_seat();
    test_enter_exit_returns_world_space_mount_and_dismount();
    test_character_cannot_enter_two_vehicles();
    test_unregister_and_invalid_vehicle_definitions_are_guarded();

    std::cout << "All ShellShock vehicle-seat tests passed.\n";
    return EXIT_SUCCESS;
}
