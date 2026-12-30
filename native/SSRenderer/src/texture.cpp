#include "shellshock/renderer/texture.hpp"

#include <algorithm>
#include <cstddef>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <utility>

namespace shellshock::renderer {
namespace {

[[nodiscard]] bool finite(const Color4f& color) noexcept {
    return std::isfinite(color.r) &&
           std::isfinite(color.g) &&
           std::isfinite(color.b) &&
           std::isfinite(color.a);
}

void validate_pixels(const std::vector<Color4f>& pixels) {
    for (const auto& pixel : pixels) {
        if (!finite(pixel) ||
            pixel.r < 0.0F || pixel.r > 1.0F ||
            pixel.g < 0.0F || pixel.g > 1.0F ||
            pixel.b < 0.0F || pixel.b > 1.0F ||
            pixel.a < 0.0F || pixel.a > 1.0F) {
            throw std::invalid_argument("Texture pixels must be finite normalized RGBA values");
        }
    }
}

[[nodiscard]] float srgb_to_linear(float value) noexcept {
    return value <= 0.04045F
        ? value / 12.92F
        : std::pow((value + 0.055F) / 1.055F, 2.4F);
}

[[nodiscard]] float linear_to_srgb(float value) noexcept {
    const float bounded = std::clamp(value, 0.0F, 1.0F);
    return bounded <= 0.0031308F
        ? bounded * 12.92F
        : 1.055F * std::pow(bounded, 1.0F / 2.4F) - 0.055F;
}

[[nodiscard]] Color4f average_texels(
    const TextureMip& source,
    std::uint32_t x_begin,
    std::uint32_t y_begin,
    std::uint32_t x_end,
    std::uint32_t y_end,
    TextureSemantic semantic) {
    float red = 0.0F;
    float green = 0.0F;
    float blue = 0.0F;
    float alpha = 0.0F;
    std::size_t count = 0U;

    for (std::uint32_t y = y_begin; y < y_end; ++y) {
        for (std::uint32_t x = x_begin; x < x_end; ++x) {
            const auto& pixel =
                source.pixels[static_cast<std::size_t>(y) * source.width + x];
            if (semantic == TextureSemantic::SRgbColor) {
                red += srgb_to_linear(pixel.r);
                green += srgb_to_linear(pixel.g);
                blue += srgb_to_linear(pixel.b);
            } else if (semantic == TextureSemantic::TangentSpaceNormal) {
                red += pixel.r * 2.0F - 1.0F;
                green += pixel.g * 2.0F - 1.0F;
                blue += pixel.b * 2.0F - 1.0F;
            } else {
                red += pixel.r;
                green += pixel.g;
                blue += pixel.b;
            }
            alpha += pixel.a;
            ++count;
        }
    }

    const float inverse_count = 1.0F / static_cast<float>(count);
    red *= inverse_count;
    green *= inverse_count;
    blue *= inverse_count;
    alpha *= inverse_count;

    if (semantic == TextureSemantic::SRgbColor) {
        red = linear_to_srgb(red);
        green = linear_to_srgb(green);
        blue = linear_to_srgb(blue);
    } else if (semantic == TextureSemantic::TangentSpaceNormal) {
        const float magnitude = std::sqrt(red * red + green * green + blue * blue);
        if (magnitude > 1.0e-7F) {
            red /= magnitude;
            green /= magnitude;
            blue /= magnitude;
        } else {
            red = 0.0F;
            green = 0.0F;
            blue = 1.0F;
        }
        red = red * 0.5F + 0.5F;
        green = green * 0.5F + 0.5F;
        blue = blue * 0.5F + 0.5F;
    }

    return {
        std::clamp(red, 0.0F, 1.0F),
        std::clamp(green, 0.0F, 1.0F),
        std::clamp(blue, 0.0F, 1.0F),
        std::clamp(alpha, 0.0F, 1.0F)
    };
}

} // namespace

Texture2D::Texture2D(
    std::uint32_t width,
    std::uint32_t height,
    std::vector<Color4f> pixels,
    TextureSemantic semantic)
    : semantic_(semantic) {
    if (width == 0U || height == 0U) {
        throw std::invalid_argument("Texture dimensions must be non-zero");
    }

    const std::uint64_t count =
        static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height);
    if (count > static_cast<std::uint64_t>(
            std::numeric_limits<std::size_t>::max()) ||
        pixels.size() != static_cast<std::size_t>(count)) {
        throw std::invalid_argument("Texture pixel count does not match its dimensions");
    }

    validate_pixels(pixels);
    mip_levels_.push_back({width, height, std::move(pixels)});
}

void Texture2D::generate_mipmaps() {
    mip_levels_.resize(1U);

    while (mip_levels_.back().width > 1U ||
           mip_levels_.back().height > 1U) {
        const auto& source = mip_levels_.back();
        const std::uint32_t next_width = std::max(1U, source.width / 2U + source.width % 2U);
        const std::uint32_t next_height = std::max(1U, source.height / 2U + source.height % 2U;

        const std::uint64_t next_count =
            static_cast<std::uint64_t>(next_width) *
            static_cast<std::uint64_t>(next_height);
        if (next_count > static_cast<std::uint64_t>(
                std::numeric_limits<std::size_t>::max())) {
            throw std::length_error("Texture mip level exceeds addressable memory");
        }

        TextureMip next;
        next.width = next_width;
        next.height = next_height;
        next.pixels.reserve(static_cast<std::size_t>(next_count));

        for (std::uint32_t y = 0U; y < next_height; ++y) {
            for (std::uint32_t x = 0U; x < next_width; ++x) {
                const std::uint32_t x_begin = x * 2U;
                const std::uint32_t y_begin = y * 2U;
                const std::uint32_t x_end = std::min(x_begin + 2U, source.width);
                const std::uint32_t y_end = std::min(y_begin + 2U, source.height);
                next.pixels.push_back(
                    average_texels(source, x_begin, y_begin, x_end, y_end, semantic_));
            }
        }

        mip_levels_.push_back(std::move(next));
    }
}

} // namespace shellshock::renderer
