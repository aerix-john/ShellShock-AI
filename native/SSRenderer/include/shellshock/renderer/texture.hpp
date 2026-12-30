#pragma once

#include "shellshock/geometry/vec2.hpp"

#include <cstdint>
#include <vector>

namespace shellshock::renderer {

enum class TextureAddressMode {
    Clamp,
    Repeat
};

enum class TextureSemantic {
    LinearData,
    SRgbColor,
    TangentSpaceNormal
};

struct Color4f final {
    float r{0.0F};
    float g{0.0F};
    float b{0.0F};
    float a{1.0F};

    [[nodiscard]] constexpr bool operator==(const Color4f&) const noexcept = default;
};

struct TextureMip final {
    std::uint32_t width{0U};
    std::uint32_t height{0U};
    std::vector<Color4f> pixels;
};

class Texture2D final {
public:
    Texture2D(
        std::uint32_t width,
        std::uint32_t height,
        std::vector<Color4f> pixels,
        TextureSemantic semantic = TextureSemantic::SRgbColor);

    // Builds a complete CPU mip chain. sRGB textures are filtered in linear
    // light; tangent-space normals are averaged as vectors and renormalized.
    void generate_mipmaps();

    // Bilinear filtering within adjacent mip levels and trilinear blending
    // between them. UV origin is the upper-left corner.
    [[nodiscard]] Color4f sample(
        const geometry::Vec2& uv,
        float lod = 0.0F,
        TextureAddressMode address_mode = TextureAddressMode::Repeat) const;

    [[nodiscard]] const std::vector<TextureMip>& mip_levels() const noexcept {
        return mip_levels_;
    }
    [[nodiscard]] TextureSemantic semantic() const noexcept { return semantic_; }
    [[nodiscard]] std::uint32_t width() const noexcept { return mip_levels_[0U].width; }
    [[nodiscard]] std::uint32_t height() const noexcept { return mip_levels_[0U].height; }

private:
    TextureSemantic semantic_;
    std::vector<TextureMip> mip_levels_;
};

} // namespace shellshock::renderer
