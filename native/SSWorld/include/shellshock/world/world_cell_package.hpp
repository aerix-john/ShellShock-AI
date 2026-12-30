#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace shellshock::world {

struct WorldCellAsset final {
    std::string path;
    std::uint64_t size_bytes{0U};
    std::uint64_t content_hash{0U};
};

class WorldCellPackage final {
public:
    static constexpr std::uint32_t current_version = 1U;
    static constexpr std::size_t maximum_asset_count = 100000U;
    static constexpr std::size_t maximum_asset_path_bytes = 4096U;

    explicit WorldCellPackage(std::vector<std::byte> bytes);

    [[nodiscard]] static WorldCellPackage load(
        const std::filesystem::path& path,
        std::size_t maximum_package_bytes = 1024U * 1024U * 1024U);

    [[nodiscard]] std::size_t asset_count() const noexcept {
        return assets_.size();
    }
    [[nodiscard]] std::size_t package_size_bytes() const noexcept {
        return bytes_.size();
    }
    [[nodiscard]] std::span<const std::byte> raw_bytes() const noexcept {
        return bytes_;
    }
    void verify_all_assets() const;
    [[nodiscard]] const std::vector<WorldCellAsset>& assets() const noexcept {
        return assets_;
    }

    // Returns a verified view into the package's owned byte buffer.
    [[nodiscard]] std::span<const std::byte> asset(
        std::string_view relative_path) const;

private:
    void parse();

    std::vector<std::byte> bytes_;
    std::vector<WorldCellAsset> assets_;
    std::vector<std::uint64_t> offsets_;
};

} // namespace shellshock::world
