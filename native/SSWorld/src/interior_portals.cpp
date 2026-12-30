#include "shellshock/world/interior_portals.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace shellshock::world {
namespace {

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

[[nodiscard]] float distance(
    const geometry::Vec3& first,
    const geometry::Vec3& second) noexcept {
    return (first - second).length();
}

} // namespace

bool InteriorPortalSystem::valid_actor(EntityHandle actor) noexcept {
    return actor.generation != 0U;
}

WorldTransform InteriorPortalSystem::validate_transform(
    const WorldTransform& transform) {
    if (!finite(transform.position) ||
        !finite(transform.scale) ||
        transform.scale.x <= 0.0F ||
        transform.scale.y <= 0.0F ||
        transform.scale.z <= 0.0F ||
        !std::isfinite(transform.orientation.w) ||
        !std::isfinite(transform.orientation.x) ||
        !std::isfinite(transform.orientation.y) ||
        !std::isfinite(transform.orientation.z) ||
        !std::isfinite(transform.orientation.length_squared()) ||
        transform.orientation.length_squared() <= 1.0e-14F) {
        throw std::invalid_argument("Interior portal transform is invalid");
    }
    return {
        transform.position,
        transform.orientation.normalized(),
        transform.scale
    };
}

const InteriorDefinition* InteriorPortalSystem::try_find_interior(
    InteriorId interior_id) const noexcept {
    const auto iterator = std::find_if(
        interiors_.begin(),
        interiors_.end(),
        [interior_id](const InteriorDefinition& entry) {
            return entry.id == interior_id;
        });
    return iterator == interiors_.end() ? nullptr : &*iterator;
}

const InteriorDefinition& InteriorPortalSystem::find_interior(
    InteriorId interior_id) const {
    const auto* result = try_find_interior(interior_id);
    if (result == nullptr) {
        throw std::out_of_range("Interior ID is not registered");
    }
    return *result;
}

void InteriorPortalSystem::register_interior(
    InteriorDefinition definition) {
    if (definition.id == 0U ||
        definition.package_path.empty() ||
        !std::isfinite(definition.interaction_radius) ||
        definition.interaction_radius <= 0.0F ||
        try_find_interior(definition.id) != nullptr) {
        throw std::invalid_argument("Interior definition is invalid or duplicated");
    }
    if (std::any_of(
            interiors_.begin(),
            interiors_.end(),
            [&definition](const InteriorDefinition& existing) {
                return existing.package_cell == definition.package_cell;
            })) {
        throw std::invalid_argument(
            "Interior package cell is already assigned to another interior");
    }

    definition.exterior_portal = validate_transform(definition.exterior_portal);
    definition.interior_spawn = validate_transform(definition.interior_spawn);
    definition.exterior_return = validate_transform(definition.exterior_return);
    interiors_.push_back(std::move(definition));
}

InteriorTransitionEvent InteriorPortalSystem::request_enter(
    EntityHandle actor,
    InteriorId interior_id,
    const WorldTransform& actor_transform) {
    if (!valid_actor(actor)) {
        throw std::invalid_argument("Interior actor handle is invalid");
    }
    const WorldTransform checked_actor = validate_transform(actor_transform);
    const auto& interior = find_interior(interior_id);

    if (std::any_of(
            occupants_.begin(),
            occupants_.end(),
            [actor](const Occupancy& entry) { return entry.actor == actor; }) ||
        is_pending(actor)) {
        throw std::logic_error("Actor is already inside or loading an interior");
    }

    if (distance(
            checked_actor.position,
            interior.exterior_portal.position) >
        interior.interaction_radius) {
        return {
            actor, interior_id, InteriorTransitionStatus::Rejected,
            checked_actor, "Actor is outside the portal interaction radius"
        };
    }

    if (streamer_->is_loaded(interior.package_cell)) {
        occupants_.push_back({actor, interior_id});
        return {
            actor, interior_id, InteriorTransitionStatus::Entered,
            interior.interior_spawn, {}
        };
    }

    if (streamer_->is_loading(interior.package_cell)) {
        pending_.push_back({actor, interior_id});
        return {
            actor, interior_id, InteriorTransitionStatus::Loading,
            interior.interior_spawn, "Waiting for the interior package"
        };
    }

    if (!streamer_->request_load_package(
            interior.package_cell,
            interior.package_path)) {
        return {
            actor, interior_id, InteriorTransitionStatus::Rejected,
            checked_actor,
            "Interior package could not reserve the world-streaming memory budget"
        };
    }

    pending_.push_back({actor, interior_id});
    return {
        actor, interior_id, InteriorTransitionStatus::Loading,
        interior.interior_spawn, "Loading interior package"
    };
}

std::vector<InteriorTransitionEvent> InteriorPortalSystem::update() {
    std::vector<InteriorTransitionEvent> events;
    for (auto iterator = pending_.begin(); iterator != pending_.end();) {
        const auto& interior = find_interior(iterator->interior_id);
        if (streamer_->is_loaded(interior.package_cell)) {
            occupants_.push_back({iterator->actor, iterator->interior_id});
            events.push_back({
                iterator->actor,
                iterator->interior_id,
                InteriorTransitionStatus::Entered,
                interior.interior_spawn,
                {}
            });
            iterator = pending_.erase(iterator);
        } else if (!streamer_->is_loading(interior.package_cell)) {
            events.push_back({
                iterator->actor,
                iterator->interior_id,
                InteriorTransitionStatus::Failed,
                interior.exterior_return,
                "Interior package failed to load or validate"
            });
            iterator = pending_.erase(iterator);
        } else {
            ++iterator;
        }
    }
    return events;
}

InteriorTransitionEvent InteriorPortalSystem::request_exit(EntityHandle actor) {
    if (!valid_actor(actor)) {
        throw std::invalid_argument("Interior actor handle is invalid");
    }
    const auto iterator = std::find_if(
        occupants_.begin(),
        occupants_.end(),
        [actor](const Occupancy& entry) { return entry.actor == actor; });
    if (iterator == occupants_.end()) {
        return {
            actor, 0U, InteriorTransitionStatus::Rejected, {},
            "Actor is not inside an interior"
        };
    }

    const InteriorId interior_id = iterator->interior_id;
    const auto& interior = find_interior(interior_id);
    occupants_.erase(iterator);

    const bool remaining = std::any_of(
        occupants_.begin(),
        occupants_.end(),
        [interior_id](const Occupancy& entry) {
            return entry.interior_id == interior_id;
        });
    if (!remaining) {
        (void)streamer_->request_unload(interior.package_cell);
    }

    return {
        actor, interior_id, InteriorTransitionStatus::Exited,
        interior.exterior_return, {}
    };
}

std::optional<InteriorId> InteriorPortalSystem::current_interior(
    EntityHandle actor) const {
    const auto iterator = std::find_if(
        occupants_.begin(),
        occupants_.end(),
        [actor](const Occupancy& entry) { return entry.actor == actor; });
    if (iterator == occupants_.end()) {
        return std::nullopt;
    }
    return iterator->interior_id;
}

bool InteriorPortalSystem::is_pending(EntityHandle actor) const noexcept {
    return std::any_of(
        pending_.begin(),
        pending_.end(),
        [actor](const PendingEntry& entry) { return entry.actor == actor; });
}

std::size_t InteriorPortalSystem::occupant_count(InteriorId interior_id) const {
    (void)find_interior(interior_id);
    return static_cast<std::size_t>(std::count_if(
        occupants_.begin(),
        occupants_.end(),
        [interior_id](const Occupancy& entry) {
            return entry.interior_id == interior_id;
        }));
}

} // namespace shellshock::world
