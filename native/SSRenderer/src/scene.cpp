#include "shellshock/renderer/scene.hpp"

#include <algorithm>
#include <cstddef>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace shellshock::renderer {
namespace {

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

[[nodiscard]] float maximum_basis_scale(const geometry::Mat4& transform) noexcept {
    const geometry::Vec3 x_axis = transform.transform_vector({1.0F, 0.0F, 0.0F});
    const geometry::Vec3 y_axis = transform.transform_vector({0.0F, 1.0F, 0.0F});
    const geometry::Vec3 z_axis = transform.transform_vector({0.0F, 0.0F, 1.0F});
    return std::max({x_axis.length(), y_axis.length(), z_axis.length()});
}

} // namespace

void RenderScene::validate_transform(const geometry::Mat4& transform) {
    for (const float value : transform.values) {
        if (!std::isfinite(value)) {
            throw std::invalid_argument("Render transform must contain finite values");
        }
    }

    if (std::fabs(transform(3U, 0U)) > 1.0e-6F ||
        std::fabs(transform(3U, 1U)) > 1.0e-6F ||
        std::fabs(transform(3U, 2U)) > 1.0e-6F ||
        std::fabs(transform(3U, 3U) - 1.0F) > 1.0e-6F) {
        throw std::invalid_argument("Render instance transform must be affine");
    }

    const geometry::Vec3 x_axis =
        transform.transform_vector({1.0F, 0.0F, 0.0F});
    const geometry::Vec3 y_axis =
        transform.transform_vector({0.0F, 1.0F, 0.0F});
    const geometry::Vec3 z_axis =
        transform.transform_vector({0.0F, 0.0F, 1.0F});
    const float x_length = x_axis.length();
    const float y_length = y_axis.length();
    const float z_length = z_axis.length();
    if (std::max({x_length, y_length, z_length}) <= 1.0e-7F) {
        throw std::invalid_argument("Render instance transform must not collapse all axes");
    }

    // The sphere bound uses the largest basis length. Require an orthogonal
    // basis (rotation plus scale) so that this remains a conservative bound;
    // arbitrary shear would need a largest-singular-value calculation.
    const auto orthogonal = [](const geometry::Vec3& lhs,
                               const geometry::Vec3& rhs,
                               float lhs_length,
                               float rhs_length) {
        return lhs_length <= 1.0e-7F ||
               rhs_length <= 1.0e-7F ||
               std::fabs(lhs.dot(rhs)) <=
                   1.0e-4F * lhs_length * rhs_length;
    };
    if (!orthogonal(x_axis, y_axis, x_length, y_length) ||
        !orthogonal(x_axis, z_axis, x_length, z_length) ||
        !orthogonal(y_axis, z_axis, y_length, z_length)) {
        throw std::invalid_argument(
            "Render instance transform cannot contain shear");
    }
}

void RenderScene::validate_material(const PbrMaterial& material) {
    if (!finite(material.base_color) ||
        material.base_color.x < 0.0F || material.base_color.x > 1.0F ||
        material.base_color.y < 0.0F || material.base_color.y > 1.0F ||
        material.base_color.z < 0.0F || material.base_color.z > 1.0F ||
        !std::isfinite(material.metallic) ||
        material.metallic < 0.0F || material.metallic > 1.0F ||
        !std::isfinite(material.roughness) ||
        material.roughness < 0.0F || material.roughness > 1.0F ||
        !std::isfinite(material.ambient_occlusion) ||
        material.ambient_occlusion < 0.0F ||
        material.ambient_occlusion > 1.0F) {
        throw std::invalid_argument("Render instance has invalid PBR material parameters");
    }
}

RenderScene::Instance& RenderScene::instance(RenderInstanceId id) {
    const auto index = static_cast<std::size_t>(id);
    if (index >= instances_.size() || !instances_[index].active) {
        throw std::out_of_range("Render instance ID is not active");
    }
    return instances_[index];
}

const RenderScene::Instance& RenderScene::instance(RenderInstanceId id) const {
    const auto index = static_cast<std::size_t>(id);
    if (index >= instances_.size() || !instances_[index].active) {
        throw std::out_of_range("Render instance ID is not active");
    }
    return instances_[index];
}

RenderInstanceId RenderScene::add_instance(RenderInstanceDesc description) {
    if (!description.mesh ||
        description.mesh->vertices.empty() ||
        description.mesh->indices.empty() ||
        description.mesh->indices.size() % 3U != 0U ||
        !finite(description.mesh->bounds.minimum) ||
        !finite(description.mesh->bounds.maximum) ||
        !finite(description.mesh->bounds.center) ||
        !finite(description.mesh->bounds.half_extents) ||
        description.mesh->bounds.half_extents.x < 0.0F ||
        description.mesh->bounds.half_extents.y < 0.0F ||
        description.mesh->bounds.half_extents.z < 0.0F ||
        !std::isfinite(description.mesh->bounds.bounding_radius) ||
        description.mesh->bounds.bounding_radius <= 0.0F) {
        throw std::invalid_argument("Render instance requires a valid non-empty mesh");
    }

    for (const auto index : description.mesh->indices) {
        if (static_cast<std::size_t>(index) >= description.mesh->vertices.size()) {
            throw std::invalid_argument("Render mesh contains an out-of-range index");
        }
    }
    for (const auto& vertex : description.mesh->vertices) {
        if (!finite(vertex.position) ||
            !finite(vertex.normal) ||
            !finite(vertex.tangent) ||
            !std::isfinite(vertex.texcoord.x) ||
            !std::isfinite(vertex.texcoord.y) ||
            !std::isfinite(vertex.tangent_handedness)) {
            throw std::invalid_argument("Render mesh contains non-finite vertex attributes");
        }
    }

    validate_transform(description.world_transform);
    validate_material(description.material);

    if (instances_.size() >=
        static_cast<std::size_t>(std::numeric_limits<RenderInstanceId>::max())) {
        throw std::length_error("Render scene has reached its instance ID limit");
    }

    const auto id = static_cast<RenderInstanceId>(instances_.size());
    instances_.push_back({
        std::move(description.mesh),
        description.world_transform,
        description.material,
        true
    });
    ++active_count_;
    return id;
}

void RenderScene::remove_instance(RenderInstanceId id) {
    auto& target = instance(id);
    target.active = false;
    target.mesh.reset();
    --active_count_;
}

void RenderScene::set_transform(
    RenderInstanceId id,
    const geometry::Mat4& transform) {
    validate_transform(transform);
    instance(id).world_transform = transform;
}

VisibleRenderItem RenderScene::make_visible_item(
    RenderInstanceId id,
    const Instance& target) {
    const geometry::Vec3 world_center =
        target.world_transform.transform_point(target.mesh->bounds.center);
    const float world_radius =
        target.mesh->bounds.bounding_radius *
        maximum_basis_scale(target.world_transform);

    return {
        id,
        target.mesh,
        target.world_transform,
        target.material,
        world_center,
        world_radius
    };
}

std::vector<VisibleRenderItem> RenderScene::collect_visible(
    const Frustum& frustum) const {
    std::vector<VisibleRenderItem> visible;
    visible.reserve(active_count_);

    for (std::size_t index = 0U; index < instances_.size(); ++index) {
        const auto& target = instances_[index];
        if (!target.active) {
            continue;
        }

        const auto id = static_cast<RenderInstanceId>(index);
        auto item = make_visible_item(id, target);
        if (frustum.intersects_sphere(
                item.world_bounds_center,
                item.world_bounds_radius)) {
            visible.push_back(std::move(item));
        }
    }

    return visible;
}

std::size_t RenderScene::instance_count() const noexcept {
    return active_count_;
}

} // namespace shellshock::renderer
