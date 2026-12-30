#include "shellshock/renderer/texture.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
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

[[nodiscard]] std::uint32_t resolve_coordinate(
    std::int64_t coordinate,
    std::uint32_t extent,
    TextureAddressMode address_mode) noexcept {
    const auto signed_extent = static_cast<std::int64_t>(extent);
    if (address_mode == TextureAddressMode::Clamp) {
        return static_cast<std::uint32_t>(
            std::clamp(coordinate, std::int64_t{0}, signed_extent - 1));
    }

    const std::int64_t wrapped =
        ((coordinate % signed_extent) + signed_extent) % signed_extent;
    return static_cast<std::uint32_t>(wrapped);
}

[[nodiscard]] Color4f lerp_color(
    const Color4f& first,
    const Color4f& second,
    float alpha) noexcept {
    const float inverse_alpha = 1.0F - alpha;
    return {
        first.r * inverse_alpha + second.r * alpha,
        first.g * inverse_alpha + second.g * alpha,
        first.b * inverse_alpha + second.b * alpha,
        first.a * inverse_alpha + second.a * alpha
    };
}

[[nodiscard]] Color4f sample_mip_bilinear(
    const TextureMip& mip,
    const geometry::Vec2& uv,
    TextureAddressMode address_mode) noexcept {
    const float u = address_mode == TextureAddressMode::Repeat
        ? uv.x - std::floor(uv.x)
        : std::clamp(uv.x, 0.0F, 1.0F);
    const float v = address_mode == TextureAddressMode::Repeat
        ? uv.y - std::floor(uv.y)
        : std::clamp(uv.y, 0.0F, 1.0F);

    const float texel_x = u * static_cast<float>(mip.width) - 0.5F;
    const float texel_y = v * static_cast<float>(mip.height) - 0.5F;
    const auto x0 = static_cast<std::int64_t>(std::floor(texel_x));
    const auto y0 = static_cast<std::int64_t>(std::floor(texel_y));
    const float tx = texel_x - static_cast<float>(x0);
    const float ty = texel_y - static_cast<float>(y0);

    const auto fetch = [&mip, address_mode](
        std::int64_t x,
        std::int64_t y) {
        const std::uint32_t resolved_x =
            resolve_coordinate(x, mip.width, address_mode);
        const std::uint32_t resolved_y =
            resolve_coordinate(y, mip.height, address_mode);
        return mip.pixels[
            static_cast<std::size_t>(resolved_y) * mip.width + resolved_x];
    };

    const Color4f top = lerp_color(fetch(x0, y0), fetch(x0 + 1, y0), tx);
    const Color4f bottom = lerp_color(
        fetch(x0, y0 + 1), fetch(x0 + 1, y0 + 1), tx);
    return lerp_color(top, bottom, ty);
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
    if (semantic_ != TextureSemantic::LinearData &&
        semantic_ != TextureSemantic::SRgbColor &&
        semantic_ != TextureSemantic::TangentSpaceNormal) {
        throw std::invalid_argument("Unknown texture semantic");
    }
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
        const std::uint32_t next_height = std::max(1U, source.height / 2U + source.height % 2U);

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

Color4f Texture2D::sample(
    const geometry::Vec2& uv,
    float lod,
    TextureAddressMode address_mode) const {
    if (!std::isfinite(uv.x) ||
        !std::isfinite(uv.y) ||
        !std::isfinite(lod)) {
        throw std::invalid_argument("Texture sampling coordinates and LOD must be finite");
    }
    if (address_mode != TextureAddressMode::Clamp &&
        address_mode != TextureAddressMode::Repeat) {
        throw std::invalid_argument("Unknown texture address mode");
    }

    const float maximum_lod = static_cast<float>(mip_levels_.size() - 1U);
    const float clamped_lod = std::clamp(lod, 0.0F, maximum_lod);
    const auto first_level = static_cast<std::size_t>(std::floor(clamped_lod));
    const auto second_level = std::min(first_level + 1U, mip_levels_.size() - 1U);
    const float blend = clamped_lod - static_cast<float>(first_level);

    const Color4f first = sample_mip_bilinear(
        mip_levels_[first_level], uv, address_mode);
    if (first_level == second_level) {
        return first;
    }
    const Color4f second = sample_mip_bilinear(
        mip_levels_[second_level], uv, address_mode);
    return lerp_color(first, second, blend);
}

} // namespace shellshock::renderer
