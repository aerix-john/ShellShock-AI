#pragma once

#include "shellshock/gameplay/mission_director.hpp"
#include "shellshock/world/world.hpp"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace shellshock::save {

inline constexpr std::uint32_t format_version = 1U;

struct PersistentEntityRecord final {
    std::uint64_t persistent_id{0U};
    world::EntityKind kind{world::EntityKind::Prop};
    world::WorldTransform transform{};
};

struct SavedMissionProgress final {
    std::uint32_t mission_id{0U};
    gameplay::MissionState state{gameplay::MissionState::Locked};
    std::uint32_t objective_index{0U};
    std::uint32_t objective_progress{0U};
    float remaining_seconds{0.0F};
};

struct SaveGameData final {
    std::uint64_t world_seed{0U};
    std::uint64_t game_day_index{0U};
    double game_seconds_of_day{8.0 * 3600.0};
    double game_time_scale{60.0};
    bool game_paused{false};
    std::uint64_t currency{0U};
    world::WorldTransform player_transform{};
    std::vector<PersistentEntityRecord> persistent_entities;
    std::vector<SavedMissionProgress> missions;
};

class SaveGameFile final {
public:
    // Writes to a temporary file and renames it into place after the complete
    // payload has been flushed. Existing saves are replaced.
    static void save(
        const std::filesystem::path& path,
        const SaveGameData& data);

    // Verifies magic, version, payload length, checksum, and all decoded fields.
    [[nodiscard]] static SaveGameData load(
        const std::filesystem::path& path);
};

} // namespace shellshock::save
