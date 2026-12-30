#include "shellshock/world/world_streamer.hpp"
#include "shellshock/world/world_cell_package.hpp"

#include <limits>
#include <stdexcept>
#include <utility>

namespace shellshock::world {

WorldStreamer::WorldStreamer(StreamingSettings settings)
    : settings_(settings),
      jobs_(settings.worker_count) {
    if (settings_.maximum_resident_bytes == 0U) {
        throw std::invalid_argument("World streaming memory budget must be positive");
    }
}

WorldStreamer::~WorldStreamer() {
    jobs_.wait_idle();
}

std::size_t WorldStreamer::CellHash::operator()(WorldCell cell) const noexcept {
    const auto x = static_cast<std::uint32_t>(cell.x);
    const auto z = static_cast<std::uint32_t>(cell.z);
    const std::size_t mixed_x =
        static_cast<std::size_t>(x) * static_cast<std::size_t>(0x9E3779B1U);
    const std::size_t mixed_z =
        static_cast<std::size_t>(z) * static_cast<std::size_t>(0x85EBCA77U);
    return mixed_x ^ (mixed_z + (mixed_x << 6U) + (mixed_x >> 2U));
}

bool WorldStreamer::request_load(
    WorldCell cell,
    std::size_t estimated_bytes,
    CellLoader loader) {
    if (estimated_bytes == 0U || !loader) {
        throw std::invalid_argument("World load requires a positive byte estimate and loader");
    }

    std::uint64_t request_id = 0U;
    {
        std::lock_guard lock{mutex_};
        if (loaded_.contains(cell) || pending_.contains(cell)) {
            return false;
        }
        if (estimated_bytes > settings_.maximum_resident_bytes -
                (resident_bytes_ + reserved_bytes_)) {
            return false;
        }
        if (next_request_id_ == 0U) {
            throw std::overflow_error("World streaming request ID space exhausted");
        }

        request_id = next_request_id_++;
        pending_.emplace(
            cell,
            PendingLoad{request_id, estimated_bytes, false});
        reserved_bytes_ += estimated_bytes;
    }

    try {
        (void)jobs_.submit(
            [this, cell, request_id, loader = std::move(loader)]() mutable {
                try {
                    finish_load(cell, request_id, loader(cell));
                } catch (...) {
                    fail_load(cell, request_id);
                }
            });
    } catch (...) {
        std::lock_guard lock{mutex_};
        const auto iterator = pending_.find(cell);
        if (iterator != pending_.end() &&
            iterator->second.request_id == request_id) {
            reserved_bytes_ -= iterator->second.reserved_bytes;
            pending_.erase(iterator);
        }
        throw;
    }

    return true;
}

bool WorldStreamer::request_load_package(
    WorldCell cell,
    const std::filesystem::path& package_path) {
    if (package_path.empty()) {
        throw std::invalid_argument("World cell package path cannot be empty");
    }

    std::error_code file_size_error;
    const std::uintmax_t file_size =
        std::filesystem::file_size(package_path, file_size_error);
    if (file_size_error) {
        throw std::runtime_error("Could not determine world cell package size");
    }
    if (file_size == 0U ||
        file_size > static_cast<std::uintmax_t>(
            std::numeric_limits<std::size_t>::max())) {
        throw std::length_error("World cell package size is outside addressable memory");
    }

    const std::size_t reservation = static_cast<std::size_t>(file_size);
    return request_load(
        cell,
        reservation,
        [package_path, reservation](WorldCell) {
            WorldCellPackage package =
                WorldCellPackage::load(package_path, reservation);
            package.verify_all_assets();
            const auto raw = package.raw_bytes();
            return CellPayload(raw.begin(), raw.end());
        });
}

bool WorldStreamer::request_unload(WorldCell cell) {
    std::lock_guard lock{mutex_};

    const auto loaded = loaded_.find(cell);
    if (loaded != loaded_.end()) {
        resident_bytes_ -= loaded->second->size();
        loaded_.erase(loaded);
        return true;
    }

    const auto pending = pending_.find(cell);
    if (pending != pending_.end()) {
        pending->second.cancelled = true;
        return true;
    }
    return false;
}

void WorldStreamer::finish_load(
    WorldCell cell,
    std::uint64_t request_id,
    CellPayload payload) noexcept {
    std::lock_guard lock{mutex_};
    const auto iterator = pending_.find(cell);
    if (iterator == pending_.end() ||
        iterator->second.request_id != request_id) {
        return;
    }

    const std::size_t reservation = iterator->second.reserved_bytes;
    const bool cancelled = iterator->second.cancelled;
    pending_.erase(iterator);
    reserved_bytes_ -= reservation;

    if (cancelled) {
        return;
    }
    if (payload.size() > reservation ||
        payload.size() > settings_.maximum_resident_bytes - resident_bytes_) {
        ++failed_loads_;
        return;
    }

    try {
        auto data = std::make_shared<const CellPayload>(std::move(payload));
        resident_bytes_ += data->size();
        loaded_.emplace(cell, std::move(data));
    } catch (...) {
        ++failed_loads_;
    }
}

void WorldStreamer::fail_load(
    WorldCell cell,
    std::uint64_t request_id) noexcept {
    std::lock_guard lock{mutex_};
    const auto iterator = pending_.find(cell);
    if (iterator == pending_.end() ||
        iterator->second.request_id != request_id) {
        return;
    }

    reserved_bytes_ -= iterator->second.reserved_bytes;
    pending_.erase(iterator);
    ++failed_loads_;
}

void WorldStreamer::wait_idle() {
    jobs_.wait_idle();
}

bool WorldStreamer::is_loaded(WorldCell cell) const {
    std::lock_guard lock{mutex_};
    return loaded_.contains(cell);
}

bool WorldStreamer::is_loading(WorldCell cell) const {
    std::lock_guard lock{mutex_};
    return pending_.contains(cell);
}

std::shared_ptr<const WorldStreamer::CellPayload> WorldStreamer::cell_data(
    WorldCell cell) const {
    std::lock_guard lock{mutex_};
    const auto iterator = loaded_.find(cell);
    if (iterator == loaded_.end()) {
        return {};
    }
    return iterator->second;
}

StreamingSnapshot WorldStreamer::snapshot() const noexcept {
    std::lock_guard lock{mutex_};
    return {
        resident_bytes_,
        reserved_bytes_,
        loaded_.size(),
        pending_.size(),
        failed_loads_
    };
}

} // namespace shellshock::world
