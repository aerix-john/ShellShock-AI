#include "shellshock/world/world_cell_package.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace shellshock::world {
namespace {

constexpr std::array<std::byte, 8U> package_magic{{
    std::byte{'S'}, std::byte{'S'}, std::byte{'C'}, std::byte{'E'},
    std::byte{'L'}, std::byte{'L'}, std::byte{'0'}, std::byte{'1'}
}};
constexpr std::size_t header_bytes = 16U;
constexpr std::uint64_t fnv_offset_basis = 14695981039346656037ULL;
constexpr std::uint64_t fnv_prime = 1099511628211ULL;

[[nodiscard]] std::uint32_t read_u32(
    const std::vector<std::byte>& bytes,
    std::size_t& cursor) {
    if (cursor > bytes.size() || bytes.size() - cursor < 4U) {
        throw std::runtime_error("World cell package table is truncated");
    }
    std::uint32_t value = 0U;
    for (std::size_t index = 0U; index < 4U; ++index) {
        value |= static_cast<std::uint32_t>(
            std::to_integer<std::uint8_t>(bytes[cursor++])) << (index * 8U);
    }
    return value;
}

[[nodiscard]] std::uint64_t read_u64(
    const std::vector<std::byte>& bytes,
    std::size_t& cursor) {
    if (cursor > bytes.size() || bytes.size() - cursor < 8U) {
        throw std::runtime_error("World cell package table is truncated");
    }
    std::uint64_t value = 0U;
    for (std::size_t index = 0U; index < 8U; ++index) {
        value |= static_cast<std::uint64_t>(
            std::to_integer<std::uint8_t>(bytes[cursor++])) << (index * 8U);
    }
    return value;
}

[[nodiscard]] std::uint64_t hash_bytes(
    std::span<const std::byte> bytes) noexcept {
    std::uint64_t hash = fnv_offset_basis;
    for (const std::byte value : bytes) {
        hash ^= static_cast<std::uint64_t>(
            std::to_integer<std::uint8_t>(value));
        hash *= fnv_prime;
    }
    return hash;
}

[[nodiscard]] bool valid_asset_path(std::string_view path) noexcept {
    if (path.empty() ||
        path.front() == '/' ||
        path.find('\\') != std::string_view::npos) {
        return false;
    }

    std::size_t start = 0U;
    while (start <= path.size()) {
        const std::size_t separator = path.find('/', start);
        const std::size_t end = separator == std::string_view::npos
            ? path.size()
            : separator;
        const std::string_view component = path.substr(start, end - start);
        if (component.empty() || component == "." || component == "..") {
            return false;
        }
        if (separator == std::string_view::npos) {
            break;
        }
        start = separator + 1U;
    }
    return true;
}

} // namespace

WorldCellPackage::WorldCellPackage(std::vector<std::byte> bytes)
    : bytes_(std::move(bytes)) {
    parse();
}

WorldCellPackage WorldCellPackage::load(
    const std::filesystem::path& path,
    std::size_t maximum_package_bytes) {
    if (path.empty() || maximum_package_bytes < header_bytes) {
        throw std::invalid_argument("World cell package path or size limit is invalid");
    }

    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) {
        throw std::runtime_error("Could not open world cell package");
    }

    const std::streamoff file_size = input.tellg();
    if (file_size < static_cast<std::streamoff>(header_bytes) ||
        static_cast<std::uint64_t>(file_size) >
            static_cast<std::uint64_t>(maximum_package_bytes) ||
        file_size > static_cast<std::streamoff>(
            std::numeric_limits<std::streamsize>::max())) {
        throw std::runtime_error("World cell package size is outside the allowed range");
    }

    std::vector<std::byte> bytes(static_cast<std::size_t>(file_size));
    input.seekg(0, std::ios::beg);
    input.read(
        reinterpret_cast<char*>(bytes.data()),
        static_cast<std::streamsize>(bytes.size()));
    if (!input) {
        throw std::runtime_error("Could not read complete world cell package");
    }
    return WorldCellPackage{std::move(bytes)};
}

void WorldCellPackage::parse() {
    assets_.clear();
    offsets_.clear();

    if (bytes_.size() < header_bytes ||
        !std::equal(
            package_magic.begin(),
            package_magic.end(),
            bytes_.begin())) {
        throw std::runtime_error("World cell package magic is invalid");
    }

    std::size_t cursor = package_magic.size();
    const std::uint32_t version = read_u32(bytes_, cursor);
    const std::uint32_t asset_count = read_u32(bytes_, cursor);
    if (version != current_version) {
        throw std::runtime_error("World cell package version is not supported");
    }
    if (asset_count > maximum_asset_count) {
        throw std::runtime_error("World cell package contains too many assets");
    }

    assets_.reserve(asset_count);
    offsets_.reserve(asset_count);
    std::uint64_t expected_data_offset = 0U;

    for (std::uint32_t index = 0U; index < asset_count; ++index) {
        const std::uint32_t path_length = read_u32(bytes_, cursor);
        const std::uint64_t data_offset = read_u64(bytes_, cursor);
        const std::uint64_t data_size = read_u64(bytes_, cursor);
        const std::uint64_t content_hash = read_u64(bytes_, cursor);

        if (path_length == 0U ||
            path_length > maximum_asset_path_bytes ||
            cursor > bytes_.size() ||
            static_cast<std::size_t>(path_length) > bytes_.size() - cursor) {
            throw std::runtime_error("World cell package asset path length is invalid");
        }

        std::string path;
        path.reserve(path_length);
        for (std::uint32_t character = 0U; character < path_length; ++character) {
            path.push_back(static_cast<char>(
                std::to_integer<unsigned char>(bytes_[cursor++])));
        }
        if (!valid_asset_path(path) ||
            (!assets_.empty() && path <= assets_.back().path)) {
            throw std::runtime_error(
                "World cell package asset paths must be safe, unique, and sorted");
        }

        assets_.push_back({std::move(path), data_size, content_hash});
        offsets_.push_back(data_offset);
    }

    expected_data_offset = static_cast<std::uint64_t>(cursor);
    for (std::size_t index = 0U; index < assets_.size(); ++index) {
        const auto& entry = assets_[index];
        const std::uint64_t offset = offsets_[index];

        if (offset != expected_data_offset ||
            entry.size_bytes >
                static_cast<std::uint64_t>(bytes_.size()) - offset) {
            throw std::runtime_error(
                "World cell package asset data offsets are invalid");
        }
        expected_data_offset += entry.size_bytes;
    }

    if (expected_data_offset != static_cast<std::uint64_t>(bytes_.size())) {
        throw std::runtime_error("World cell package has trailing or unreferenced data");
    }
}

void WorldCellPackage::verify_all_assets() const {
    for (const auto& entry : assets_) {
        (void)asset(entry.path);
    }
}

std::span<const std::byte> WorldCellPackage::asset(
    std::string_view relative_path) const {
    const auto iterator = std::lower_bound(
        assets_.begin(),
        assets_.end(),
        relative_path,
        [](const WorldCellAsset& entry, std::string_view key) {
            return entry.path < key;
        });
    if (iterator == assets_.end() || iterator->path != relative_path) {
        throw std::out_of_range("World cell package asset does not exist");
    }

    const std::size_t index =
        static_cast<std::size_t>(iterator - assets_.begin());
    const std::size_t offset = static_cast<std::size_t>(offsets_[index]);
    const std::size_t size = static_cast<std::size_t>(iterator->size_bytes);
    const std::span<const std::byte> view{bytes_.data() + offset, size};

    if (hash_bytes(view) != iterator->content_hash) {
        throw std::runtime_error("World cell package asset checksum is invalid");
    }
    return view;
}

} // namespace shellshock::world
