#include "shellshock/arena/race_course.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace shellshock::arena {
namespace {

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

void validate_progress(const RaceProgress& progress, std::size_t checkpoint_count,
                       std::uint32_t total_laps) {
    if (progress.finished) {
        return;
    }

    if (progress.next_checkpoint >= checkpoint_count ||
        progress.completed_laps >= total_laps ||
        !std::isfinite(progress.race_elapsed_seconds) ||
        progress.race_elapsed_seconds < 0.0F ||
        !std::isfinite(progress.current_lap_seconds) ||
        progress.current_lap_seconds < 0.0F ||
        std::isnan(progress.best_lap_seconds) ||
        progress.best_lap_seconds < 0.0F) {
        throw std::invalid_argument("Race progress is not valid for this course");
    }
}

} // namespace

RaceCourse::RaceCourse(
    std::vector<CheckpointGate> checkpoints,
    std::uint32_t total_laps)
    : checkpoints_(std::move(checkpoints)),
      total_laps_(total_laps) {
    if (checkpoints_.empty() || total_laps_ == 0U) {
        throw std::invalid_argument("Race course requires checkpoints and at least one lap");
    }

    for (auto& checkpoint : checkpoints_) {
        if (!finite(checkpoint.center) ||
            !finite(checkpoint.normal) ||
            !std::isfinite(checkpoint.radius) ||
            checkpoint.radius <= 0.0F ||
            checkpoint.normal.length() <= 1.0e-7F) {
            throw std::invalid_argument("Invalid race checkpoint gate");
        }
        checkpoint.normal = checkpoint.normal.normalized();
    }

    if (checkpoints_.size() >
        static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max())) {
        throw std::length_error("Race course has too many checkpoints");
    }
}

bool RaceCourse::crosses_gate(
    const CheckpointGate& gate,
    const geometry::Vec3& previous_position,
    const geometry::Vec3& current_position,
    float& crossing_fraction) noexcept {
    constexpr float plane_epsilon = 1.0e-6F;

    const float previous_distance =
        (previous_position - gate.center).dot(gate.normal);
    const float current_distance =
        (current_position - gate.center).dot(gate.normal);

    // Only count travel from the negative side to the positive side.
    if (previous_distance >= -plane_epsilon ||
        current_distance < 0.0F ||
        current_distance - previous_distance <= plane_epsilon) {
        return false;
    }

    crossing_fraction = -previous_distance /
        (current_distance - previous_distance);
    if (crossing_fraction < 0.0F || crossing_fraction > 1.0F) {
        return false;
    }

    const geometry::Vec3 crossing_position =
        previous_position +
        (current_position - previous_position) * crossing_fraction;
    const geometry::Vec3 from_center = crossing_position - gate.center;
    const geometry::Vec3 radial_offset =
        from_center - gate.normal * from_center.dot(gate.normal);
    return radial_offset.dot(radial_offset) <= gate.radius * gate.radius;
}

void RaceCourse::update(
    RaceProgress& progress,
    const geometry::Vec3& previous_position,
    const geometry::Vec3& current_position,
    float delta_seconds) const {
    if (!finite(previous_position) ||
        !finite(current_position) ||
        !std::isfinite(delta_seconds) ||
        delta_seconds <= 0.0F) {
        throw std::invalid_argument("Race update requires finite positions and positive delta");
    }

    if (progress.finished) {
        return;
    }
    validate_progress(progress, checkpoints_.size(), total_laps_);

    progress.race_elapsed_seconds += delta_seconds;
    progress.current_lap_seconds += delta_seconds;

    float crossing_fraction = 0.0F;
    const auto& expected_gate = checkpoints_[progress.next_checkpoint];
    if (!crosses_gate(expected_gate,
                      previous_position,
                      current_position,
                      crossing_fraction)) {
        return;
    }

    ++progress.next_checkpoint;
    if (progress.next_checkpoint < checkpoint_count()) {
        return;
    }

    const float lap_time_at_crossing =
        progress.current_lap_seconds -
        delta_seconds +
        delta_seconds * crossing_fraction;
    ++progress.completed_laps;
    if (lap_time_at_crossing < progress.best_lap_seconds) {
        progress.best_lap_seconds = lap_time_at_crossing;
    }

    if (progress.completed_laps >= total_laps_) {
        progress.finished = true;
        progress.finish_time_seconds =
            progress.race_elapsed_seconds -
            delta_seconds +
            delta_seconds * crossing_fraction;
        progress.current_lap_seconds = 0.0F;
        return;
    }

    progress.next_checkpoint = 0U;
    progress.current_lap_seconds =
        delta_seconds * (1.0F - crossing_fraction);
}

} // namespace shellshock::arena
