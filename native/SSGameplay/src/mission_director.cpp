#include "shellshock/gameplay/mission_director.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <utility>

namespace shellshock::gameplay {
namespace {

[[nodiscard]] bool valid_objective_type(MissionObjectiveType type) noexcept {
    switch (type) {
    case MissionObjectiveType::ReachLocation:
    case MissionObjectiveType::EnterVehicle:
    case MissionObjectiveType::CompleteRace:
    case MissionObjectiveType::DeliverItem:
    case MissionObjectiveType::TalkToCharacter:
    case MissionObjectiveType::Wait:
        return true;
    }
    return false;
}

void validate_definition(const MissionDefinition& definition) {
    if (definition.id == 0U ||
        definition.title.empty() ||
        definition.objectives.empty()) {
        throw std::invalid_argument("Mission requires a non-zero ID, title, and objectives");
    }

    for (const auto& objective : definition.objectives) {
        if (!valid_objective_type(objective.type) ||
            objective.required_count == 0U ||
            !std::isfinite(objective.duration_seconds) ||
            objective.duration_seconds < 0.0F) {
            throw std::invalid_argument("Mission objective is invalid");
        }

        if (objective.type == MissionObjectiveType::Wait) {
            if (objective.duration_seconds <= 0.0F ||
                objective.required_count != 1U) {
                throw std::invalid_argument("Wait objective requires a positive duration and count of one");
            }
        } else if (objective.duration_seconds != 0.0F) {
            throw std::invalid_argument("Only wait objectives may specify a duration");
        }
    }
}

} // namespace

MissionDirector::Entry& MissionDirector::find(std::uint32_t mission_id) {
    const auto iterator = std::find_if(
        missions_.begin(),
        missions_.end(),
        [mission_id](const Entry& entry) {
            return entry.definition.id == mission_id;
        });
    if (iterator == missions_.end()) {
        throw std::out_of_range("Mission ID does not exist");
    }
    return *iterator;
}

const MissionDirector::Entry& MissionDirector::find(std::uint32_t mission_id) const {
    const auto iterator = std::find_if(
        missions_.begin(),
        missions_.end(),
        [mission_id](const Entry& entry) {
            return entry.definition.id == mission_id;
        });
    if (iterator == missions_.end()) {
        throw std::out_of_range("Mission ID does not exist");
    }
    return *iterator;
}

void MissionDirector::add_mission(MissionDefinition definition) {
    validate_definition(definition);

    if (std::any_of(
            missions_.begin(),
            missions_.end(),
            [&definition](const Entry& entry) {
                return entry.definition.id == definition.id;
            })) {
        throw std::invalid_argument("Mission ID is already registered");
    }

    for (std::size_t index = 0U; index < definition.prerequisites.size(); ++index) {
        const std::uint32_t prerequisite = definition.prerequisites[index];
        if (prerequisite == definition.id ||
            std::find(
                definition.prerequisites.begin(),
                definition.prerequisites.begin() + static_cast<std::ptrdiff_t>(index),
                prerequisite) !=
                definition.prerequisites.begin() + static_cast<std::ptrdiff_t>(index)) {
            throw std::invalid_argument("Mission prerequisites contain a self-reference or duplicate");
        }
        (void)find(prerequisite);
    }

    Entry entry;
    entry.definition = std::move(definition);
    entry.progress.state = entry.definition.prerequisites.empty()
        ? MissionState::Available
        : MissionState::Locked;
    if (entry.definition.objectives[0U].type == MissionObjectiveType::Wait) {
        entry.progress.remaining_seconds =
            entry.definition.objectives[0U].duration_seconds;
    }
    missions_.push_back(std::move(entry));
    refresh_availability();
}

void MissionDirector::start_mission(std::uint32_t mission_id) {
    auto& entry = find(mission_id);
    if (entry.progress.state != MissionState::Available) {
        throw std::logic_error("Mission is not currently available to start");
    }
    entry.progress.state = MissionState::Active;
}

void MissionDirector::fail_mission(std::uint32_t mission_id) {
    auto& entry = find(mission_id);
    if (entry.progress.state != MissionState::Active) {
        throw std::logic_error("Only an active mission can be failed");
    }
    entry.progress.state = MissionState::Failed;
    refresh_availability();
}

void MissionDirector::advance_objective(Entry& entry) {
    ++entry.progress.objective_index;
    entry.progress.objective_progress = 0U;
    entry.progress.remaining_seconds = 0.0F;

    if (entry.progress.objective_index >= entry.definition.objectives.size()) {
        entry.progress.state = MissionState::Completed;
        refresh_availability();
        return;
    }

    const auto& next =
        entry.definition.objectives[entry.progress.objective_index];
    if (next.type == MissionObjectiveType::Wait) {
        entry.progress.remaining_seconds = next.duration_seconds;
    }
}

void MissionDirector::dispatch_event(const MissionEvent& event) {
    if (!valid_objective_type(event.type) ||
        event.type == MissionObjectiveType::Wait ||
        event.amount == 0U) {
        throw std::invalid_argument("Mission event type or amount is invalid");
    }

    for (auto& entry : missions_) {
        if (entry.progress.state != MissionState::Active ||
            entry.progress.objective_index >= entry.definition.objectives.size()) {
            continue;
        }

        const auto& objective =
            entry.definition.objectives[entry.progress.objective_index];
        if (objective.type != event.type || objective.target_id != event.target_id) {
            continue;
        }

        const std::uint32_t remaining =
            objective.required_count - entry.progress.objective_progress;
        if (event.amount >= remaining) {
            advance_objective(entry);
        } else {
            entry.progress.objective_progress += event.amount;
        }
    }
}

void MissionDirector::update(float delta_seconds) {
    if (!std::isfinite(delta_seconds) || delta_seconds < 0.0F) {
        throw std::invalid_argument("Mission update delta must be finite and non-negative");
    }
    if (delta_seconds == 0.0F) {
        return;
    }

    for (auto& entry : missions_) {
        if (entry.progress.state != MissionState::Active) {
            continue;
        }

        float remaining_delta = delta_seconds;
        while (remaining_delta > 0.0F &&
               entry.progress.state == MissionState::Active &&
               entry.progress.objective_index < entry.definition.objectives.size()) {
            const auto& objective =
                entry.definition.objectives[entry.progress.objective_index];
            if (objective.type != MissionObjectiveType::Wait) {
                break;
            }

            if (remaining_delta < entry.progress.remaining_seconds) {
                entry.progress.remaining_seconds -= remaining_delta;
                remaining_delta = 0.0F;
            } else {
                remaining_delta -= entry.progress.remaining_seconds;
                advance_objective(entry);
            }
        }
    }
}

MissionProgress MissionDirector::progress(std::uint32_t mission_id) const {
    return find(mission_id).progress;
}

MissionState MissionDirector::state(std::uint32_t mission_id) const {
    return find(mission_id).progress.state;
}

std::vector<std::uint32_t> MissionDirector::available_missions() const {
    std::vector<std::uint32_t> result;
    for (const auto& entry : missions_) {
        if (entry.progress.state == MissionState::Available) {
            result.push_back(entry.definition.id);
        }
    }
    std::sort(result.begin(), result.end());
    return result;
}

void MissionDirector::refresh_availability() {
    for (auto& entry : missions_) {
        if (entry.progress.state != MissionState::Locked) {
            continue;
        }

        const bool prerequisites_complete = std::all_of(
            entry.definition.prerequisites.begin(),
            entry.definition.prerequisites.end(),
            [this](std::uint32_t prerequisite_id) {
                return find(prerequisite_id).progress.state == MissionState::Completed;
            });
        if (prerequisites_complete) {
            entry.progress.state = MissionState::Available;
        }
    }
}

} // namespace shellshock::gameplay
