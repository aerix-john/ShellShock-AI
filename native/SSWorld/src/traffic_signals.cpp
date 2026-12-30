#include "shellshock/world/traffic_signals.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace shellshock::world {
namespace {

[[nodiscard]] bool valid_color(TrafficSignalColor color) noexcept {
    switch (color) {
    case TrafficSignalColor::Red:
    case TrafficSignalColor::Amber:
    case TrafficSignalColor::Green:
        return true;
    }
    return false;
}

[[nodiscard]] double wrapped_offset(
    double offset,
    double cycle_duration) noexcept {
    return std::fmod(offset, cycle_duration);
}

} // namespace

TrafficSignalNetwork::Signal& TrafficSignalNetwork::find(TrafficSignalId signal) {
    if (signal == 0U || static_cast<std::size_t>(signal) > signals_.size()) {
        throw std::out_of_range("Traffic signal ID is not registered");
    }
    return signals_[static_cast<std::size_t>(signal - 1U)];
}

const TrafficSignalNetwork::Signal& TrafficSignalNetwork::find(
    TrafficSignalId signal) const {
    if (signal == 0U || static_cast<std::size_t>(signal) > signals_.size()) {
        throw std::out_of_range("Traffic signal ID is not registered");
    }
    return signals_[static_cast<std::size_t>(signal - 1U)];
}

TrafficSignalId TrafficSignalNetwork::register_signal(
    std::vector<TrafficSignalPhase> phases,
    double initial_offset_seconds) {
    if (phases.empty() ||
        phases.size() > static_cast<std::size_t>(
            std::numeric_limits<std::uint32_t>::max()) ||
        !std::isfinite(initial_offset_seconds) ||
        initial_offset_seconds < 0.0) {
        throw std::invalid_argument("Traffic signal requires valid phases and a non-negative offset");
    }
    if (signals_.size() >=
        static_cast<std::size_t>(std::numeric_limits<TrafficSignalId>::max())) {
        throw std::length_error("Traffic signal network reached its ID limit");
    }

    double cycle_duration = 0.0;
    for (const auto& phase : phases) {
        if (!valid_color(phase.color) ||
            !std::isfinite(phase.duration_seconds) ||
            phase.duration_seconds <= 0.0F) {
            throw std::invalid_argument("Traffic signal phase is invalid");
        }
        cycle_duration += static_cast<double>(phase.duration_seconds);
        if (!std::isfinite(cycle_duration)) {
            throw std::invalid_argument("Traffic signal cycle duration overflowed");
        }
    }

    Signal signal;
    signal.phases = std::move(phases);
    signal.cycle_duration_seconds = cycle_duration;
    signal.elapsed_seconds =
        wrapped_offset(initial_offset_seconds, cycle_duration);
    signals_.push_back(std::move(signal));
    return static_cast<TrafficSignalId>(signals_.size());
}

void TrafficSignalNetwork::set_offset(
    TrafficSignalId signal,
    double offset_seconds) {
    auto& entry = find(signal);
    if (!std::isfinite(offset_seconds) || offset_seconds < 0.0) {
        throw std::invalid_argument("Traffic signal offset must be finite and non-negative");
    }
    entry.elapsed_seconds =
        wrapped_offset(offset_seconds, entry.cycle_duration_seconds);
}

void TrafficSignalNetwork::update(float delta_seconds) {
    if (!std::isfinite(delta_seconds) || delta_seconds < 0.0F) {
        throw std::invalid_argument("Traffic signal update delta must be finite and non-negative");
    }
    if (delta_seconds == 0.0F) {
        return;
    }

    for (auto& signal : signals_) {
        signal.elapsed_seconds = std::fmod(
            signal.elapsed_seconds + static_cast<double>(delta_seconds),
            signal.cycle_duration_seconds);
    }
}

TrafficSignalSnapshot TrafficSignalNetwork::state(
    TrafficSignalId signal) const {
    const auto& entry = find(signal);
    double elapsed = entry.elapsed_seconds;

    for (std::size_t index = 0U; index < entry.phases.size(); ++index) {
        const double phase_duration =
            static_cast<double>(entry.phases[index].duration_seconds);
        if (elapsed < phase_duration || index + 1U == entry.phases.size()) {
            const double remaining = phase_duration - elapsed;
            return {
                entry.phases[index].color,
                static_cast<float>(std::max(remaining, 0.0)),
                static_cast<std::uint32_t>(index),
                entry.elapsed_seconds
            };
        }
        elapsed -= phase_duration;
    }

    throw std::logic_error("Traffic signal phase resolution failed");
}

} // namespace shellshock::world
