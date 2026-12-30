#include "shellshock/save/save_game.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace {

using shellshock::gameplay::MissionState;
using shellshock::save::PersistentEntityRecord;
using shellshock::save::SaveGameData;
using shellshock::save::SaveGameFile;
using shellshock::save::SavedMissionProgress;
using shellshock::world::EntityKind;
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

std::filesystem::path test_save_path() {
    return std::filesystem::temp_directory_path() / "shellshock_save_roundtrip.ssg";
}

SaveGameData sample_save() {
    SaveGameData data;
    data.world_seed = 0xA17E2026ULL;
    data.game_day_index = 12U;
    data.game_seconds_of_day = 13.0 * 3600.0 + 27.5;
    data.game_time_scale = 45.0;
    data.game_paused = false;
    data.currency = 125000U;

    data.player_transform.position = {125.0F, 2.0F, -74.0F};
    data.player_transform.orientation = {0.9238795F, 0.0F, 0.3826834F, 0.0F};
    data.player_transform.scale = {1.0F, 1.0F, 1.0F};

    WorldTransform vehicle_transform;
    vehicle_transform.position = {128.0F, 0.5F, -72.0F};
    vehicle_transform.orientation = {0.7071068F, 0.0F, 0.7071068F, 0.0F};
    data.persistent_entities.push_back({
        9001U, EntityKind::Vehicle, vehicle_transform
    });

    WorldTransform prop_transform;
    prop_transform.position = {140.0F, 0.0F, -60.0F};
    data.persistent_entities.push_back({
        9002U, EntityKind::Prop, prop_transform
    });

    data.missions.push_back({
        100U, MissionState::Completed, 3U, 0U, 0.0F
    });
    data.missions.push_back({
        101U, MissionState::Active, 1U, 2U, 4.5F
    });
    return data;
}

void test_save_round_trip_preserves_world_and_mission_state() {
    const auto path = test_save_path();
    std::error_code error;
    std::filesystem::remove(path, error);
    std::filesystem::remove(path.string() + ".tmp", error);

    const SaveGameData original = sample_save();
    SaveGameFile::save(path, original);
    const SaveGameData loaded = SaveGameFile::load(path);

    expect(loaded.world_seed == original.world_seed &&
               loaded.game_day_index == original.game_day_index,
           "save preserves the world seed and game day");
    expect(near(loaded.game_seconds_of_day, original.game_seconds_of_day) &&
               near(loaded.game_time_scale, original.game_time_scale) &&
               loaded.game_paused == original.game_paused,
           "save preserves game-clock state");
    expect(loaded.currency == original.currency &&
               near(loaded.player_transform.position.x,
                    original.player_transform.position.x) &&
               near(loaded.player_transform.orientation.length(), 1.0),
           "save preserves player transform and currency");

    expect(loaded.persistent_entities.size() == 2U &&
               loaded.persistent_entities[0U].persistent_id == 9001U &&
               loaded.persistent_entities[0U].kind == EntityKind::Vehicle,
           "persistent entities round-trip in stable ID order");
    expect(loaded.missions.size() == 2U &&
               loaded.missions[0U].mission_id == 100U &&
               loaded.missions[0U].state == MissionState::Completed &&
               loaded.missions[1U].objective_progress == 2U,
           "mission progress round-trips in stable mission ID order");

    std::filesystem::remove(path, error);
}

void test_corrupted_payload_is_rejected_by_checksum() {
    const auto path = test_save_path();
    std::error_code error;
    std::filesystem::remove(path, error);
    SaveGameFile::save(path, sample_save());

    {
        std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
        expect(static_cast<bool>(file), "save file can be reopened for corruption test");
        file.seekg(-1, std::ios::end);
        char value = 0;
        file.read(&value, 1);
        value = static_cast<char>(value ^ 0x40);
        file.seekp(-1, std::ios::end);
        file.write(&value, 1);
    }

    bool rejected = false;
    try {
        (void)SaveGameFile::load(path);
    } catch (const std::runtime_error&) {
        rejected = true;
    }
    expect(rejected, "payload corruption fails checksum verification");
    std::filesystem::remove(path, error);
}

void test_unsupported_version_and_bad_magic_are_rejected() {
    const auto path = test_save_path();
    std::error_code error;
    std::filesystem::remove(path, error);
    SaveGameFile::save(path, sample_save());

    {
        std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
        const char bad_magic = 'X';
        file.seekp(0, std::ios::beg);
        file.write(&bad_magic, 1);
    }

    bool rejected_magic = false;
    try {
        (void)SaveGameFile::load(path);
    } catch (const std::runtime_error&) {
        rejected_magic = true;
    }
    expect(rejected_magic, "invalid save magic is rejected");

    SaveGameFile::save(path, sample_save());
    {
        std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
        const std::array<char, 4U> version_bytes{{2, 0, 0, 0}};
        file.seekp(8, std::ios::beg);
        file.write(version_bytes.data(), static_cast<std::streamsize>(version_bytes.size()));
    }

    bool rejected_version = false;
    try {
        (void)SaveGameFile::load(path);
    } catch (const std::runtime_error&) {
        rejected_version = true;
    }
    expect(rejected_version, "unsupported save format version is rejected");
    std::filesystem::remove(path, error);
}

void test_invalid_and_duplicate_records_are_rejected() {
    auto data = sample_save();
    data.persistent_entities.push_back(data.persistent_entities.front());

    const auto path = test_save_path();
    bool rejected_duplicate = false;
    try {
        SaveGameFile::save(path, data);
    } catch (const std::invalid_argument&) {
        rejected_duplicate = true;
    }
    expect(rejected_duplicate, "duplicate persistent entity IDs are rejected");

    data = sample_save();
    data.game_seconds_of_day = 90000.0;
    bool rejected_clock = false;
    try {
        SaveGameFile::save(path, data);
    } catch (const std::invalid_argument&) {
        rejected_clock = true;
    }
    expect(rejected_clock, "out-of-range game-clock state is rejected");

    data = sample_save();
    data.player_transform.scale.x = 0.0F;
    bool rejected_transform = false;
    try {
        SaveGameFile::save(path, data);
    } catch (const std::invalid_argument&) {
        rejected_transform = true;
    }
    expect(rejected_transform, "invalid player transform is rejected");
}

void test_missing_save_file_is_rejected() {
    const auto path = test_save_path();
    std::error_code error;
    std::filesystem::remove(path, error);

    bool rejected = false;
    try {
        (void)SaveGameFile::load(path);
    } catch (const std::runtime_error&) {
        rejected = true;
    }
    expect(rejected, "missing save file is reported");
}

} // namespace

int main() {
    test_save_round_trip_preserves_world_and_mission_state();
    test_corrupted_payload_is_rejected_by_checksum();
    test_unsupported_version_and_bad_magic_are_rejected();
    test_invalid_and_duplicate_records_are_rejected();
    test_missing_save_file_is_rejected();

    std::cout << "All ShellShock save-system tests passed.\n";
    return EXIT_SUCCESS;
}
