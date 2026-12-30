#include "shellshock/world/world.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <stdexcept>

namespace shellshock::world {
namespace {

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

[[nodiscard]] bool valid_kind(EntityKind kind) noexcept {
    switch (kind) {
    case EntityKind::Player:
    case EntityKind::Pedestrian:
    case EntityKind::Vehicle:
    case EntityKind::Prop:
    case EntityKind::MissionActor:
        return true;
    }
    return false;
}

[[nodiscard]] std::int32_t checked_cell_coordinate(float position, float cell_size) {
    const double coordinate = std::floor(
        static_cast<double>(position) / static_cast<double>(cell_size));
    if (!std::isfinite(coordinate) ||
        coordinate < static_cast<double>(std::numeric_limits<std::int32_t>::min()) ||
        coordinate > static_cast<double>(std::numeric_limits<std::int32_t>::max())) {
        throw std::out_of_range("World position is outside the supported cell coordinate range");
    }
    return static_cast<std::int32_t>(coordinate);
}

} // namespace

WorldPartition::WorldPartition(WorldPartitionSettings settings)
    : settings_(settings) {
    if (!std::isfinite(settings_.cell_size) ||
        settings_.cell_size <= 0.0F ||
        settings_.maximum_active_cells == 0U) {
        throw std::invalid_argument("World partition settings are invalid");
    }

    const std::uint64_t diameter =
        static_cast<std::uint64_t>(settings_.streaming_radius_cells) * 2U + 1U;
    if (diameter > std::numeric_limits<std::uint64_t>::max() / diameter) {
        throw std::invalid_argument("World streaming radius is too large");
    }
    const std::uint64_t maximum_square = diameter * diameter;
    if (maximum_square > settings_.maximum_active_cells) {
        throw std::invalid_argument(
            "Maximum active cells is too small for the configured streaming radius");
    }
}

WorldCell WorldPartition::cell_for_position(
    const geometry::Vec3& world_position,
    float cell_size) {
    if (!finite(world_position) ||
        !std::isfinite(cell_size) ||
        cell_size <= 0.0F) {
        throw std::invalid_argument("World cell lookup requires finite position and positive cell size");
    }
    return {
        checked_cell_coordinate(world_position.x, cell_size),
        checked_cell_coordinate(world_position.z, cell_size)
    };
}

StreamingDelta WorldPartition::update_focus(const geometry::Vec3& world_position) {
    const WorldCell next_focus =
        cell_for_position(world_position, settings_.cell_size);
    const auto radius = static_cast<std::int64_t>(settings_.streaming_radius_cells);

    const std::uint64_t diameter =
        static_cast<std::uint64_t>(settings_.streaming_radius_cells) * 2U + 1U;
    const std::size_t neighborhood_capacity =
        static_cast<std::size_t>(diameter * diameter);
    std::vector<WorldCell> desired_cells;
    desired_cells.reserve(neighborhood_capacity);

    for (std::int64_t z_offset = -radius; z_offset <= radius; ++z_offset) {
        for (std::int64_t x_offset = -radius; x_offset <= radius; ++x_offset) {
            const auto x = static_cast<std::int64_t>(next_focus.x) + x_offset;
            const auto z = static_cast<std::int64_t>(next_focus.z) + z_offset;
            if (x < std::numeric_limits<std::int32_t>::min() ||
                x > std::numeric_limits<std::int32_t>::max() ||
                z < std::numeric_limits<std::int32_t>::min() ||
                z > std::numeric_limits<std::int32_t>::max()) {
                continue;
            }
            desired_cells.push_back({
                static_cast<std::int32_t>(x),
                static_cast<std::int32_t>(z)
            });
        }
    }

    std::sort(desired_cells.begin(), desired_cells.end());
    desired_cells.erase(
        std::unique(desired_cells.begin(), desired_cells.end()),
        desired_cells.end());

    StreamingDelta delta;
    std::set_difference(
        desired_cells.begin(), desired_cells.end(),
        active_cells_.begin(), active_cells_.end(),
        std::back_inserter(delta.loaded));
    std::set_difference(
        active_cells_.begin(), active_cells_.end(),
        desired_cells.begin(), desired_cells.end(),
        std::back_inserter(delta.unloaded));

    active_cells_ = std::move(desired_cells);
    focus_cell_ = next_focus;
    return delta;
}

bool WorldPartition::is_loaded(WorldCell cell) const noexcept {
    return std::binary_search(active_cells_.begin(), active_cells_.end(), cell);
}

WorldTransform EntityRegistry::validate_transform(
    const WorldTransform& transform) {
    if (!finite(transform.position) ||
        !finite(transform.scale) ||
        transform.scale.x <= 0.0F ||
        transform.scale.y <= 0.0F ||
        transform.scale.z <= 0.0F) {
        throw std::invalid_argument("World transform position and scale must be finite and positive");
    }

    return {
        transform.position,
        transform.orientation.normalized(),
        transform.scale
    };
}

void EntityRegistry::validate_kind(EntityKind kind) {
    if (!valid_kind(kind)) {
        throw std::invalid_argument("Unknown world entity kind");
    }
}

EntityRegistry::Slot& EntityRegistry::slot(EntityHandle handle) {
    const auto index = static_cast<std::size_t>(handle.index);
    if (index >= slots_.size() ||
        !slots_[index].active ||
        slots_[index].generation != handle.generation) {
        throw std::out_of_range("Entity handle is stale or does not exist");
    }
    return slots_[index];
}

const EntityRegistry::Slot& EntityRegistry::slot(EntityHandle handle) const {
    const auto index = static_cast<std::size_t>(handle.index);
    if (index >= slots_.size() ||
        !slots_[index].active ||
        slots_[index].generation != handle.generation) {
        throw std::out_of_range("Entity handle is stale or does not exist");
    }
    return slots_[index];
}

EntityHandle EntityRegistry::create(const WorldEntityDesc& description) {
    validate_kind(description.kind);
    const WorldTransform transform = validate_transform(description.transform);

    std::uint32_t index = 0U;
    if (!free_indices_.empty()) {
        index = free_indices_.back();
        free_indices_.pop_back();
    } else {
        if (slots_.size() >=
            static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max())) {
            throw std::length_error("World entity registry reached its entity limit");
        }
        index = static_cast<std::uint32_t>(slots_.size());
        slots_.push_back({});
    }

    auto& target = slots_[index];
    target.active = true;
    target.entity = {description.kind, transform, description.persistent};
    ++active_count_;
    return {index, target.generation};
}

void EntityRegistry::destroy(EntityHandle handle) {
    auto& target = slot(handle);
    target.active = false;
    target.entity = {};
    ++target.generation;
    if (target.generation == 0U) {
        target.generation = 1U;
    }
    free_indices_.push_back(handle.index);
    --active_count_;
}

void EntityRegistry::set_transform(
    EntityHandle handle,
    const WorldTransform& transform) {
    slot(handle).entity.transform = validate_transform(transform);
}

WorldEntity& EntityRegistry::get(EntityHandle handle) {
    return slot(handle).entity;
}

const WorldEntity& EntityRegistry::get(EntityHandle handle) const {
    return slot(handle).entity;
}

std::vector<EntityHandle> EntityRegistry::entities_in_cell(
    WorldCell cell,
    float cell_size) const {
    if (!std::isfinite(cell_size) || cell_size <= 0.0F) {
        throw std::invalid_argument("Entity cell query requires positive finite cell size");
    }

    std::vector<EntityHandle> result;
    for (std::size_t index = 0U; index < slots_.size(); ++index) {
        const auto& candidate = slots_[index];
        if (!candidate.active) {
            continue;
        }
        const WorldCell candidate_cell =
            WorldPartition::cell_for_position(candidate.entity.transform.position, cell_size);
        if (candidate_cell == cell) {
            result.push_back({
                static_cast<std::uint32_t>(index),
                candidate.generation
            });
        }
    }
    return result;
}

std::vector<EntityHandle> EntityRegistry::entities_of_kind(EntityKind kind) const {
    validate_kind(kind);
    std::vector<EntityHandle> result;
    for (std::size_t index = 0U; index < slots_.size(); ++index) {
        const auto& candidate = slots_[index];
        if (candidate.active && candidate.entity.kind == kind) {
            result.push_back({
                static_cast<std::uint32_t>(index),
                candidate.generation
            });
        }
    }
    return result;
}

GameClock::GameClock(double seconds_of_day)
    : seconds_of_day_(seconds_of_day) {
    if (!std::isfinite(seconds_of_day_) ||
        seconds_of_day_ < 0.0 ||
        seconds_of_day_ >= seconds_per_day) {
        throw std::invalid_argument("Initial game time must be within one day");
    }
}

void GameClock::advance(double real_delta_seconds) {
    if (!std::isfinite(real_delta_seconds) || real_delta_seconds < 0.0) {
        throw std::invalid_argument("Game clock delta must be finite and non-negative");
    }
    if (paused_ || time_scale_ == 0.0 || real_delta_seconds == 0.0) {
        return;
    }

    const double scaled_delta = real_delta_seconds * time_scale_;
    if (!std::isfinite(scaled_delta)) {
        throw std::overflow_error("Scaled game clock delta overflowed");
    }

    const double total = seconds_of_day_ + scaled_delta;
    if (!std::isfinite(total)) {
        throw std::overflow_error("Game clock total time overflowed");
    }
    const long double completed_days = std::floor(
        static_cast<long double>(total) /
        static_cast<long double>(seconds_per_day));
    const long double available_days = static_cast<long double>(
        std::numeric_limits<std::uint64_t>::max() - day_index_);
    if (completed_days > available_days) {
        throw std::overflow_error("Game day counter overflowed");
    }

    day_index_ += static_cast<std::uint64_t>(completed_days);
    seconds_of_day_ = std::fmod(total, seconds_per_day);
}

void GameClock::set_time_of_day(double seconds_of_day) {
    if (!std::isfinite(seconds_of_day) ||
        seconds_of_day < 0.0 ||
        seconds_of_day >= seconds_per_day) {
        throw std::invalid_argument("Game time must be within one day");
    }
    seconds_of_day_ = seconds_of_day;
}

void GameClock::set_time_scale(double scale) {
    if (!std::isfinite(scale) || scale < 0.0 || scale > 1000.0) {
        throw std::invalid_argument("Game time scale must be within [0, 1000]");
    }
    time_scale_ = scale;
}

std::uint32_t GameClock::hour() const noexcept {
    return static_cast<std::uint32_t>(seconds_of_day_ / 3600.0);
}

std::uint32_t GameClock::minute() const noexcept {
    const double within_hour = seconds_of_day_ -
        static_cast<double>(hour()) * 3600.0;
    return static_cast<std::uint32_t>(within_hour / 60.0);
}

double GameClock::second() const noexcept {
    const double within_minute =
        seconds_of_day_ -
        static_cast<double>(hour()) * 3600.0 -
        static_cast<double>(minute()) * 60.0;
    return within_minute;
}

} // namespace shellshock::world
