#include "shellshock/core/ecs.hpp"
#include "shellshock/core/job_system.hpp"

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

using shellshock::core::Entity;
using shellshock::core::JobSystem;
using shellshock::core::Registry;

struct Transform final {
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};
};

struct PedestrianTag final {};
struct VehicleState final {
    float speed{0.0F};
};

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void test_ecs_entity_lifetimes_and_generation_handles() {
    Registry registry;
    const Entity first = registry.create();
    registry.emplace<Transform>(first, Transform{1.0F, 2.0F, 3.0F});
    expect(registry.alive(first), "new entity is alive");
    expect(registry.has<Transform>(first), "component lookup sees attached transform");

    registry.destroy(first);
    expect(!registry.alive(first), "destroyed entity handle is invalidated");
    expect(registry.alive_count() == 0U, "destroy decreases alive entity count");

    const Entity replacement = registry.create();
    expect(replacement.index == first.index &&
               replacement.generation != first.generation,
           "reused entity slot receives a new generation");
    expect(!registry.has<Transform>(replacement),
           "destroy removes components before entity slot reuse");

    bool rejected_stale = false;
    try {
        (void)registry.get<Transform>(first);
    } catch (const std::out_of_range&) {
        rejected_stale = true;
    }
    expect(rejected_stale, "stale handles cannot read components");
}

void test_ecs_sparse_set_and_component_queries() {
    Registry registry;
    const Entity pedestrian = registry.create();
    const Entity vehicle = registry.create();
    const Entity prop = registry.create();

    registry.emplace<Transform>(pedestrian, Transform{1.0F, 0.0F, 0.0F});
    registry.emplace<PedestrianTag>(pedestrian);
    registry.emplace<Transform>(vehicle, Transform{2.0F, 0.0F, 0.0F});
    registry.emplace<VehicleState>(vehicle, VehicleState{12.0F});
    registry.emplace<Transform>(prop, Transform{3.0F, 0.0F, 0.0F});

    std::size_t transform_count = 0U;
    registry.each<Transform>(
        [&transform_count](Entity, Transform& transform) {
            transform.x += 1.0F;
            ++transform_count;
        });
    expect(transform_count == 3U,
           "dense transform pool iterates all transform-bearing entities");

    std::size_t pedestrian_count = 0U;
    registry.each<Transform, PedestrianTag>(
        [&pedestrian_count](Entity, Transform&, PedestrianTag&) {
            ++pedestrian_count;
        });
    expect(pedestrian_count == 1U,
           "multi-component view filters entities by component signature");
    expect(registry.get<Transform>(vehicle).x == 3.0F,
           "component reference accesses dense storage");
    expect(registry.remove<VehicleState>(vehicle),
           "component removal succeeds");
    expect(!registry.has<VehicleState>(vehicle),
           "component removal updates sparse lookup");
}

void test_ecs_destroy_compacts_dense_component_storage() {
    Registry registry;
    const Entity first = registry.create();
    const Entity second = registry.create();
    const Entity third = registry.create();

    registry.emplace<Transform>(first, Transform{1.0F, 0.0F, 0.0F});
    registry.emplace<Transform>(second, Transform{2.0F, 0.0F, 0.0F});
    registry.emplace<Transform>(third, Transform{3.0F, 0.0F, 0.0F});

    registry.destroy(second);
    expect(registry.get<Transform>(first).x == 1.0F &&
               registry.get<Transform>(third).x == 3.0F,
           "swap-remove compacts dense components without losing neighbors");

    std::size_t count = 0U;
    registry.each<Transform>([&count](Entity, Transform&) { ++count; });
    expect(count == 2U, "dense iteration skips destroyed entities");
}

void test_job_system_executes_results_and_propagates_exceptions() {
    JobSystem jobs{2U};
    auto sum = jobs.submit([]() {
        return 19 + 23;
    });
    expect(sum.get() == 42, "job future returns task result");

    auto failure = jobs.submit([]() -> int {
        throw std::runtime_error("job failure");
    });
    bool propagated = false;
    try {
        (void)failure.get();
    } catch (const std::runtime_error&) {
        propagated = true;
    }
    expect(propagated, "task exceptions propagate through futures");
}

void test_job_system_wait_idle_and_shutdown() {
    JobSystem jobs{3U};
    std::atomic<std::uint32_t> completed{0U};
    std::vector<std::future<void>> results;
    results.reserve(32U);
    for (std::uint32_t index = 0U; index < 32U; ++index) {
        results.push_back(jobs.submit([&completed]() {
            completed.fetch_add(1U, std::memory_order_relaxed);
        }));
    }

    jobs.wait_idle();
    for (auto& result : results) {
        result.get();
    }
    expect(completed.load(std::memory_order_relaxed) == 32U &&
               jobs.queued_count() == 0U &&
               jobs.active_count() == 0U,
           "wait_idle returns after every queued job completes");

    jobs.shutdown();
    expect(jobs.stopping(), "shutdown changes job-system state");
    bool rejected = false;
    try {
        (void)jobs.submit([]() {});
    } catch (const std::logic_error&) {
        rejected = true;
    }
    expect(rejected, "shutdown rejects new work");
}

} // namespace

int main() {
    test_ecs_entity_lifetimes_and_generation_handles();
    test_ecs_sparse_set_and_component_queries();
    test_ecs_destroy_compacts_dense_component_storage();
    test_job_system_executes_results_and_propagates_exceptions();
    test_job_system_wait_idle_and_shutdown();

    std::cout << "All ShellShock core runtime tests passed.\n";
    return EXIT_SUCCESS;
}
