#pragma once

#include "shellshock/geometry/vec3.hpp"

#include <cstdint>
#include <limits>
#include <vector>

namespace shellshock::arena {

struct CheckpointGate final {
    geometry::Vec3 center{};
    geometry::Vec3 normal{1.0F, 0.0F, 0.0F};
    float radius{1.0F};
};

struct RaceProgress final {
    std::uint32_t next_checkpoint{0U};
    std::uint32_t completed_laps{0U};
    float race_elapsed_seconds{0.0F};
    float current_lap_seconds{0.0F};
    float best_lap_seconds{std::numeric_limits<float>::infinity()};
    float finish_time_seconds{std::numeric_limits<float>::infinity()};
    bool finished{false};
};

class RaceCourse final {
public:
    explicit RaceCourse(
        std::vector<CheckpointGate> checkpoints,
        std::uint32_t total_laps = 3U);

    // Updates one participant from its previous to current world position.
    // A gate counts only when crossed in its forward direction and within
    // the circular checkpoint opening.
    void update(
        RaceProgress& progress,
        const geometry::Vec3& previous_position,
        const geometry::Vec3& current_position,
        float delta_seconds) const;

    [[nodiscard]] std::uint32_t checkpoint_count() const noexcept {
        return static_cast<std::uint32_t>(checkpoints_.size());
    }
    [[nodiscard]] std::uint32_t total_laps() const noexcept { return total_laps_; }
    [[nodiscard]] const std::vector<CheckpointGate>& checkpoints() const noexcept {
        return checkpoints_;
    }

private:
    [[nodiscard]] static bool crosses_gate(
        const CheckpointGate& gate,
        const geometry::Vec3& previous_position,
        const geometry::Vec3& current_position,
        float& crossing_fraction) noexcept;

    std::vector<CheckpointGate> checkpoints_;
    std::uint32_t total_laps_;
};

} // namespace shellshock::arena
