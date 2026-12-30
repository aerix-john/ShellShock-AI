#include "shellshock/world/interior_portals.hpp"

#include <array>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {

using shellshock::world::EntityHandle;
using shellshock::world::InteriorDefinition;
using shellshock::world::InteriorId;
using shellshock::world::InteriorPortalSystem;
using shellshock::world::InteriorTransitionStatus;
using shellshock::world::WorldCell;
using shellshock::world::WorldStreamer;
using shellshock::world::StreamingSettings;
using shellshock::world::WorldTransform;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

std::filesystem::path write_package(
    std::string_view name,
    bool valid = true) {
    const auto path = std::filesystem::temp_directory_path() / name;
    const std::array<std::byte, 16U> bytes{{
        valid ? std::byte{'S'} : std::byte{'X'},
        valid ? std::byte{'S'} : std::byte{'X'},
        valid ? std::byte{'C'} : std::byte{'X'},
        valid ? std::byte{'E'} : std::byte{'X'},
        valid ? std::byte{'L'} : std::byte{'X'},
        valid ? std::byte{'L'} : std::byte{'X'},
        std::byte{'0'}, std::byte{'1'},
        std::byte{1}, std::byte{0}, std::byte{0}, std::byte{0},
        std::byte{0}, std::byte{0}, std::byte{0}, std::byte{0}
    }};
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(
        reinterpret_cast<const char*>(bytes.data()),
        static_cast<std::streamsize>(bytes.size()));
    output.close();
    return path;
}

InteriorDefinition make_definition(
    InteriorId id,
    WorldCell cell,
    const std::filesystem::path& package_path) {
    InteriorDefinition result;
    result.id = id;
    result.package_cell = cell;
    result.package_path = package_path;
    result.exterior_portal.position = {0.0F, 0.0F, 0.0F};
    result.interior_spawn.position = {100.0F, 2.0F, 100.0F};
    result.exterior_return.position = {1.5F, 0.0F, 0.0F};
    result.interaction_radius = 3.0F;
    return result;
}

void test_enter_loads_interior_then_transitions_actor() {
    const auto path = write_package("shellshock_interior_entry.sscell");
    WorldStreamer streamer{StreamingSettings{256U, 1U}};
    InteriorPortalSystem interiors{streamer};
    const WorldCell cell{2000000, -2000000};
    interiors.register_interior(make_definition(1U, cell, path));

    WorldTransform actor_transform;
    const EntityHandle actor{1U, 1U};
    const auto begin = interiors.request_enter(actor, 1U, actor_transform);
    expect(begin.status == InteriorTransitionStatus::Loading &&
               interiors.is_pending(actor),
           "actor starts asynchronous interior loading");

    streamer.wait_idle();
    const auto events = interiors.update();
    expect(events.size() == 1U &&
               events[0U].status == InteriorTransitionStatus::Entered &&
               events[0U].destination.position.x == 100.0F,
           "actor enters at the interior spawn transform after loading");
    expect(interiors.current_interior(actor) == 1U &&
               interiors.occupant_count(1U) == 1U,
           "interior occupancy is tracked");

    const auto exit = interiors.request_exit(actor);
    expect(exit.status == InteriorTransitionStatus::Exited &&
               exit.destination.position.x == 1.5F &&
               !interiors.current_interior(actor).has_value(),
           "actor exits at the configured exterior return transform");
    expect(!streamer.is_loaded(cell),
           "last occupant exiting unloads the interior package");

    std::error_code error;
    std::filesystem::remove(path, error);
}

void test_multiple_actors_share_one_loaded_interior() {
    const auto path = write_package("shellshock_shared_interior.sscell");
    WorldStreamer streamer{StreamingSettings{256U, 1U}};
    InteriorPortalSystem interiors{streamer};
    const WorldCell cell{2000001, -2000000};
    interiors.register_interior(make_definition(2U, cell, path));

    WorldTransform actor_transform;
    const EntityHandle first{2U, 1U};
    const EntityHandle second{3U, 1U};
    expect(interiors.request_enter(first, 2U, actor_transform).status ==
               InteriorTransitionStatus::Loading,
           "first actor begins loading the interior");
    expect(interiors.request_enter(second, 2U, actor_transform).status ==
               InteriorTransitionStatus::Loading,
           "second actor joins the pending package load");

    streamer.wait_idle();
    const auto events = interiors.update();
    expect(events.size() == 2U && interiors.occupant_count(2U) == 2U,
           "both actors enter the same loaded interior");

    (void)interiors.request_exit(first);
    expect(streamer.is_loaded(cell),
           "interior stays loaded while another occupant remains");
    (void)interiors.request_exit(second);
    expect(!streamer.is_loaded(cell),
           "interior unloads after the last occupant exits");

    std::error_code error;
    std::filesystem::remove(path, error);
}

void test_portal_range_and_memory_budget_are_enforced() {
    const auto path = write_package("shellshock_budget_interior.sscell");
    WorldStreamer streamer{StreamingSettings{8U, 1U}};
    InteriorPortalSystem interiors{streamer};
    interiors.register_interior(
        make_definition(3U, {2000002, -2000000}, path));

    WorldTransform far_actor;
    far_actor.position = {50.0F, 0.0F, 50.0F};
    const auto out_of_range =
        interiors.request_enter({4U, 1U}, 3U, far_actor);
    expect(out_of_range.status == InteriorTransitionStatus::Rejected,
           "actor outside the interaction radius cannot enter");

    WorldTransform nearby_actor;
    const auto over_budget =
        interiors.request_enter({5U, 1U}, 3U, nearby_actor);
    expect(over_budget.status == InteriorTransitionStatus::Rejected,
           "interior package larger than the budget is rejected");

    std::error_code error;
    std::filesystem::remove(path, error);
}

void test_invalid_package_emits_failed_transition() {
    const auto path =
        write_package("shellshock_invalid_interior.sscell", false);
    WorldStreamer streamer{StreamingSettings{256U, 1U}};
    InteriorPortalSystem interiors{streamer};
    interiors.register_interior(
        make_definition(4U, {2000003, -2000000}, path));

    WorldTransform actor_transform;
    const EntityHandle actor{6U, 1U};
    expect(interiors.request_enter(actor, 4U, actor_transform).status ==
               InteriorTransitionStatus::Loading,
           "invalid package is submitted for background validation");

    streamer.wait_idle();
    const auto events = interiors.update();
    expect(events.size() == 1U &&
               events[0U].status == InteriorTransitionStatus::Failed &&
               !interiors.is_pending(actor),
           "invalid package emits a failed transition and clears pending state");

    std::error_code error;
    std::filesystem::remove(path, error);
}

void test_interior_registration_rejects_duplicate_ids_and_cells() {
    const auto first_path = write_package("shellshock_interior_registry_a.sscell");
    const auto second_path = write_package("shellshock_interior_registry_b.sscell");
    WorldStreamer streamer{StreamingSettings{512U, 1U}};
    InteriorPortalSystem interiors{streamer};
    const WorldCell cell{2000004, -2000000};
    interiors.register_interior(make_definition(5U, cell, first_path));

    bool duplicate_id = false;
    try {
        interiors.register_interior(
            make_definition(5U, {2000005, -2000000}, second_path));
    } catch (const std::invalid_argument&) {
        duplicate_id = true;
    }
    expect(duplicate_id, "duplicate interior ID is rejected");

    bool duplicate_cell = false;
    try {
        interiors.register_interior(
            make_definition(6U, cell, second_path));
    } catch (const std::invalid_argument&) {
        duplicate_cell = true;
    }
    expect(duplicate_cell, "package cell cannot be shared by multiple interiors");

    std::error_code error;
    std::filesystem::remove(first_path, error);
    std::filesystem::remove(second_path, error);
}

} // namespace

int main() {
    test_enter_loads_interior_then_transitions_actor();
    test_multiple_actors_share_one_loaded_interior();
    test_portal_range_and_memory_budget_are_enforced();
    test_invalid_package_emits_failed_transition();
    test_interior_registration_rejects_duplicate_ids_and_cells();

    std::cout << "All ShellShock interior portal tests passed.\n";
    return EXIT_SUCCESS;
}
