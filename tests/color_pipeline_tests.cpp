#include "shellshock/renderer/color_pipeline.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace {

using shellshock::geometry::Vec3;
using shellshock::renderer::ColorPipelineSettings;
using shellshock::renderer::ToneMapper;
using shellshock::renderer::linear_to_srgb;
using shellshock::renderer::process_output_color;
using shellshock::renderer::tone_map_aces;
using shellshock::renderer::tone_map_reinhard;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float lhs, float rhs, float tolerance = 1.0e-4F) {
    return std::fabs(lhs - rhs) <= tolerance;
}

void test_aces_maps_hdr_into_display_range() {
    const Vec3 mapped = tone_map_aces({0.0F, 1.0F, 16.0F});
    expect(mapped.x == 0.0F && mapped.y > 0.0F && mapped.y < 1.0F,
           "ACES tone mapping preserves black and compresses midtones");
    expect(mapped.z > mapped.y && mapped.z <= 1.0F,
           "ACES tone mapping compresses high dynamic range");
}

void test_reinhard_is_monotonic_and_bounded() {
    const Vec3 dark = tone_map_reinhard({0.2F, 0.2F, 0.2F});
    const Vec3 bright = tone_map_reinhard({4.0F, 4.0F, 4.0F});
    expect(bright.x > dark.x && bright.x < 1.0F,
           "Reinhard output is monotonic and approaches one");
}

void test_exposure_changes_image_brightness() {
    ColorPipelineSettings settings;
    settings.encode_srgb = false;
    const Vec3 low = process_output_color({1.0F, 1.0F, 1.0F}, settings);
    settings.exposure_ev = 2.0F;
    const Vec3 high = process_output_color({1.0F, 1.0F, 1.0F}, settings);
    expect(high.x > low.x && high.y > low.y && high.z > low.z,
           "positive exposure EV brightens the image");
}

void test_srgb_transfer_has_known_reference_values() {
    const Vec3 black = linear_to_srgb({0.0F, 0.0F, 0.0F});
    const Vec3 threshold = linear_to_srgb({0.0031308F, 0.0031308F, 0.0031308F});
    const Vec3 white = linear_to_srgb({1.0F, 1.0F, 1.0F});
    expect(near(black.x, 0.0F) && near(threshold.x, 0.04045F, 1.0e-4F),
           "sRGB low-end transfer follows its linear segment");
    expect(near(white.x, 1.0F),
           "sRGB maps display white to one");
}

void test_full_pipeline_can_output_linear_or_srgb() {
    ColorPipelineSettings settings;
    settings.tone_mapper = ToneMapper::AcesFitted;
    settings.encode_srgb = false;
    const Vec3 linear = process_output_color({2.0F, 1.0F, 0.5F}, settings);
    settings.encode_srgb = true;
    const Vec3 srgb = process_output_color({2.0F, 1.0F, 0.5F}, settings);
    expect(srgb.x > linear.x && srgb.y > linear.y,
           "sRGB encoding is applied after tone mapping");
}

void test_invalid_color_and_exposure_are_rejected() {
    bool rejected_color = false;
    try {
        (void)process_output_color({
            std::numeric_limits<float>::quiet_NaN(), 0.0F, 0.0F
        });
    } catch (const std::invalid_argument&) {
        rejected_color = true;
    }
    expect(rejected_color, "non-finite HDR color is rejected");

    bool rejected_exposure = false;
    try {
        ColorPipelineSettings settings;
        settings.exposure_ev = 20.0F;
        (void)process_output_color({1.0F, 1.0F, 1.0F}, settings);
    } catch (const std::invalid_argument&) {
        rejected_exposure = true;
    }
    expect(rejected_exposure, "out-of-range exposure is rejected");
}

} // namespace

int main() {
    test_aces_maps_hdr_into_display_range();
    test_reinhard_is_monotonic_and_bounded();
    test_exposure_changes_image_brightness();
    test_srgb_transfer_has_known_reference_values();
    test_full_pipeline_can_output_linear_or_srgb();
    test_invalid_color_and_exposure_are_rejected();

    std::cout << "All ShellShock color-pipeline tests passed.\n";
    return EXIT_SUCCESS;
}
