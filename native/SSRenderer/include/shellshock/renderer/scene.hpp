#pragma once

#include "shellshock/geometry/mat4.hpp"
#include "shellshock/renderer/frustum.hpp"
#include "shellshock/renderer/mesh.hpp"
#include "shellshock/renderer/pbr.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace shellshock::renderer {

using RenderInstanceId = std::uint32_t;

struct RenderInstanceDesc final {
    std::shared_ptr<const MeshData> mesh;
    geometry::Mat4 world_transform{geometry::Mat4::identity()};
    PbrMaterial material{};
};

struct VisibleRenderItem final {
    RenderInstanceId id{0U};
    std::shared_ptr<const MeshData> mesh;
    geometry::Mat4 world_transform{geometry::Mat4::identity()};
    PbrMaterial material{};
    geometry::Vec3 world_bounds_center{};
    float world_bounds_radius{0.0F};
};

// CPU-side scene preparation. The GPU backend can consume the visible items
// after frustum culling; this class deliberately performs no graphics API calls.
class RenderScene final {
public:
    [[nodiscard]] RenderInstanceId add_instance(RenderInstanceDesc description);
    void remove_instance(RenderInstanceId id);
    void set_transform(RenderInstanceId id, const geometry::Mat4& transform);

    [[nodiscard]] std::vector<VisibleRenderItem> collect_visible(
        const Frustum& frustum) const;
    [[nodiscard]] std::size_t instance_count() const noexcept;

private:
    struct Instance final {
        std::shared_ptr<const MeshData> mesh;
        geometry::Mat4 world_transform{geometry::Mat4::identity()};
        PbrMaterial material{};
        bool active{true};
    };

    [[nodiscard]] Instance& instance(RenderInstanceId id);
    [[nodiscard]] const Instance& instance(RenderInstanceId id) const;

    static void validate_transform(const geometry::Mat4& transform);
    static void validate_material(const PbrMaterial& material);
    [[nodiscard]] static VisibleRenderItem make_visible_item(
        RenderInstanceId id,
        const Instance& instance);

    std::vector<Instance> instances_;
    std::size_t active_count_{0U};
};

} // namespace shellshock::renderer
