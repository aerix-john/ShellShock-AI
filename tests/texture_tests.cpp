#include "shellshock/renderer/texture.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using shellshock::renderer::Color4f;
using shellshock::renderer::Texture2D;
using shellshock::renderer::TextureSemantic;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float lhs, float rhs, float tolerance = 1.0e-3F) {
    return std::fabs(lhs - rhs) <= tolerance;
}

void test_mipmap_chain_reaches_one_by_one() {
    std::vector<Color4f> pixels(5U * 3U, Color4f{0.25F, 0.5F, 0.75F, 1.0F});
    Texture2D texture{5U, 3U, std::move(pixels), TextureSemantic::LinearData};
    texture.generate_mipmaps();

    const auto& mips = texture.mip_levels();
    expect(mips.size() == 4U, "5x3 texture generates a complete mip chain");
    expect(mips[0U].width == 5U && mips[0U].height == 3U,
           "base mip preserves original dimensions");
    expect(mips[1U].width == 3U && mips[1U].height == 2U,
           "odd dimensions use ceil-halving");
    expect(mips[2U].width == 2U && mips[2U].height == 1U,
           "intermediate mip dimensions continue shrinking");
    expect(mips[3U].width == 1U && mips[3U].height == 1U,
           "mip chain ends at one texel");
    expect(near(mips.back().pixels[0U].g, 0.5F),
           "linear mip filtering preserves constant texel values");
}

void test_srgb_filtering_occurs_in_linear_light() {
    std::vector<Color4f> pixels{
        {0.0F, 0.0F, 0.0F, 1.0F},
        {1.0F, 1.0F, 1.0F, 1.0F},
        {0.0F, 0.0F, 0.0F, 1.0F},
        {1.0F, 1.0F, 1.0F, 1.0F}
    };
    Texture2D texture{2U, 2U, std::move(pixels), TextureSemantic::SRgbColor};
    texture.generate_mipmaps();

    const auto& average = texture.mip_levels().back().pixels[0U];
    expect(near(average.r, 0.735356F, 1.0e-3F),
           "black/white sRGB mip average is computed in linear light");
    expect(near(average.a, 1.0F),
           "alpha remains linearly averaged");
}

void test_normal_map_mips_renormalize_vectors() {
    // Opposing X components cancel; the resulting normal points along +Z.
    std::vector<Color4f> pixels{
        {1.0F, 0.5F, 0.5F, 1.0F},
        {0.0F, 0.5F, 0.5F, 1.0F},
        {1.0F, 0.5F, 0.5F, 1.0F},
        {0.0F, 0.5F, 0.5F, 1.0F}
    };
    Texture2D texture{
        2U, 2U, std::move(pixels), TextureSemantic::TangentSpaceNormal
    };
    texture.generate_mipmaps();

    const auto& normal = texture.mip_levels().back().pixels[0U];
    expect(near(normal.r, 0.5F) && near(normal.g, 0.5F) && near(normal.b, 1.0F),
           "normal-map mip averages vectors then renormalizes");
}

void test_invalid_texture_inputs_are_rejected() {
    bool rejected_dimensions = false;
    try {
        Texture2D texture{0U, 2U, {}, TextureSemantic::LinearData};
        (void)texture;
    } catch (const std::invalid_argument&) {
        rejected_dimensions = true;
    }
    expect(rejected_dimensions, "zero texture dimension is rejected");

    bool rejected_count = false;
    try {
        Texture2D texture{2U, 2U, {{1.0F, 1.0F, 1.0F, 1.0F}},
                          TextureSemantic::LinearData};
        (void)texture;
    } catch (const std::invalid_argument&) {
        rejected_count = true;
    }
    expect(rejected_count, "mismatched pixel count is rejected");

    bool rejected_pixel = false;
    try {
        Texture2D texture{1U, 1U, {{2.0F, 0.0F, 0.0F, 1.0F}},
                          TextureSemantic::LinearData};
        (void)texture;
    } catch (const std::invalid_argument&) {
        rejected_pixel = true;
    }
    expect(rejected_pixel, "pixel values outside normalized RGBA are rejected");
}

} // namespace

int main() {
    test_mipmap_chain_reaches_one_by_one();
    test_srgb_filtering_occurs_in_linear_light();
    test_normal_map_mips_renormalize_vectors();
    test_invalid_texture_inputs_are_rejected();

    std::cout << "All ShellShock texture tests passed.\n";
    return EXIT_SUCCESS;
}
