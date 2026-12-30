#pragma once

#include <cstdint>
#include <vector>

namespace shellshock::world {

using TrafficSignalId = std::uint32_t;

enum class TrafficSignalColor : std::uint8_t {
    Red,
    Amber,
    Green
};

struct TrafficSignalPhase final {
    TrafficSignalColor color{TrafficSignalColor::Red};
    float duration_seconds{1.0F};
};

struct TrafficSignalSnapshot final {
    TrafficSignalColor color{TrafficSignalColor::Red};
    float seconds_until_change{0.0F};
    std::uint32_t phase_index{0U};
    double cycle_elapsed_seconds{0.0};
};

class TrafficSignalNetwork final {
public:
    [[nodiscard]] TrafficSignalId register_signal(
        std::vector<TrafficSignalPhase> phases,
        double initial_offset_seconds = 0.0);

    void set_offset(TrafficSignalId signal, double offset_seconds);
    void update(float delta_seconds);

    [[nodiscard]] TrafficSignalSnapshot state(TrafficSignalId signal) const;
    [[nodiscard]] std::size_t signal_count() const noexcept {
        return signals_.size();
    }

private:
    struct Signal final {
        std::vector<TrafficSignalPhase> phases;
        double cycle_duration_seconds{0.0};
        double elapsed_seconds{0.0};
    };

    [[nodiscard]] const Signal& find(TrafficSignalId signal) const;
    [[nodiscard]] Signal& find(TrafficSignalId signal);

    std::vector<Signal> signals_;
};

} // namespace shellshock::world
