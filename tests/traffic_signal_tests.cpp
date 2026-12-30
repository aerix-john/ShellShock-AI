#include "shellshock/world/traffic_signals.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

using shellshock::world::TrafficSignalColor;
using shellshock::world::TrafficSignalNetwork;
using shellshock::world::TrafficSignalPhase;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float lhs, float rhs, float tolerance = 1.0e-4F) {
    return std::fabs(lhs - rhs) <= tolerance;
}

std::vector<TrafficSignalPhase> standard_cycle() {
    return {
        {TrafficSignalColor::Green, 10.0F},
        {TrafficSignalColor::Amber, 2.0F},
        {TrafficSignalColor::Red, 8.0F}
    };
}

void test_signal_cycles_through_green_amber_red() {
    TrafficSignalNetwork signals;
    const auto id = signals.register_signal(standard_cycle());

    auto state = signals.state(id);
    expect(state.color == TrafficSignalColor::Green &&
               near(state.seconds_until_change, 10.0F),
           "signal begins in its first configured phase");

    signals.update(9.0F);
    state = signals.state(id);
    expect(state.color == TrafficSignalColor::Green &&
               near(state.seconds_until_change, 1.0F),
           "signal counts down to amber");

    signals.update(1.25F);
    state = signals.state(id);
    expect(state.color == TrafficSignalColor::Amber &&
               near(state.seconds_until_change, 1.75F),
           "signal enters amber after green");

    signals.update(2.0F);
    state = signals.state(id);
    expect(state.color == TrafficSignalColor::Red &&
               near(state.seconds_until_change, 7.75F),
           "signal enters red after amber");
}

void test_signal_offsets_support_junction_synchronization() {
    TrafficSignalNetwork signals;
    const auto first = signals.register_signal(standard_cycle(), 0.0);
    const auto second = signals.register_signal(standard_cycle(), 11.0);

    expect(signals.state(first).color == TrafficSignalColor::Green,
           "first junction approach starts green");
    expect(signals.state(second).color == TrafficSignalColor::Amber,
           "offset junction approach starts in the amber phase");

    signals.set_offset(second, 13.0);
    expect(signals.state(second).color == TrafficSignalColor::Red,
           "offset can be adjusted to synchronize signal groups");
}

void test_large_deltas_wrap_multiple_signal_cycles() {
    TrafficSignalNetwork signals;
    const auto id = signals.register_signal(standard_cycle());

    signals.update(41.5F);
    const auto state = signals.state(id);
    expect(state.color == TrafficSignalColor::Green &&
               near(state.seconds_until_change, 8.5F),
           "large update delta wraps over multiple full cycles deterministically");
}

void test_signal_ids_and_phase_definitions_are_validated() {
    TrafficSignalNetwork signals;
    bool rejected_empty = false;
    try {
        (void)signals.register_signal({});
    } catch (const std::invalid_argument&) {
        rejected_empty = true;
    }
    expect(rejected_empty, "empty signal phase list is rejected");

    bool rejected_duration = false;
    try {
        (void)signals.register_signal({
            {TrafficSignalColor::Green, 0.0F}
        });
    } catch (const std::invalid_argument&) {
        rejected_duration = true;
    }
    expect(rejected_duration, "zero phase duration is rejected");

    const auto id = signals.register_signal(standard_cycle());
    bool rejected_unknown = false;
    try {
        (void)signals.state(id + 10U);
    } catch (const std::out_of_range&) {
        rejected_unknown = true;
    }
    expect(rejected_unknown, "unknown traffic signal ID is rejected");

    bool rejected_delta = false;
    try {
        signals.update(-0.1F);
    } catch (const std::invalid_argument&) {
        rejected_delta = true;
    }
    expect(rejected_delta, "negative traffic signal delta is rejected");
}

} // namespace

int main() {
    test_signal_cycles_through_green_amber_red();
    test_signal_offsets_support_junction_synchronization();
    test_large_deltas_wrap_multiple_signal_cycles();
    test_signal_ids_and_phase_definitions_are_validated();

    std::cout << "All ShellShock traffic-signal tests passed.\n";
    return EXIT_SUCCESS;
}
