#pragma once

#include "shellshock/arena/race_course.hpp"

#include <cstdint>
#include <vector>

namespace shellshock::arena {

using ParticipantId = std::uint32_t;

struct LeaderboardEntry final {
    std::uint32_t rank{0U};
    ParticipantId participant_id{0U};
    std::uint32_t completed_laps{0U};
    std::uint32_t next_checkpoint{0U};
    bool finished{false};
    float race_elapsed_seconds{0.0F};
    float finish_time_seconds{0.0F};
    float best_lap_seconds{0.0F};
};

class RaceSession final {
public:
    explicit RaceSession(RaceCourse course);

    [[nodiscard]] ParticipantId register_participant(
        const geometry::Vec3& starting_position);
    void update_participant(
        ParticipantId participant_id,
        const geometry::Vec3& current_position,
        float delta_seconds);

    [[nodiscard]] const RaceProgress& progress(ParticipantId participant_id) const;
    [[nodiscard]] std::vector<LeaderboardEntry> leaderboard() const;
    [[nodiscard]] bool all_finished() const noexcept;
    [[nodiscard]] std::size_t participant_count() const noexcept {
        return participants_.size();
    }
    [[nodiscard]] const RaceCourse& course() const noexcept { return course_; }

private:
    struct Participant final {
        ParticipantId id{0U};
        geometry::Vec3 previous_position{};
        RaceProgress progress{};
    };

    [[nodiscard]] Participant& participant(ParticipantId id);
    [[nodiscard]] const Participant& participant(ParticipantId id) const;

    RaceCourse course_;
    std::vector<Participant> participants_;
};

} // namespace shellshock::arena
