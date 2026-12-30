#pragma once

#include <cstddef>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace shellshock::gameplay {

enum class MissionObjectiveType : std::uint8_t {
    ReachLocation,
    EnterVehicle,
    CompleteRace,
    DeliverItem,
    TalkToCharacter,
    Wait
};

enum class MissionState : std::uint8_t {
    Locked,
    Available,
    Active,
    Completed,
    Failed
};

struct MissionObjectiveDesc final {
    MissionObjectiveType type{MissionObjectiveType::ReachLocation};
    std::uint32_t target_id{0U};
    std::uint32_t required_count{1U};
    float duration_seconds{0.0F};
};

struct MissionDefinition final {
    std::uint32_t id{0U};
    std::string title;
    std::vector<std::uint32_t> prerequisites;
    std::vector<MissionObjectiveDesc> objectives;
};

struct MissionEvent final {
    MissionObjectiveType type{MissionObjectiveType::ReachLocation};
    std::uint32_t target_id{0U};
    std::uint32_t amount{1U};
};

struct MissionProgress final {
    MissionState state{MissionState::Locked};
    std::uint32_t objective_index{0U};
    std::uint32_t objective_progress{0U};
    float remaining_seconds{0.0F};
};

class MissionDirector final {
public:
    void add_mission(MissionDefinition definition);
    void start_mission(std::uint32_t mission_id);
    void fail_mission(std::uint32_t mission_id);

    // Dispatches a gameplay event to active missions whose current objective
    // matches both event type and target ID.
    void dispatch_event(const MissionEvent& event);
    // Advances timed objectives. Delta may be zero, but cannot be negative.
    void update(float delta_seconds);

    [[nodiscard]] MissionProgress progress(std::uint32_t mission_id) const;
    [[nodiscard]] MissionState state(std::uint32_t mission_id) const;
    [[nodiscard]] std::vector<std::uint32_t> available_missions() const;
    [[nodiscard]] std::size_t mission_count() const noexcept {
        return missions_.size();
    }

private:
    struct Entry final {
        MissionDefinition definition;
        MissionProgress progress;
    };

    [[nodiscard]] Entry& find(std::uint32_t mission_id);
    [[nodiscard]] const Entry& find(std::uint32_t mission_id) const;
    void advance_objective(Entry& entry);
    void refresh_availability();

    std::vector<Entry> missions_;
};

} // namespace shellshock::gameplay
