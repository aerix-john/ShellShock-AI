#pragma once

#include "shellshock/geometry/vec3.hpp"

namespace shellshock::renderer {

enum class ToneMapper {
    None,
    Reinhard,
    AcesFitted
};

struct ColorPipelineSettings final {
    float exposure_ev{0.0F};
    ToneMapper tone_mapper{ToneMapper::AcesFitted};
    bool encode_srgb{true};
};

// Converts scene-linear HDR radiance to display-ready [0,1] output values.
[[nodiscard]] geometry::Vec3 process_output_color(
    const geometry::Vec3& linear_hdr,
    const ColorPipelineSettings& settings = {});

[[nodiscard]] geometry::Vec3 tone_map_reinhard(
    const geometry::Vec3& linear_hdr);

[[nodiscard]] geometry::Vec3 tone_map_aces(
    const geometry::Vec3& linear_hdr);

[[nodiscard]] geometry::Vec3 linear_to_srgb(
    const geometry::Vec3& linear_color);

} // namespace shellshock::renderer
