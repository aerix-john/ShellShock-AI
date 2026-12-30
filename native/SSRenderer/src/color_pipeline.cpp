#include "shellshock/renderer/color_pipeline.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace shellshock::renderer {
namespace {

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

void validate_color(const geometry::Vec3& value) {
    if (!finite(value) || value.x < 0.0F || value.y < 0.0F || value.z < 0.0F) {
        throw std::invalid_argument("Color pipeline input must be finite and non-negative");
    }
}

[[nodiscard]] float aces_channel(float value) noexcept {
    constexpr float a = 2.51F;
    constexpr float b = 0.03F;
    constexpr float c = 2.43F;
    constexpr float d = 0.59F;
    constexpr float e = 0.14F;
    const float mapped =
        (value * (a * value + b)) /
        (value * (c * value + d) + e);
    return std::clamp(mapped, 0.0F, 1.0F);
}

[[nodiscard]] float srgb_channel(float value) noexcept {
    if (value <= 0.0031308F) {
        return 12.92F * value;
    }
    return 1.055F * std::pow(value, 1.0F / 2.4F) - 0.055F;
}

} // namespace

geometry::Vec3 tone_map_reinhard(const geometry::Vec3& linear_hdr) {
    validate_color(linear_hdr);
    return {
        linear_hdr.x / (1.0F + linear_hdr.x),
        linear_hdr.y / (1.0F + linear_hdr.y),
        linear_hdr.z / (1.0F + linear_hdr.z)
    };
}

geometry::Vec3 tone_map_aces(const geometry::Vec3& linear_hdr) {
    validate_color(linear_hdr);
    return {
        aces_channel(linear_hdr.x),
        aces_channel(linear_hdr.y),
        aces_channel(linear_hdr.z)
    };
}

geometry::Vec3 linear_to_srgb(const geometry::Vec3& linear_color) {
    validate_color(linear_color);
    return {
        srgb_channel(std::clamp(linear_color.x, 0.0F, 1.0F)),
        srgb_channel(std::clamp(linear_color.y, 0.0F, 1.0F)),
        srgb_channel(std::clamp(linear_color.z, 0.0F, 1.0F))
    };
}

geometry::Vec3 process_output_color(
    const geometry::Vec3& linear_hdr,
    const ColorPipelineSettings& settings) {
    validate_color(linear_hdr);
    if (!std::isfinite(settings.exposure_ev) ||
        settings.exposure_ev < -16.0F ||
        settings.exposure_ev > 16.0F) {
        throw std::invalid_argument("Exposure must be finite and within [-16, 16] EV");
    }

    const float exposure = std::exp2(settings.exposure_ev);
    const geometry::Vec3 exposed = linear_hdr * exposure;
    geometry::Vec3 mapped{};

    switch (settings.tone_mapper) {
    case ToneMapper::None:
        mapped = {
            std::clamp(exposed.x, 0.0F, 1.0F),
            std::clamp(exposed.y, 0.0F, 1.0F),
            std::clamp(exposed.z, 0.0F, 1.0F)
        };
        break;
    case ToneMapper::Reinhard:
        mapped = tone_map_reinhard(exposed);
        break;
    case ToneMapper::AcesFitted:
        mapped = tone_map_aces(exposed);
        break;
    default:
        throw std::invalid_argument("Unknown tone-mapping operator");
    }

    return settings.encode_srgb ? linear_to_srgb(mapped) : mapped;
}

} // namespace shellshock::renderer
