#include "shellshock/save/save_game.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <system_error>
#include <type_traits>
#include <utility>

namespace shellshock::save {
namespace {

constexpr std::array<std::uint8_t, 8U> magic{{
    0x53U, 0x53U, 0x41U, 0x56U, 0x45U, 0x30U, 0x30U, 0x31U
}};
constexpr std::size_t header_size = 28U;
constexpr std::uint64_t maximum_file_size = 64ULL * 1024ULL * 1024ULL;
constexpr std::uint32_t maximum_entities = 100000U;
constexpr std::uint32_t maximum_missions = 10000U;

class Writer final {
public:
    template <typename UInt>
    void write_unsigned(UInt value) {
        static_assert(std::is_unsigned_v<UInt>);
        for (std::size_t index = 0U; index < sizeof(UInt); ++index) {
            const auto byte = static_cast<std::uint8_t>(
                (value >> (index * 8U)) & static_cast<UInt>(0xFFU));
            bytes_.push_back(byte);
        }
    }

    void write_float(float value) {
        write_unsigned(std::bit_cast<std::uint32_t>(value));
    }

    void write_double(double value) {
        write_unsigned(std::bit_cast<std::uint64_t>(value));
    }

    void write_bool(bool value) {
        write_unsigned(static_cast<std::uint8_t>(value ? 1U : 0U));
    }

    void write_vec3(const geometry::Vec3& value) {
        write_float(value.x);
        write_float(value.y);
        write_float(value.z);
    }

    void write_transform(const world::WorldTransform& transform) {
        write_vec3(transform.position);
        const auto orientation = transform.orientation.normalized();
        write_float(orientation.w);
        write_float(orientation.x);
        write_float(orientation.y);
        write_float(orientation.z);
        write_vec3(transform.scale);
    }

    [[nodiscard]] const std::vector<std::uint8_t>& bytes() const noexcept {
        return bytes_;
    }

    [[nodiscard]] std::vector<std::uint8_t> take() && {
        return std::move(bytes_);
    }

private:
    std::vector<std::uint8_t> bytes_;
};

class Reader final {
public:
    explicit Reader(const std::vector<std::uint8_t>& bytes)
        : bytes_(bytes) {}

    template <typename UInt>
    [[nodiscard]] UInt read_unsigned() {
        static_assert(std::is_unsigned_v<UInt>);
        require(sizeof(UInt));
        UInt value = 0;
        for (std::size_t index = 0U; index < sizeof(UInt); ++index) {
            const UInt byte = static_cast<UInt>(bytes_[offset_++]);
            value |= static_cast<UInt>(byte << (index * 8U));
        }
        return value;
    }

    [[nodiscard]] float read_float() {
        return std::bit_cast<float>(read_unsigned<std::uint32_t>());
    }

    [[nodiscard]] double read_double() {
        return std::bit_cast<double>(read_unsigned<std::uint64_t>());
    }

    [[nodiscard]] bool read_bool() {
        const auto value = read_unsigned<std::uint8_t>();
        if (value > 1U) {
            throw std::runtime_error("Save file contains an invalid boolean");
        }
        return value != 0U;
    }

    [[nodiscard]] geometry::Vec3 read_vec3() {
        return {read_float(), read_float(), read_float()};
    }

    [[nodiscard]] world::WorldTransform read_transform() {
        world::WorldTransform transform;
        transform.position = read_vec3();
        transform.orientation = {
            read_float(), read_float(), read_float(), read_float()
        };
        transform.scale = read_vec3();
        return transform;
    }

    [[nodiscard]] std::size_t remaining() const noexcept {
        return bytes_.size() - offset_;
    }

private:
    void require(std::size_t count) const {
        if (count > bytes_.size() - offset_) {
            throw std::runtime_error("Save file ended unexpectedly");
        }
    }

    const std::vector<std::uint8_t>& bytes_;
    std::size_t offset_{0U};
};

[[nodiscard]] bool finite(const geometry::Vec3& value) noexcept {
    return std::isfinite(value.x) &&
           std::isfinite(value.y) &&
           std::isfinite(value.z);
}

[[nodiscard]] bool valid_entity_kind(world::EntityKind kind) noexcept {
    switch (kind) {
    case world::EntityKind::Player:
    case world::EntityKind::Pedestrian:
    case world::EntityKind::Vehicle:
    case world::EntityKind::Prop:
    case world::EntityKind::MissionActor:
        return true;
    }
    return false;
}

[[nodiscard]] bool valid_mission_state(gameplay::MissionState state) noexcept {
    switch (state) {
    case gameplay::MissionState::Locked:
    case gameplay::MissionState::Available:
    case gameplay::MissionState::Active:
    case gameplay::MissionState::Completed:
    case gameplay::MissionState::Failed:
        return true;
    }
    return false;
}

void validate_transform(const world::WorldTransform& transform) {
    if (!finite(transform.position) ||
        !finite(transform.scale) ||
        transform.scale.x <= 0.0F ||
        transform.scale.y <= 0.0F ||
        transform.scale.z <= 0.0F ||
        !std::isfinite(transform.orientation.w) ||
        !std::isfinite(transform.orientation.x) ||
        !std::isfinite(transform.orientation.y) ||
        !std::isfinite(transform.orientation.z) ||
        !std::isfinite(transform.orientation.length_squared()) ||
        transform.orientation.length_squared() <= 1.0e-14F) {
        throw std::invalid_argument("Save data contains an invalid world transform");
    }
}

void validate_data(const SaveGameData& data) {
    if (!std::isfinite(data.game_seconds_of_day) ||
        data.game_seconds_of_day < 0.0 ||
        data.game_seconds_of_day >= world::GameClock::seconds_per_day ||
        !std::isfinite(data.game_time_scale) ||
        data.game_time_scale < 0.0 ||
        data.game_time_scale > 1000.0) {
        throw std::invalid_argument("Save data contains invalid game-clock values");
    }

    validate_transform(data.player_transform);

    if (data.persistent_entities.size() > maximum_entities ||
        data.missions.size() > maximum_missions) {
        throw std::length_error("Save data contains too many persistent records");
    }

    std::vector<std::uint64_t> entity_ids;
    entity_ids.reserve(data.persistent_entities.size());
    for (const auto& entity : data.persistent_entities) {
        if (entity.persistent_id == 0U || !valid_entity_kind(entity.kind)) {
            throw std::invalid_argument("Save data contains an invalid persistent entity");
        }
        validate_transform(entity.transform);
        entity_ids.push_back(entity.persistent_id);
    }
    std::sort(entity_ids.begin(), entity_ids.end());
    if (std::adjacent_find(entity_ids.begin(), entity_ids.end()) != entity_ids.end()) {
        throw std::invalid_argument("Save data contains duplicate persistent entity IDs");
    }

    std::vector<std::uint32_t> mission_ids;
    mission_ids.reserve(data.missions.size());
    for (const auto& mission : data.missions) {
        if (mission.mission_id == 0U ||
            !valid_mission_state(mission.state) ||
            !std::isfinite(mission.remaining_seconds) ||
            mission.remaining_seconds < 0.0F) {
            throw std::invalid_argument("Save data contains invalid mission progress");
        }
        mission_ids.push_back(mission.mission_id);
    }
    std::sort(mission_ids.begin(), mission_ids.end());
    if (std::adjacent_find(mission_ids.begin(), mission_ids.end()) != mission_ids.end()) {
        throw std::invalid_argument("Save data contains duplicate mission IDs");
    }
}

[[nodiscard]] std::uint64_t checksum(
    const std::vector<std::uint8_t>& bytes) noexcept {
    constexpr std::uint64_t offset_basis = 14695981039346656037ULL;
    constexpr std::uint64_t prime = 1099511628211ULL;
    std::uint64_t result = offset_basis;
    for (const std::uint8_t byte : bytes) {
        result ^= static_cast<std::uint64_t>(byte);
        result *= prime;
    }
    return result;
}

[[nodiscard]] std::vector<std::uint8_t> encode_payload(
    const SaveGameData& data) {
    Writer writer;
    writer.write_unsigned(data.world_seed);
    writer.write_unsigned(data.game_day_index);
    writer.write_double(data.game_seconds_of_day);
    writer.write_double(data.game_time_scale);
    writer.write_bool(data.game_paused);
    writer.write_unsigned(data.currency);
    writer.write_transform(data.player_transform);

    std::vector<PersistentEntityRecord> entities = data.persistent_entities;
    std::sort(
        entities.begin(), entities.end(),
        [](const auto& lhs, const auto& rhs) {
            return lhs.persistent_id < rhs.persistent_id;
        });
    writer.write_unsigned(static_cast<std::uint32_t>(entities.size()));
    for (const auto& entity : entities) {
        writer.write_unsigned(entity.persistent_id);
        writer.write_unsigned(static_cast<std::uint8_t>(entity.kind));
        writer.write_transform(entity.transform);
    }

    std::vector<SavedMissionProgress> missions = data.missions;
    std::sort(
        missions.begin(), missions.end(),
        [](const auto& lhs, const auto& rhs) {
            return lhs.mission_id < rhs.mission_id;
        });
    writer.write_unsigned(static_cast<std::uint32_t>(missions.size()));
    for (const auto& mission : missions) {
        writer.write_unsigned(mission.mission_id);
        writer.write_unsigned(static_cast<std::uint8_t>(mission.state));
        writer.write_unsigned(mission.objective_index);
        writer.write_unsigned(mission.objective_progress);
        writer.write_float(mission.remaining_seconds);
    }

    return std::move(writer).take();
}

[[nodiscard]] SaveGameData decode_payload(
    const std::vector<std::uint8_t>& payload) {
    Reader reader{payload};
    SaveGameData data;
    data.world_seed = reader.read_unsigned<std::uint64_t>();
    data.game_day_index = reader.read_unsigned<std::uint64_t>();
    data.game_seconds_of_day = reader.read_double();
    data.game_time_scale = reader.read_double();
    data.game_paused = reader.read_bool();
    data.currency = reader.read_unsigned<std::uint64_t>();
    data.player_transform = reader.read_transform();

    const auto entity_count = reader.read_unsigned<std::uint32_t>();
    if (entity_count > maximum_entities) {
        throw std::runtime_error("Save file contains too many persistent entities");
    }
    data.persistent_entities.reserve(entity_count);
    for (std::uint32_t index = 0U; index < entity_count; ++index) {
        PersistentEntityRecord entity;
        entity.persistent_id = reader.read_unsigned<std::uint64_t>();
        entity.kind = static_cast<world::EntityKind>(
            reader.read_unsigned<std::uint8_t>());
        entity.transform = reader.read_transform();
        data.persistent_entities.push_back(entity);
    }

    const auto mission_count = reader.read_unsigned<std::uint32_t>();
    if (mission_count > maximum_missions) {
        throw std::runtime_error("Save file contains too many mission records");
    }
    data.missions.reserve(mission_count);
    for (std::uint32_t index = 0U; index < mission_count; ++index) {
        SavedMissionProgress mission;
        mission.mission_id = reader.read_unsigned<std::uint32_t>();
        mission.state = static_cast<gameplay::MissionState>(
            reader.read_unsigned<std::uint8_t>());
        mission.objective_index = reader.read_unsigned<std::uint32_t>();
        mission.objective_progress = reader.read_unsigned<std::uint32_t>();
        mission.remaining_seconds = reader.read_float();
        data.missions.push_back(mission);
    }

    if (reader.remaining() != 0U) {
        throw std::runtime_error("Save file contains unexpected trailing payload data");
    }
    validate_data(data);
    return data;
}

[[nodiscard]] std::vector<std::uint8_t> make_file_bytes(
    const std::vector<std::uint8_t>& payload) {
    Writer header_writer;
    for (const std::uint8_t value : magic) {
        header_writer.write_unsigned(value);
    }
    header_writer.write_unsigned(format_version);
    header_writer.write_unsigned(static_cast<std::uint64_t>(payload.size()));
    header_writer.write_unsigned(checksum(payload));

    auto result = std::move(header_writer).take();
    result.insert(result.end(), payload.begin(), payload.end());
    return result;
}

} // namespace

void SaveGameFile::save(
    const std::filesystem::path& path,
    const SaveGameData& data) {
    if (path.empty()) {
        throw std::invalid_argument("Save path cannot be empty");
    }
    validate_data(data);

    const auto payload = encode_payload(data);
    if (payload.size() > maximum_file_size - header_size) {
        throw std::length_error("Save payload exceeds the supported file size");
    }
    const auto file_bytes = make_file_bytes(payload);
    const std::filesystem::path temporary_path = path.string() + ".tmp";

    {
        std::ofstream output(temporary_path, std::ios::binary | std::ios::trunc);
        if (!output) {
            throw std::runtime_error("Could not open temporary save file for writing");
        }
        output.write(
            reinterpret_cast<const char*>(file_bytes.data()),
            static_cast<std::streamsize>(file_bytes.size()));
        output.flush();
        if (!output) {
            output.close();
            std::error_code cleanup_error;
            std::filesystem::remove(temporary_path, cleanup_error);
            throw std::runtime_error("Failed while writing save file");
        }
    }

    std::error_code rename_error;
    std::filesystem::rename(temporary_path, path, rename_error);
    if (rename_error) {
        std::error_code remove_error;
        std::filesystem::remove(path, remove_error);
        rename_error.clear();
        std::filesystem::rename(temporary_path, path, rename_error);
    }
    if (rename_error) {
        std::error_code cleanup_error;
        std::filesystem::remove(temporary_path, cleanup_error);
        throw std::runtime_error("Could not replace destination save file");
    }
}

SaveGameData SaveGameFile::load(const std::filesystem::path& path) {
    if (path.empty()) {
        throw std::invalid_argument("Save path cannot be empty");
    }

    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) {
        throw std::runtime_error("Could not open save file");
    }

    const std::streamoff file_size = input.tellg();
    if (file_size < static_cast<std::streamoff>(header_size) ||
        static_cast<std::uint64_t>(file_size) > maximum_file_size) {
        throw std::runtime_error("Save file size is invalid");
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(file_size));
    input.seekg(0, std::ios::beg);
    input.read(
        reinterpret_cast<char*>(bytes.data()),
        static_cast<std::streamsize>(bytes.size()));
    if (!input) {
        throw std::runtime_error("Could not read complete save file");
    }

    if (!std::equal(magic.begin(), magic.end(), bytes.begin())) {
        throw std::runtime_error("Save file magic does not match");
    }

    std::vector<std::uint8_t> header_bytes(
        bytes.begin() + static_cast<std::ptrdiff_t>(magic.size()),
        bytes.begin() + static_cast<std::ptrdiff_t>(header_size));
    Reader header_reader{header_bytes};
    const auto version = header_reader.read_unsigned<std::uint32_t>();
    if (version != format_version) {
        throw std::runtime_error("Save file version is not supported");
    }

    const auto payload_size = header_reader.read_unsigned<std::uint64_t>();
    const auto expected_checksum = header_reader.read_unsigned<std::uint64_t>();
    if (payload_size != static_cast<std::uint64_t>(bytes.size() - header_size)) {
        throw std::runtime_error("Save file payload length does not match the header");
    }

    std::vector<std::uint8_t> payload(
        bytes.begin() + static_cast<std::ptrdiff_t>(header_size),
        bytes.end());
    if (checksum(payload) != expected_checksum) {
        throw std::runtime_error("Save file checksum verification failed");
    }

    return decode_payload(payload);
}

} // namespace shellshock::save
