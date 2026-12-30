#pragma once

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace shellshock::core {

class JobSystem final {
public:
    // A worker count of zero selects a conservative hardware-based default.
    explicit JobSystem(std::size_t worker_count = 0U);
    ~JobSystem();

    JobSystem(const JobSystem&) = delete;
    JobSystem& operator=(const JobSystem&) = delete;
    JobSystem(JobSystem&&) = delete;
    JobSystem& operator=(JobSystem&&) = delete;

    template <typename Function>
    [[nodiscard]] auto submit(Function&& function)
        -> std::future<std::invoke_result_t<std::decay_t<Function>>> {
        using Result = std::invoke_result_t<std::decay_t<Function>>;
        auto task = std::make_shared<std::packaged_task<Result()>>(
            std::forward<Function>(function));
        auto result = task->get_future();

        {
            std::lock_guard lock{mutex_};
            if (stopping_) {
                throw std::logic_error("Cannot submit work after JobSystem shutdown");
            }
            tasks_.emplace([task]() { (*task)(); });
            ++queued_count_;
        }
        work_available_.notify_one();
        return result;
    }

    void wait_idle();
    void shutdown();

    [[nodiscard]] std::size_t worker_count() const noexcept {
        return workers_.size();
    }
    [[nodiscard]] std::size_t queued_count() const noexcept;
    [[nodiscard]] std::size_t active_count() const noexcept;
    [[nodiscard]] bool stopping() const noexcept;

private:
    void worker_loop();

    mutable std::mutex mutex_;
    std::condition_variable work_available_;
    std::condition_variable idle_;
    std::queue<std::function<void()>> tasks_;
    std::vector<std::thread> workers_;
    std::size_t queued_count_{0U};
    std::size_t active_count_{0U};
    bool stopping_{false};
};

} // namespace shellshock::core
