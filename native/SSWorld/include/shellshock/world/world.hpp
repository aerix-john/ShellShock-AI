#pragma once

#include "shellshock/geometry/quaternion.hpp"
#include "shellshock/geometry/vec3.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace shellshock::world {

struct WorldCell final {
    std::int32_t x{0};
    std::int32_t z{0};

    [[nodiscard]] constexpr bool operator==(const WorldCell&) const noexcept = default;
    [[nodiscard]] constexpr bool operator<(const WorldCell& rhs) const noexcept {
        return x < rhs.x || (x == rhs.x && z < rhs.z);
    }
};

struct WorldPartitionSettings final {
    float cell_size{256.0F};
    std::uint32_t streaming_radius_cells{2U};
    std::uint32_t maximum_active_cells{64U};
};

struct StreamingDelta final {
    std::vector<WorldCell> loaded;
    std::vector<WorldCell> unloaded;
};

class WorldPartition final {
public:
    explicit WorldPartition(WorldPartitionSettings settings = {});

    [[nodiscard]] StreamingDelta update_focus(const geometry::Vec3& world_position);
    [[nodiscard]] bool is_loaded(WorldCell cell) const noexcept;
    [[nodiscard]] const std::vector<WorldCell>& active_cells() const noexcept {
        return active_cells_;
    }
    [[nodiscard]] WorldCell focus_cell() const noexcept { return focus_cell_; }
    [[nodiscard]] const WorldPartitionSettings& settings() const noexcept {
        return settings_;
    }

    [[nodiscard]] static WorldCell cell_for_position(
        const geometry::Vec3& world_position,
        float cell_size);

private:
    WorldPartitionSettings settings_;
    WorldCell focus_cell_{};
    std::vector<WorldCell> active_cells_;
};

enum class EntityKind : std::uint8_t {
    Player,
    Pedestrian,
    Vehicle,
    Prop,
    MissionActor
};

struct EntityHandle final {
    std::uint32_t index{0U};
    std::uint32_t generation{0U};

    [[nodiscard]] constexpr bool operator==(const EntityHandle&) const noexcept = default;
};

struct WorldTransform final {
    geometry::Vec3 position{};
    geometry::Quaternion orientation{};
    geometry::Vec3 scale{1.0F, 1.0F, 1.0F};
};

struct WorldEntityDesc final {
    EntityKind kind{EntityKind::Prop};
    WorldTransform transform{};
    bool persistent{false};
};

struct WorldEntity final {
    EntityKind kind{EntityKind::Prop};
    WorldTransform transform{};
    bool persistent{false};
};

class EntityRegistry final {
public:
    [[nodiscard]] EntityHandle create(const WorldEntityDesc& description);
    void destroy(EntityHandle handle);
    void set_transform(EntityHandle handle, const WorldTransform& transform);

    [[nodiscard]] WorldEntity& get(EntityHandle handle);
    [[nodiscard]] const WorldEntity& get(EntityHandle handle) const;
    [[nodiscard]] std::vector<EntityHandle> entities_in_cell(
        WorldCell cell,
        float cell_size) const;
    [[nodiscard]] std::vector<EntityHandle> entities_of_kind(EntityKind kind) const;
    [[nodiscard]] std::size_t active_count() const noexcept { return active_count_; }

private:
    struct Slot final {
        std::uint32_t generation{1U};
        bool active{false};
        WorldEntity entity{};
    };

    [[nodiscard]] Slot& slot(EntityHandle handle);
    [[nodiscard]] const Slot& slot(EntityHandle handle) const;
    [[nodiscard]] static WorldTransform validate_transform(
        const WorldTransform& transform);
    static void validate_kind(EntityKind kind);

    std::vector<Slot> slots_;
    std::vector<std::uint32_t> free_indices_;
    std::size_t active_count_{0U};
};

class GameClock final {
public:
    static constexpr double seconds_per_day = 86400.0;

    explicit GameClock(double seconds_of_day = 8.0 * 3600.0);

    void advance(double real_delta_seconds);
    void set_time_of_day(double seconds_of_day);
    void set_time_scale(double scale);
    void set_paused(bool paused) noexcept { paused_ = paused; }

    [[nodiscard]] double seconds_of_day() const noexcept { return seconds_of_day_; }
    [[nodiscard]] double time_scale() const noexcept { return time_scale_; }
    [[nodiscard]] std::uint64_t day_index() const noexcept { return day_index_; }
    [[nodiscard]] bool paused() const noexcept { return paused_; }
    [[nodiscard]] std::uint32_t hour() const noexcept;
    [[nodiscard]] std::uint32_t minute() const noexcept;
    [[nodiscard]] double second() const noexcept;

private:
    double seconds_of_day_;
    double time_scale_{60.0};
    std::uint64_t day_index_{0U};
    bool paused_{false};
};

} // namespace shellshock::world
