#pragma once

#include "shellshock/world/world_streamer.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace shellshock::world {

using InteriorId = std::uint32_t;

struct InteriorDefinition final {
    InteriorId id{0U};
    WorldCell package_cell{};
    std::filesystem::path package_path;
    WorldTransform exterior_portal{};
    WorldTransform interior_spawn{};
    WorldTransform exterior_return{};
    float interaction_radius{2.5F};
};

enum class InteriorTransitionStatus : std::uint8_t {
    Rejected,
    Loading,
    Entered,
    Exited,
    Failed
};

struct InteriorTransitionEvent final {
    EntityHandle actor{};
    InteriorId interior_id{0U};
    InteriorTransitionStatus status{InteriorTransitionStatus::Rejected};
    WorldTransform destination{};
    std::string detail;
};

class InteriorPortalSystem final {
public:
    explicit InteriorPortalSystem(WorldStreamer& streamer)
        : streamer_(&streamer) {}

    void register_interior(InteriorDefinition definition);

    [[nodiscard]] InteriorTransitionEvent request_enter(
        EntityHandle actor,
        InteriorId interior_id,
        const WorldTransform& actor_transform);

    [[nodiscard]] std::vector<InteriorTransitionEvent> update();
    [[nodiscard]] InteriorTransitionEvent request_exit(EntityHandle actor);

    [[nodiscard]] std::optional<InteriorId> current_interior(
        EntityHandle actor) const;
    [[nodiscard]] bool is_pending(EntityHandle actor) const noexcept;
    [[nodiscard]] std::size_t occupant_count(InteriorId interior_id) const;
    [[nodiscard]] std::size_t interior_count() const noexcept {
        return interiors_.size();
    }
    [[nodiscard]] std::size_t pending_count() const noexcept {
        return pending_.size();
    }

private:
    struct Occupancy final {
        EntityHandle actor{};
        InteriorId interior_id{0U};
    };
    struct PendingEntry final {
        EntityHandle actor{};
        InteriorId interior_id{0U};
    };

    [[nodiscard]] const InteriorDefinition& find_interior(
        InteriorId interior_id) const;
    [[nodiscard]] const InteriorDefinition* try_find_interior(
        InteriorId interior_id) const noexcept;
    [[nodiscard]] static WorldTransform validate_transform(
        const WorldTransform& transform);
    [[nodiscard]] static bool valid_actor(EntityHandle actor) noexcept;

    WorldStreamer* streamer_;
    std::vector<InteriorDefinition> interiors_;
    std::vector<Occupancy> occupants_;
    std::vector<PendingEntry> pending_;
};

} // namespace shellshock::world
