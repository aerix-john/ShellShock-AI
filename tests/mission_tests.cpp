#include "shellshock/gameplay/mission_director.hpp"

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <utility>
#include <vector>

namespace {

using shellshock::gameplay::MissionDefinition;
using shellshock::gameplay::MissionDirector;
using shellshock::gameplay::MissionEvent;
using shellshock::gameplay::MissionObjectiveDesc;
using shellshock::gameplay::MissionObjectiveType;
using shellshock::gameplay::MissionState;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

MissionDefinition make_mission(
    std::uint32_t id,
    std::string title,
    std::vector<MissionObjectiveDesc> objectives) {
    MissionDefinition definition;
    definition.id = id;
    definition.title = std::move(title);
    definition.objectives = std::move(objectives);
    return definition;
}

void test_mission_starts_and_completes_sequential_objectives() {
    MissionDirector director;
    director.add_mission(make_mission(
        1U,
        "First Delivery",
        {
            {MissionObjectiveType::ReachLocation, 100U, 1U, 0.0F},
            {MissionObjectiveType::EnterVehicle, 20U, 1U, 0.0F},
            {MissionObjectiveType::DeliverItem, 5U, 2U, 0.0F}
        }));

    expect(director.state(1U) == MissionState::Available,
           "mission without prerequisites starts available");
    director.start_mission(1U);
    expect(director.state(1U) == MissionState::Active,
           "starting mission enters active state");

    director.dispatch_event({MissionObjectiveType::ReachLocation, 999U, 1U});
    expect(director.progress(1U).objective_index == 0U,
           "events for another location do not advance objective");

    director.dispatch_event({MissionObjectiveType::ReachLocation, 100U, 1U});
    expect(director.progress(1U).objective_index == 1U,
           "matching location event advances to the next objective");

    director.dispatch_event({MissionObjectiveType::EnterVehicle, 20U, 1U});
    expect(director.progress(1U).objective_index == 2U,
           "entering the required vehicle advances the objective");

    director.dispatch_event({MissionObjectiveType::DeliverItem, 5U, 1U});
    expect(director.progress(1U).objective_progress == 1U,
           "counted objective records partial progress");
    director.dispatch_event({MissionObjectiveType::DeliverItem, 5U, 3U});
    expect(director.state(1U) == MissionState::Completed,
           "reaching the required count completes the mission");
}

void test_prerequisites_unlock_following_missions() {
    MissionDirector director;
    director.add_mission(make_mission(
        10U, "Explore the District",
        {{MissionObjectiveType::ReachLocation, 1U, 1U, 0.0F}}));

    auto follow_up = make_mission(
        20U, "Meet the Courier",
        {{MissionObjectiveType::TalkToCharacter, 7U, 1U, 0.0F}});
    follow_up.prerequisites = {10U};
    director.add_mission(std::move(follow_up));

    expect(director.state(20U) == MissionState::Locked,
           "mission with incomplete prerequisite is locked");
    expect(director.available_missions().size() == 1U,
           "only the first mission is available");

    director.start_mission(10U);
    director.dispatch_event({MissionObjectiveType::ReachLocation, 1U, 1U});

    expect(director.state(20U) == MissionState::Available,
           "completing prerequisite unlocks the follow-up mission");
    director.start_mission(20U);
}

void test_wait_objectives_advance_using_simulation_time() {
    MissionDirector director;
    director.add_mission(make_mission(
        30U,
        "Wait for the Shuttle",
        {
            {MissionObjectiveType::Wait, 0U, 1U, 0.5F},
            {MissionObjectiveType::ReachLocation, 3U, 1U, 0.0F}
        }));
    director.start_mission(30U);

    director.update(0.2F);
    expect(director.progress(30U).remaining_seconds > 0.29F &&
               director.progress(30U).remaining_seconds < 0.31F,
           "timed objective counts down by simulation delta");

    director.update(0.31F);
    expect(director.progress(30U).objective_index == 1U,
           "wait objective advances when its duration expires");

    director.dispatch_event({MissionObjectiveType::ReachLocation, 3U, 1U});
    expect(director.state(30U) == MissionState::Completed,
           "event objective completes after timed objective");
}

void test_wait_delta_can_complete_multiple_waits() {
    MissionDirector director;
    director.add_mission(make_mission(
        31U,
        "Ride the Lift",
        {
            {MissionObjectiveType::Wait, 0U, 1U, 0.25F},
            {MissionObjectiveType::Wait, 0U, 1U, 0.25F},
            {MissionObjectiveType::ReachLocation, 9U, 1U, 0.0F}
        }));
    director.start_mission(31U);

    director.update(0.4F);
    expect(director.progress(31U).objective_index == 1U,
           "long frame carries its remainder into the next timed objective");
    expect(director.progress(31U).remaining_seconds > 0.09F &&
               director.progress(31U).remaining_seconds < 0.11F,
           "carried time leaves the expected remainder on the next wait");
}

void test_mission_failure_and_validation() {
    MissionDirector director;
    director.add_mission(make_mission(
        40U,
        "Optional Challenge",
        {{MissionObjectiveType::CompleteRace, 2U, 1U, 0.0F}}));
    director.start_mission(40U);
    director.fail_mission(40U);
    expect(director.state(40U) == MissionState::Failed,
           "active mission can be marked failed");

    bool rejected_duplicate = false;
    try {
        director.add_mission(make_mission(
            40U, "Duplicate",
            {{MissionObjectiveType::ReachLocation, 1U, 1U, 0.0F}}));
    } catch (const std::invalid_argument&) {
        rejected_duplicate = true;
    }
    expect(rejected_duplicate, "duplicate mission ID is rejected");

    bool rejected_wait = false;
    try {
        director.add_mission(make_mission(
            50U, "Invalid Wait",
            {{MissionObjectiveType::Wait, 0U, 1U, 0.0F}}));
    } catch (const std::invalid_argument&) {
        rejected_wait = true;
    }
    expect(rejected_wait, "wait objective requires positive duration");

    bool rejected_event = false;
    try {
        director.dispatch_event({MissionObjectiveType::Wait, 0U, 1U});
    } catch (const std::invalid_argument&) {
        rejected_event = true;
    }
    expect(rejected_event, "wait objective cannot be completed by an event");
}

void test_mission_ids_and_lifecycle_are_validated() {
    MissionDirector director;
    bool rejected_unknown = false;
    try {
        director.start_mission(999U);
    } catch (const std::out_of_range&) {
        rejected_unknown = true;
    }
    expect(rejected_unknown, "unknown mission ID is rejected");

    director.add_mission(make_mission(
        60U, "Reach the Park",
        {{MissionObjectiveType::ReachLocation, 1U, 1U, 0.0F}}));
    bool rejected_start_twice = false;
    director.start_mission(60U);
    try {
        director.start_mission(60U);
    } catch (const std::logic_error&) {
        rejected_start_twice = true;
    }
    expect(rejected_start_twice, "active mission cannot be started twice");

    bool rejected_negative_delta = false;
    try {
        director.update(-0.1F);
    } catch (const std::invalid_argument&) {
        rejected_negative_delta = true;
    }
    expect(rejected_negative_delta, "negative mission update delta is rejected");
}

} // namespace

int main() {
    test_mission_starts_and_completes_sequential_objectives();
    test_prerequisites_unlock_following_missions();
    test_wait_objectives_advance_using_simulation_time();
    test_wait_delta_can_complete_multiple_waits();
    test_mission_failure_and_validation();
    test_mission_ids_and_lifecycle_are_validated();

    std::cout << "All ShellShock mission tests passed.\n";
    return EXIT_SUCCESS;
}
