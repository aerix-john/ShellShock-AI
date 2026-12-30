#include "shellshock/core/job_system.hpp"

#include <algorithm>
#include <stdexcept>

namespace shellshock::core {

JobSystem::JobSystem(std::size_t worker_count) {
    if (worker_count == 0U) {
        const unsigned int hardware_threads = std::thread::hardware_concurrency();
        const std::size_t detected = hardware_threads > 1U
            ? static_cast<std::size_t>(hardware_threads - 1U)
            : 1U;
        worker_count = std::min(detected, static_cast<std::size_t>(16U));
    }
    if (worker_count == 0U) {
        throw std::invalid_argument("JobSystem requires at least one worker");
    }

    workers_.reserve(worker_count);
    try {
        for (std::size_t index = 0U; index < worker_count; ++index) {
            workers_.emplace_back([this]() { worker_loop(); });
        }
    } catch (...) {
        shutdown();
        throw;
    }
}

JobSystem::~JobSystem() {
    shutdown();
}

void JobSystem::worker_loop() {
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock lock{mutex_};
            work_available_.wait(lock, [this]() {
                return stopping_ || !tasks_.empty();
            });

            if (stopping_ && tasks_.empty()) {
                return;
            }

            task = std::move(tasks_.front());
            tasks_.pop();
            --queued_count_;
            ++active_count_;
        }

        try {
            task();
        } catch (...) {
            // packaged_task transports exceptions to the submitter's future.
        }

        {
            std::lock_guard lock{mutex_};
            --active_count_;
            if (queued_count_ == 0U && active_count_ == 0U) {
                idle_.notify_all();
            }
        }
    }
}

void JobSystem::wait_idle() {
    std::unique_lock lock{mutex_};
    idle_.wait(lock, [this]() {
        return queued_count_ == 0U && active_count_ == 0U;
    });
}

void JobSystem::shutdown() {
    {
        std::lock_guard lock{mutex_};
        if (stopping_) {
            return;
        }
        stopping_ = true;
    }

    work_available_.notify_all();
    for (auto& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
}

std::size_t JobSystem::queued_count() const noexcept {
    std::lock_guard lock{mutex_};
    return queued_count_;
}

std::size_t JobSystem::active_count() const noexcept {
    std::lock_guard lock{mutex_};
    return active_count_;
}

bool JobSystem::stopping() const noexcept {
    std::lock_guard lock{mutex_};
    return stopping_;
}

} // namespace shellshock::core
