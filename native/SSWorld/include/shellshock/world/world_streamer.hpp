#pragma once

#include "shellshock/core/job_system.hpp"
#include "shellshock/world/world.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <vector>

namespace shellshock::world {

struct StreamingSettings final {
    std::size_t maximum_resident_bytes{512U * 1024U * 1024U};
    std::size_t worker_count{0U};
};

struct StreamingSnapshot final {
    std::size_t resident_bytes{0U};
    std::size_t reserved_bytes{0U};
    std::size_t loaded_cells{0U};
    std::size_t pending_loads{0U};
    std::size_t failed_loads{0U};
};

class WorldStreamer final {
public:
    using CellPayload = std::vector<std::byte>;
    using CellLoader = std::function<CellPayload(WorldCell)>;

    explicit WorldStreamer(StreamingSettings settings = {});
    ~WorldStreamer();

    WorldStreamer(const WorldStreamer&) = delete;
    WorldStreamer& operator=(const WorldStreamer&) = delete;
    WorldStreamer(WorldStreamer&&) = delete;
    WorldStreamer& operator=(WorldStreamer&&) = delete;

    // estimated_bytes is a hard upper bound for the loader's returned payload.
    // A request is rejected when the resident + reserved budget cannot fit it.
    [[nodiscard]] bool request_load(
        WorldCell cell,
        std::size_t estimated_bytes,
        CellLoader loader);

    // Reserves the package's exact current file size, loads it on a worker,
    // verifies its asset table and per-file checksums, then publishes raw bytes.
    [[nodiscard]] bool request_load_package(
        WorldCell cell,
        const std::filesystem::path& package_path);

    // Loaded cells are released immediately. In-flight jobs are marked cancelled;
    // their memory reservation remains until the worker has stopped using it.
    [[nodiscard]] bool request_unload(WorldCell cell);

    void wait_idle();

    [[nodiscard]] bool is_loaded(WorldCell cell) const;
    [[nodiscard]] bool is_loading(WorldCell cell) const;
    [[nodiscard]] std::shared_ptr<const CellPayload> cell_data(WorldCell cell) const;
    [[nodiscard]] StreamingSnapshot snapshot() const noexcept;
    [[nodiscard]] const StreamingSettings& settings() const noexcept {
        return settings_;
    }

private:
    struct CellHash final {
        [[nodiscard]] std::size_t operator()(WorldCell cell) const noexcept;
    };

    struct PendingLoad final {
        std::uint64_t request_id{0U};
        std::size_t reserved_bytes{0U};
        bool cancelled{false};
    };

    void finish_load(
        WorldCell cell,
        std::uint64_t request_id,
        CellPayload payload) noexcept;
    void fail_load(WorldCell cell, std::uint64_t request_id) noexcept;

    StreamingSettings settings_;
    mutable std::mutex mutex_;
    std::unordered_map<WorldCell, PendingLoad, CellHash> pending_;
    std::unordered_map<
        WorldCell,
        std::shared_ptr<const CellPayload>,
        CellHash> loaded_;
    std::size_t resident_bytes_{0U};
    std::size_t reserved_bytes_{0U};
    std::size_t failed_loads_{0U};
    std::uint64_t next_request_id_{1U};
    // Declared last so workers are joined before the state they access is destroyed.
    core::JobSystem jobs_;
};

} // namespace shellshock::world
