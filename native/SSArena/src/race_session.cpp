#include "shellshock/arena/race_session.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace shellshock::arena {
namespace {

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

} // namespace

RaceSession::RaceSession(RaceCourse course)
    : course_(std::move(course)) {}

ParticipantId RaceSession::register_participant(
    const geometry::Vec3& starting_position) {
    if (!finite(starting_position)) {
        throw std::invalid_argument("Participant starting position must be finite");
    }
    if (participants_.size() >=
        static_cast<std::size_t>(std::numeric_limits<ParticipantId>::max())) {
        throw std::length_error("Race session has reached its participant limit");
    }

    const auto id = static_cast<ParticipantId>(participants_.size());
    participants_.push_back(Participant{id, starting_position, {}});
    return id;
}

RaceSession::Participant& RaceSession::participant(ParticipantId id) {
    const auto index = static_cast<std::size_t>(id);
    if (index >= participants_.size()) {
        throw std::out_of_range("Race participant ID is out of range");
    }
    return participants_[index];
}

const RaceSession::Participant& RaceSession::participant(ParticipantId id) const {
    const auto index = static_cast<std::size_t>(id);
    if (index >= participants_.size()) {
        throw std::out_of_range("Race participant ID is out of range");
    }
    return participants_[index];
}

void RaceSession::update_participant(
    ParticipantId participant_id,
    const geometry::Vec3& current_position,
    float delta_seconds) {
    auto& racer = participant(participant_id);
    course_.update(
        racer.progress,
        racer.previous_position,
        current_position,
        delta_seconds);
    racer.previous_position = current_position;
}

const RaceProgress& RaceSession::progress(ParticipantId participant_id) const {
    return participant(participant_id).progress;
}

std::vector<LeaderboardEntry> RaceSession::leaderboard() const {
    std::vector<LeaderboardEntry> entries;
    entries.reserve(participants_.size());

    for (const auto& racer : participants_) {
        entries.push_back({
            0U,
            racer.id,
            racer.progress.completed_laps,
            racer.progress.next_checkpoint,
            racer.progress.finished,
            racer.progress.race_elapsed_seconds,
            racer.progress.finish_time_seconds,
            racer.progress.best_lap_seconds
        });
    }

    std::sort(entries.begin(), entries.end(),
        [](const LeaderboardEntry& lhs, const LeaderboardEntry& rhs) {
            if (lhs.finished != rhs.finished) {
                return lhs.finished;
            }
            if (lhs.finished && rhs.finished &&
                lhs.finish_time_seconds != rhs.finish_time_seconds) {
                return lhs.finish_time_seconds < rhs.finish_time_seconds;
            }
            if (!lhs.finished) {
                if (lhs.completed_laps != rhs.completed_laps) {
                    return lhs.completed_laps > rhs.completed_laps;
                }
                if (lhs.next_checkpoint != rhs.next_checkpoint) {
                    return lhs.next_checkpoint > rhs.next_checkpoint;
                }
                if (lhs.race_elapsed_seconds != rhs.race_elapsed_seconds) {
                    return lhs.race_elapsed_seconds < rhs.race_elapsed_seconds;
                }
            }
            return lhs.participant_id < rhs.participant_id;
        });

    for (std::size_t index = 0U; index < entries.size(); ++index) {
        entries[index].rank = static_cast<std::uint32_t>(index + 1U);
    }
    return entries;
}

bool RaceSession::all_finished() const noexcept {
    return !participants_.empty() &&
        std::all_of(
            participants_.begin(),
            participants_.end(),
            [](const Participant& racer) { return racer.progress.finished; });
}

} // namespace shellshock::arena
