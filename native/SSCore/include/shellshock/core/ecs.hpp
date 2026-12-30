#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>
#include <tuple>
#include <typeindex>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace shellshock::core {

struct Entity final {
    std::uint32_t index{0U};
    std::uint32_t generation{0U};

    [[nodiscard]] constexpr bool operator==(const Entity&) const noexcept = default;
};

class Registry final {
private:
    struct ComponentPoolBase {
        virtual ~ComponentPoolBase() = default;
        virtual void erase(std::uint32_t entity_index) = 0;
        [[nodiscard]] virtual const std::vector<std::uint32_t>& dense_entities() const noexcept = 0;
    };

    template <typename Component>
    class ComponentPool final : public ComponentPoolBase {
    public:
        template <typename... Args>
        Component& emplace(std::uint32_t entity_index, Args&&... args) {
            ensure_sparse(entity_index);
            if (sparse_[entity_index] != 0U) {
                throw std::logic_error("Entity already owns this component");
            }

            const std::size_t dense_index = dense_entities_.size();
            dense_entities_.push_back(entity_index);
            try {
                dense_components_.emplace_back(std::forward<Args>(args)...);
            } catch (...) {
                dense_entities_.pop_back();
                throw;
            }
            sparse_[entity_index] = dense_index + 1U;
            return dense_components_.back();
        }

        void erase(std::uint32_t entity_index) override {
            if (!contains(entity_index)) {
                return;
            }

            const std::size_t dense_index = sparse_[entity_index] - 1U;
            const std::size_t last_index = dense_entities_.size() - 1U;
            if (dense_index != last_index) {
                const std::uint32_t moved_entity = dense_entities_[last_index];
                dense_entities_[dense_index] = moved_entity;
                dense_components_[dense_index] =
                    std::move(dense_components_[last_index]);
                sparse_[moved_entity] = dense_index + 1U;
            }
            dense_entities_.pop_back();
            dense_components_.pop_back();
            sparse_[entity_index] = 0U;
        }

        [[nodiscard]] bool contains(std::uint32_t entity_index) const noexcept {
            return static_cast<std::size_t>(entity_index) < sparse_.size() &&
                   sparse_[entity_index] != 0U;
        }

        [[nodiscard]] Component& get(std::uint32_t entity_index) {
            if (!contains(entity_index)) {
                throw std::out_of_range("Entity does not own this component");
            }
            return dense_components_[sparse_[entity_index] - 1U];
        }

        [[nodiscard]] const Component& get(std::uint32_t entity_index) const {
            if (!contains(entity_index)) {
                throw std::out_of_range("Entity does not own this component");
            }
            return dense_components_[sparse_[entity_index] - 1U];
        }

        [[nodiscard]] const std::vector<std::uint32_t>& dense_entities() const noexcept override {
            return dense_entities_;
        }

    private:
        void ensure_sparse(std::uint32_t entity_index) {
            const std::size_t required_size =
                static_cast<std::size_t>(entity_index) + 1U;
            if (required_size > sparse_.size()) {
                sparse_.resize(required_size, 0U);
            }
        }

        std::vector<std::uint32_t> sparse_;
        std::vector<std::uint32_t> dense_entities_;
        std::vector<Component> dense_components_;
    };

public:
    [[nodiscard]] Entity create() {
        std::uint32_t index = 0U;
        if (!free_indices_.empty()) {
            index = free_indices_.back();
            free_indices_.pop_back();
        } else {
            if (generations_.size() >=
                static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max())) {
                throw std::length_error("ECS entity capacity exhausted");
            }
            index = static_cast<std::uint32_t>(generations_.size());
            generations_.push_back(1U);
            alive_.push_back(true);
            ++alive_count_;
            return {index, generations_[index]};
        }

        alive_[index] = true;
        ++alive_count_;
        return {index, generations_[index]};
    }

    void destroy(Entity entity) {
        validate(entity);
        for (auto& [type, pool] : pools_) {
            (void)type;
            pool->erase(entity.index);
        }

        alive_[entity.index] = false;
        ++generations_[entity.index];
        if (generations_[entity.index] == 0U) {
            generations_[entity.index] = 1U;
        }
        free_indices_.push_back(entity.index);
        --alive_count_;
    }

    [[nodiscard]] bool alive(Entity entity) const noexcept {
        return static_cast<std::size_t>(entity.index) < generations_.size() &&
               alive_[entity.index] &&
               generations_[entity.index] == entity.generation;
    }

    template <typename Component, typename... Args>
    Component& emplace(Entity entity, Args&&... args) {
        validate(entity);
        static_assert(std::is_move_assignable_v<Component>,
                      "ECS components must be move assignable");
        return assure_pool<Component>().emplace(
            entity.index, std::forward<Args>(args)...);
    }

    template <typename Component>
    [[nodiscard]] Component& get(Entity entity) {
        validate(entity);
        auto* pool = find_pool<Component>();
        if (pool == nullptr) {
            throw std::out_of_range("Component pool does not exist");
        }
        return pool->get(entity.index);
    }

    template <typename Component>
    [[nodiscard]] const Component& get(Entity entity) const {
        validate(entity);
        const auto* pool = find_pool<Component>();
        if (pool == nullptr) {
            throw std::out_of_range("Component pool does not exist");
        }
        return pool->get(entity.index);
    }

    template <typename Component>
    [[nodiscard]] bool has(Entity entity) const {
        if (!alive(entity)) {
            return false;
        }
        const auto* pool = find_pool<Component>();
        return pool != nullptr && pool->contains(entity.index);
    }

    template <typename Component>
    bool remove(Entity entity) {
        validate(entity);
        auto* pool = find_pool<Component>();
        if (pool == nullptr || !pool->contains(entity.index)) {
            return false;
        }
        pool->erase(entity.index);
        return true;
    }

    template <typename... Components, typename Function>
    void each(Function&& function) {
        static_assert(sizeof...(Components) > 0U,
                      "ECS query requires at least one component type");
        using First = std::tuple_element_t<0U, std::tuple<Components...>>;
        auto* primary = find_pool<First>();
        if (primary == nullptr) {
            return;
        }

        // Snapshot entity indices so callbacks can safely modify unrelated pools.
        const auto entities = primary->dense_entities();
        for (const std::uint32_t index : entities) {
            if (static_cast<std::size_t>(index) >= alive_.size() || !alive_[index]) {
                continue;
            }
            const Entity entity{index, generations_[index]};
            if ((has<Components>(entity) && ...)) {
                std::invoke(
                    function,
                    entity,
                    get<Components>(entity)...);
            }
        }
    }

    [[nodiscard]] std::size_t alive_count() const noexcept {
        return alive_count_;
    }

    [[nodiscard]] std::size_t component_count() const noexcept {
        return pools_.size();
    }

private:
    void validate(Entity entity) const {
        if (!alive(entity)) {
            throw std::out_of_range("ECS entity handle is stale or invalid");
        }
    }

    template <typename Component>
    [[nodiscard]] ComponentPool<Component>& assure_pool() {
        const std::type_index type{typeid(Component)};
        auto iterator = pools_.find(type);
        if (iterator == pools_.end()) {
            iterator = pools_.emplace(
                type,
                std::make_unique<ComponentPool<Component>>()).first;
        }
        return *static_cast<ComponentPool<Component>*>(iterator->second.get());
    }

    template <typename Component>
    [[nodiscard]] ComponentPool<Component>* find_pool() noexcept {
        const auto iterator = pools_.find(std::type_index(typeid(Component)));
        if (iterator == pools_.end()) {
            return nullptr;
        }
        return static_cast<ComponentPool<Component>*>(iterator->second.get());
    }

    template <typename Component>
    [[nodiscard]] const ComponentPool<Component>* find_pool() const noexcept {
        const auto iterator = pools_.find(std::type_index(typeid(Component)));
        if (iterator == pools_.end()) {
            return nullptr;
        }
        return static_cast<const ComponentPool<Component>*>(iterator->second.get());
    }

    std::vector<std::uint32_t> generations_;
    std::vector<bool> alive_;
    std::vector<std::uint32_t> free_indices_;
    std::unordered_map<std::type_index, std::unique_ptr<ComponentPoolBase>> pools_;
    std::size_t alive_count_{0U};
};

} // namespace shellshock::core
