#include "shellshock/world/world_streamer.hpp"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <filesystem>
#include <future>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <thread>

namespace {

using shellshock::world::WorldCell;
using shellshock::world::WorldStreamer;
using shellshock::world::StreamingSettings;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

WorldStreamer::CellPayload bytes(std::size_t count, std::byte value = std::byte{0x2A}) {
    return WorldStreamer::CellPayload(count, value);
}

void test_streamer_loads_cells_in_background_and_tracks_bytes() {
    WorldStreamer streamer{{1024U, 2U}};
    const WorldCell district{2, -1};
    expect(streamer.request_load(
        district,
        128U,
        [](WorldCell) { return bytes(96U); }),
        "world cell load request is accepted within the budget");
    expect(streamer.is_loading(district),
           "accepted load is visible as pending");

    streamer.wait_idle();
    const auto snapshot = streamer.snapshot();
    expect(streamer.is_loaded(district) &&
               snapshot.loaded_cells == 1U &&
               snapshot.resident_bytes == 96U &&
               snapshot.reserved_bytes == 0U,
           "completed payload becomes resident and releases unused reservation");
    expect(streamer.cell_data(district)->size() == 96U,
           "loaded district payload can be retrieved");
}

void test_streamer_enforces_resident_and_pending_memory_budget() {
    WorldStreamer streamer{{100U, 1U}};
    std::promise<void> release_loader;
    auto release = release_loader.get_future().share();
    std::promise<void> loader_started;
    auto started = loader_started.get_future();

    expect(streamer.request_load(
        {0, 0},
        70U,
        [release, &loader_started](WorldCell) mutable {
            loader_started.set_value();
            release.wait();
            return bytes(70U);
        }),
        "first request reserves its memory budget");
    started.wait();

    expect(!streamer.request_load(
        {1, 0},
        40U,
        [](WorldCell) { return bytes(40U); }),
        "second request is rejected when pending reservations exceed the budget");

    release_loader.set_value();
    streamer.wait_idle();
    expect(streamer.snapshot().resident_bytes == 70U,
           "completed cell remains within the resident memory budget");
}

void test_streamer_unload_releases_memory_and_cancels_pending_loads() {
    WorldStreamer streamer{{512U, 1U}};
    expect(streamer.request_load(
        {3, 4},
        80U,
        [](WorldCell) { return bytes(64U); }),
        "resident cell load starts");
    streamer.wait_idle();
    expect(streamer.snapshot().resident_bytes == 64U,
           "resident memory is accounted after load");

    expect(streamer.request_unload({3, 4}),
           "loaded district can be unloaded");
    expect(streamer.snapshot().resident_bytes == 0U &&
               !streamer.is_loaded({3, 4}),
           "unloading releases resident memory");

    std::promise<void> release_loader;
    auto release = release_loader.get_future().share();
    std::promise<void> loader_started;
    auto started = loader_started.get_future();

    expect(streamer.request_load(
        {8, 8},
        100U,
        [release, &loader_started](WorldCell) mutable {
            loader_started.set_value();
            release.wait();
            return bytes(100U);
        }),
        "pending district request starts");
    started.wait();
    expect(streamer.request_unload({8, 8}),
           "in-flight load can be marked for cancellation");
    expect(streamer.snapshot().reserved_bytes == 100U,
           "in-flight reservation remains held until worker completes");
    release_loader.set_value();
    streamer.wait_idle();
    expect(!streamer.is_loaded({8, 8}) &&
               streamer.snapshot().reserved_bytes == 0U,
           "cancelled load discards its result and releases the reservation");
}

void test_streamer_loader_failures_and_oversized_payloads_are_rejected() {
    WorldStreamer streamer{{256U, 2U}};
    expect(streamer.request_load(
        {0, 1}, 64U,
        [](WorldCell) -> WorldStreamer::CellPayload {
            throw std::runtime_error("simulated storage read failure");
        }),
        "failing loader request is accepted for background execution");
    expect(streamer.request_load(
        {0, 2}, 32U,
        [](WorldCell) { return bytes(48U); }),
        "payload request is accepted using its declared upper bound");

    streamer.wait_idle();
    const auto snapshot = streamer.snapshot();
    expect(snapshot.failed_loads == 2U &&
               snapshot.loaded_cells == 0U &&
               snapshot.reserved_bytes == 0U,
           "failed and oversized payloads do not leak reservations");
}

void test_streamer_loads_verified_cell_package_files() {
    const auto path = std::filesystem::temp_directory_path() /
        "shellshock_streamer_package_test.sscell";
    const std::vector<std::byte> payload{
        std::byte{'S'}, std::byte{'S'}, std::byte{'C'}, std::byte{'E'},
        std::byte{'L'}, std::byte{'L'}, std::byte{'0'}, std::byte{'1'},
        std::byte{1}, std::byte{0}, std::byte{0}, std::byte{0},
        std::byte{0}, std::byte{0}, std::byte{0}, std::byte{0}
    };
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output.write(
            reinterpret_cast<const char*>(payload.data()),
            static_cast<std::streamsize>(payload.size()));
    }

    WorldStreamer streamer{{256U, 1U}};
    expect(streamer.request_load_package({4, -2}, path),
           "verified world-cell package request is accepted");
    streamer.wait_idle();

    const auto loaded = streamer.cell_data({4, -2});
    expect(loaded && loaded->size() == payload.size() &&
               streamer.snapshot().resident_bytes == payload.size(),
           "validated package bytes become resident in the cell streamer");

    std::error_code error;
    std::filesystem::remove(path, error);
}

void test_streamer_rejects_corrupt_package_and_releases_reservation() {
    const auto path = std::filesystem::temp_directory_path() /
        "shellshock_streamer_corrupt_package_test.sscell";
    const std::vector<std::byte> payload{
        std::byte{'X'}, std::byte{'X'}, std::byte{'X'}, std::byte{'X'},
        std::byte{'X'}, std::byte{'X'}, std::byte{'X'}, std::byte{'X'},
        std::byte{1}, std::byte{0}, std::byte{0}, std::byte{0},
        std::byte{0}, std::byte{0}, std::byte{0}, std::byte{0}
    };
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output.write(
            reinterpret_cast<const char*>(payload.data()),
            static_cast<std::streamsize>(payload.size()));
    }

    WorldStreamer streamer{{256U, 1U}};
    expect(streamer.request_load_package({5, -2}, path),
           "corrupt package can be submitted for worker validation");
    streamer.wait_idle();

    const auto snapshot = streamer.snapshot();
    expect(snapshot.failed_loads == 1U &&
               snapshot.reserved_bytes == 0U &&
               !streamer.is_loaded({5, -2}),
           "invalid package is discarded and reservation is released");
    std::error_code error;
    std::filesystem::remove(path, error);
}

void test_streamer_rejects_invalid_requests_and_duplicates() {
    WorldStreamer streamer{{128U, 1U}};
    bool rejected_zero = false;
    try {
        (void)streamer.request_load(
            {0, 0}, 0U,
            [](WorldCell) { return bytes(1U); });
    } catch (const std::invalid_argument&) {
        rejected_zero = true;
    }
    expect(rejected_zero, "zero byte estimates are rejected");

    bool rejected_loader = false;
    try {
        (void)streamer.request_load({0, 0}, 4U, {});
    } catch (const std::invalid_argument&) {
        rejected_loader = true;
    }
    expect(rejected_loader, "missing cell loader is rejected");

    expect(streamer.request_load(
        {1, 1}, 16U,
        [](WorldCell) { return bytes(8U); }),
        "first unique cell request is accepted");
    expect(!streamer.request_load(
        {1, 1}, 16U,
        [](WorldCell) { return bytes(8U); }),
        "duplicate pending cell request is ignored");
    streamer.wait_idle();
}

} // namespace

int main() {
    test_streamer_loads_cells_in_background_and_tracks_bytes();
    test_streamer_enforces_resident_and_pending_memory_budget();
    test_streamer_unload_releases_memory_and_cancels_pending_loads();
    test_streamer_loader_failures_and_oversized_payloads_are_rejected();
    test_streamer_rejects_invalid_requests_and_duplicates();
    test_streamer_loads_verified_cell_package_files();
    test_streamer_rejects_corrupt_package_and_releases_reservation();

    std::cout << "All ShellShock world-streaming tests passed.\n";
    return EXIT_SUCCESS;
}
