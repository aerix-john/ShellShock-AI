#include "shellshock/world/world.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace {

using shellshock::geometry::Vec3;
using shellshock::world::EntityHandle;
using shellshock::world::EntityKind;
using shellshock::world::EntityRegistry;
using shellshock::world::GameClock;
using shellshock::world::WorldCell;
using shellshock::world::WorldEntityDesc;
using shellshock::world::WorldPartition;
using shellshock::world::WorldPartitionSettings;
using shellshock::world::WorldTransform;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(double lhs, double rhs, double tolerance = 1.0e-5) {
    return std::fabs(lhs - rhs) <= tolerance;
}

void test_world_partition_loads_and_unloads_cells_deterministically() {
    WorldPartitionSettings settings;
    settings.cell_size = 100.0F;
    settings.streaming_radius_cells = 1U;
    settings.maximum_active_cells = 9U;
    WorldPartition partition{settings};

    const auto initial = partition.update_focus({10.0F, 0.0F, 10.0F});
    expect(initial.loaded.size() == 9U && initial.unloaded.empty(),
           "initial focus loads the 3x3 cell neighborhood");
    expect(partition.is_loaded({0, 0}) && partition.is_loaded({1, 1}),
           "active cell queries report loaded cells");

    const auto unchanged = partition.update_focus({20.0F, 0.0F, 20.0F});
    expect(unchanged.loaded.empty() && unchanged.unloaded.empty(),
           "movement within one cell does not stream duplicate sectors");

    const auto moved = partition.update_focus({110.0F, 0.0F, 10.0F});
    expect(moved.loaded.size() == 3U && moved.unloaded.size() == 3U,
           "moving one cell loads one column and unloads the opposite column");
    expect(partition.focus_cell() == WorldCell{1, 0},
           "focus cell follows the streamed player position");
}

void test_world_partition_handles_negative_coordinates() {
    const WorldCell negative =
        WorldPartition::cell_for_position({-0.1F, 0.0F, -100.1F}, 100.0F);
    expect(negative == WorldCell{-1, -2},
           "negative world coordinates use mathematical floor");
}

void test_entity_registry_handles_lifetimes_and_queries() {
    EntityRegistry entities;
    WorldEntityDesc player;
    player.kind = EntityKind::Player;
    player.transform.position = {5.0F, 0.0F, 5.0F};
    player.persistent = true;
    const EntityHandle player_id = entities.create(player);

    WorldEntityDesc vehicle;
    vehicle.kind = EntityKind::Vehicle;
    vehicle.transform.position = {10.0F, 0.0F, 12.0F};
    const EntityHandle vehicle_id = entities.create(vehicle);

    WorldEntityDesc pedestrian;
    pedestrian.kind = EntityKind::Pedestrian;
    pedestrian.transform.position = {150.0F, 0.0F, 10.0F};
    (void)entities.create(pedestrian);

    expect(entities.active_count() == 3U,
           "registry counts player, vehicle, and pedestrian entities");
    expect(entities.get(player_id).persistent,
           "persistent entities retain their persistence flag");
    expect(entities.entities_of_kind(EntityKind::Vehicle).size() == 1U,
           "entity type query returns vehicles");
    expect(entities.entities_in_cell({0, 0}, 100.0F).size() == 2U,
           "cell query returns nearby player and vehicle entities");

    entities.destroy(vehicle_id);
    expect(entities.active_count() == 2U,
           "destroying an entity decreases the active count");

    bool rejected_stale = false;
    try {
        (void)entities.get(vehicle_id);
    } catch (const std::out_of_range&) {
        rejected_stale = true;
    }
    expect(rejected_stale, "destroyed entity handle becomes invalid");

    const EntityHandle replacement = entities.create(vehicle);
    expect(replacement.index == vehicle_id.index &&
               replacement.generation != vehicle_id.generation,
           "reused entity slot receives a new generation");
}

void test_entity_transforms_are_validated_and_normalized() {
    EntityRegistry entities;
    WorldEntityDesc description;
    description.transform.orientation = {2.0F, 0.0F, 0.0F, 0.0F};
    const EntityHandle id = entities.create(description);
    expect(near(entities.get(id).transform.orientation.length(), 1.0),
           "entity orientation is normalized on creation");

    WorldTransform invalid;
    invalid.scale = {1.0F, 0.0F, 1.0F};
    bool rejected = false;
    try {
        entities.set_transform(id, invalid);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    expect(rejected, "zero scale transform is rejected");

    bool rejected_stale = false;
    try {
        entities.destroy({999U, 1U});
    } catch (const std::out_of_range&) {
        rejected_stale = true;
    }
    expect(rejected_stale, "unknown entity handle cannot be destroyed");
}

void test_game_clock_advances_across_days_and_pauses() {
    GameClock clock{23.0 * 3600.0 + 59.0 * 60.0};
    clock.set_time_scale(60.0);
    clock.advance(120.0);

    expect(clock.day_index() == 1U &&
               clock.hour() == 1U &&
               clock.minute() == 59U,
           "accelerated game clock crosses midnight and advances game time");

    clock.set_paused(true);
    const double paused_time = clock.seconds_of_day();
    clock.advance(600.0);
    expect(near(clock.seconds_of_day(), paused_time),
           "paused clock does not advance");

    clock.set_paused(false);
    clock.set_time_scale(0.0);
    clock.advance(100.0);
    expect(near(clock.seconds_of_day(), paused_time),
           "zero time scale freezes the world clock");
}

void test_game_clock_validates_inputs() {
    bool rejected_initial = false;
    try {
        GameClock clock{-1.0};
        (void)clock;
    } catch (const std::invalid_argument&) {
        rejected_initial = true;
    }
    expect(rejected_initial, "negative initial time is rejected");

    GameClock clock;
    bool rejected_scale = false;
    try {
        clock.set_time_scale(1001.0);
    } catch (const std::invalid_argument&) {
        rejected_scale = true;
    }
    expect(rejected_scale, "time scale above limit is rejected");

    bool rejected_delta = false;
    try {
        clock.advance(-0.1);
    } catch (const std::invalid_argument&) {
        rejected_delta = true;
    }
    expect(rejected_delta, "negative real-time delta is rejected");
}

} // namespace

int main() {
    test_world_partition_loads_and_unloads_cells_deterministically();
    test_world_partition_handles_negative_coordinates();
    test_entity_registry_handles_lifetimes_and_queries();
    test_entity_transforms_are_validated_and_normalized();
    test_game_clock_advances_across_days_and_pauses();
    test_game_clock_validates_inputs();

    std::cout << "All ShellShock world tests passed.\n";
    return EXIT_SUCCESS;
}
