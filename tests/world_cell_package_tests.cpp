#include "shellshock/world/world_cell_package.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using shellshock::world::WorldCellPackage;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void write_u32(std::vector<std::byte>& bytes, std::uint32_t value) {
    for (std::size_t index = 0U; index < 4U; ++index) {
        bytes.push_back(static_cast<std::byte>(
            (value >> (index * 8U)) & 0xFFU));
    }
}

void write_u64(std::vector<std::byte>& bytes, std::uint64_t value) {
    for (std::size_t index = 0U; index < 8U; ++index) {
        bytes.push_back(static_cast<std::byte>(
            (value >> (index * 8U)) & 0xFFU));
    }
}

std::uint64_t fnv1a64(std::span<const std::byte> bytes) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (const auto value : bytes) {
        hash ^= static_cast<std::uint64_t>(
            std::to_integer<std::uint8_t>(value));
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::vector<std::byte> make_package(
    std::string_view path,
    std::span<const std::byte> payload) {
    std::vector<std::byte> bytes{
        std::byte{'S'}, std::byte{'S'}, std::byte{'C'}, std::byte{'E'},
        std::byte{'L'}, std::byte{'L'}, std::byte{'0'}, std::byte{'1'}
    };
    write_u32(bytes, 1U);
    write_u32(bytes, 1U);

    const std::uint64_t data_offset =
        16U + 28U + static_cast<std::uint64_t>(path.size());
    write_u32(bytes, static_cast<std::uint32_t>(path.size()));
    write_u64(bytes, data_offset);
    write_u64(bytes, static_cast<std::uint64_t>(payload.size()));
    write_u64(bytes, fnv1a64(payload));
    for (const char character : path) {
        bytes.push_back(static_cast<std::byte>(static_cast<unsigned char>(character)));
    }
    bytes.insert(bytes.end(), payload.begin(), payload.end());
    return bytes;
}

void test_package_reader_parses_and_verifies_asset_contents() {
    const std::array<std::byte, 5U> payload{{
        std::byte{'h'}, std::byte{'e'}, std::byte{'l'},
        std::byte{'l'}, std::byte{'o'}
    }};
    WorldCellPackage package{make_package("buildings/block.bin", payload)};

    expect(package.asset_count() == 1U &&
               package.package_size_bytes() > payload.size(),
           "package reader parses header and file table");
    const auto loaded = package.asset("buildings/block.bin");
    expect(loaded.size() == payload.size() &&
               std::equal(loaded.begin(), loaded.end(), payload.begin()),
           "asset view returns the correct verified payload bytes");
}

void test_package_reader_rejects_missing_and_corrupted_assets() {
    const std::array<std::byte, 4U> payload{{
        std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}
    }};
    auto bytes = make_package("roads/road.bin", payload);
    WorldCellPackage package{bytes};

    bool missing = false;
    try {
        (void)package.asset("missing.bin");
    } catch (const std::out_of_range&) {
        missing = true;
    }
    expect(missing, "missing asset path is reported");

    bytes.back() ^= std::byte{0x40};
    WorldCellPackage corrupted{std::move(bytes)};
    bool rejected_hash = false;
    try {
        (void)corrupted.asset("roads/road.bin");
    } catch (const std::runtime_error&) {
        rejected_hash = true;
    }
    expect(rejected_hash, "asset checksum rejects corrupted payload data");
}

void test_package_reader_rejects_invalid_headers_and_offsets() {
    const std::array<std::byte, 2U> payload{{std::byte{8}, std::byte{9}}};
    auto invalid_magic = make_package("asset.bin", payload);
    invalid_magic[0U] = std::byte{'X'};
    bool rejected_magic = false;
    try {
        WorldCellPackage package{std::move(invalid_magic)};
        (void)package;
    } catch (const std::runtime_error&) {
        rejected_magic = true;
    }
    expect(rejected_magic, "invalid magic is rejected");

    auto invalid_offset = make_package("asset.bin", payload);
    invalid_offset[16U + 4U] = std::byte{0U};
    bool rejected_offset = false;
    try {
        WorldCellPackage package{std::move(invalid_offset)};
        (void)package;
    } catch (const std::runtime_error&) {
        rejected_offset = true;
    }
    expect(rejected_offset, "invalid table data offset is rejected");
}

void test_package_reader_rejects_unsafe_asset_paths() {
    const std::array<std::byte, 1U> payload{{std::byte{1}}};
    bool rejected = false;
    try {
        WorldCellPackage package{make_package("../outside.bin", payload)};
        (void)package;
    } catch (const std::runtime_error&) {
        rejected = true;
    }
    expect(rejected, "parent traversal in asset path is rejected");
}

void test_package_reader_loads_package_from_disk() {
    const std::array<std::byte, 3U> payload{{
        std::byte{'c'}, std::byte{'i'}, std::byte{'t'}
    }};
    const auto path = std::filesystem::temp_directory_path() /
        "shellshock_world_cell_test.sscell";
    {
        const auto bytes = make_package("props/tree.bin", payload);
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output.write(
            reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
    }

    const auto package = WorldCellPackage::load(path);
    expect(package.asset("props/tree.bin").size() == payload.size(),
           "package loader reads a package from the filesystem");
    std::error_code error;
    std::filesystem::remove(path, error);
}

} // namespace

int main() {
    test_package_reader_parses_and_verifies_asset_contents();
    test_package_reader_rejects_missing_and_corrupted_assets();
    test_package_reader_rejects_invalid_headers_and_offsets();
    test_package_reader_rejects_unsafe_asset_paths();
    test_package_reader_loads_package_from_disk();

    std::cout << "All ShellShock world-cell package tests passed.\n";
    return EXIT_SUCCESS;
}
