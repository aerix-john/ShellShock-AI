#include "shellshock/script/script_vm.hpp"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using shellshock::script::ExecutionState;
using shellshock::script::ScriptAssembler;
using shellshock::script::ScriptVM;
using shellshock::script::VMSettings;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

struct ObservedEvent final {
    std::uint32_t id{0U};
    std::int64_t payload{0};
};

void test_assembler_compiles_arithmetic_and_event_emission() {
    const auto script = ScriptAssembler::assemble(
        "delivery_reward",
        "push 19\n"
        "push 23\n"
        "add\n"
        "emit 1001\n"
        "halt\n");

    std::vector<ObservedEvent> events;
    ScriptVM vm{
        script,
        [&events](std::uint32_t id, std::int64_t payload) {
            events.push_back({id, payload});
        }
    };
    vm.start();
    vm.update(0.0);

    expect(vm.state() == ExecutionState::Halted &&
               events.size() == 1U &&
               events[0U].id == 1001U &&
               events[0U].payload == 42,
           "script assembles, executes arithmetic, and emits a gameplay event");
}

void test_labels_and_conditional_branches_execute_correctly() {
    const auto script = ScriptAssembler::assemble(
        "branch_test",
        "push 0\n"
        "jz skipped\n"
        "push 7\n"
        "emit 10\n"
        "skipped:\n"
        "push 9\n"
        "emit 20\n"
        "halt\n");

    std::vector<ObservedEvent> events;
    ScriptVM vm{
        script,
        [&events](std::uint32_t id, std::int64_t payload) {
            events.push_back({id, payload});
        }
    };
    vm.start();
    vm.update(0.0);

    expect(vm.state() == ExecutionState::Halted &&
               events.size() == 1U &&
               events[0U].id == 20U &&
               events[0U].payload == 9,
           "conditional jump skips commands until the target label");
}

void test_waits_yield_and_carry_remaining_frame_time() {
    const auto script = ScriptAssembler::assemble(
        "timed_activity",
        "wait 0.5\n"
        "push 5\n"
        "emit 1\n"
        "wait 1.0\n"
        "push 7\n"
        "emit 1\n"
        "halt\n");

    std::vector<std::int64_t> payloads;
    ScriptVM vm{
        script,
        [&payloads](std::uint32_t, std::int64_t payload) {
            payloads.push_back(payload);
        }
    };
    vm.start();

    vm.update(0.25);
    expect(vm.state() == ExecutionState::Waiting &&
               payloads.empty(),
           "timed instruction yields until the wait has elapsed");

    vm.update(0.75);
    expect(vm.state() == ExecutionState::Waiting &&
               payloads.size() == 1U &&
               payloads[0U] == 5,
           "remaining frame time executes the first event then enters the next wait");

    vm.update(0.5);
    expect(vm.state() == ExecutionState::Halted &&
               payloads.size() == 2U &&
               payloads[1U] == 7,
           "second wait completes and emits the final event");
}

void test_instruction_budget_bounds_infinite_loops() {
    const auto script = ScriptAssembler::assemble(
        "bounded_loop",
        "again:\n"
        "jump again\n");
    VMSettings settings;
    settings.instruction_budget_per_update = 12U;

    ScriptVM vm{script, {}, settings};
    vm.start();
    vm.update(0.0);

    expect(vm.state() == ExecutionState::Running &&
               vm.instruction_pointer() == 0U,
           "infinite branch loop is limited to the per-update instruction budget");
}

void test_runtime_faults_on_stack_underflow_and_integer_overflow() {
    const auto underflow = ScriptAssembler::assemble(
        "underflow",
        "add\n"
        "halt\n");
    ScriptVM underflow_vm{underflow};
    underflow_vm.start();
    underflow_vm.update(0.0);
    expect(underflow_vm.state() == ExecutionState::Faulted &&
               !underflow_vm.fault_message().empty(),
           "stack underflow moves script into a faulted state");

    const auto overflow = ScriptAssembler::assemble(
        "overflow",
        "push 9223372036854775807\n"
        "push 1\n"
        "add\n"
        "halt\n");
    ScriptVM overflow_vm{overflow};
    overflow_vm.start();
    overflow_vm.update(0.0);
    expect(overflow_vm.state() == ExecutionState::Faulted,
           "checked script arithmetic detects integer overflow");
}

void test_invalid_assembly_and_program_budgets_are_rejected() {
    bool rejected_label = false;
    try {
        (void)ScriptAssembler::assemble("bad_label", "jump nowhere\n");
    } catch (const std::invalid_argument&) {
        rejected_label = true;
    }
    expect(rejected_label, "unknown script label is rejected");

    bool rejected_wait = false;
    try {
        (void)ScriptAssembler::assemble("bad_wait", "wait 0\nhalt\n");
    } catch (const std::invalid_argument&) {
        rejected_wait = true;
    }
    expect(rejected_wait, "zero duration script wait is rejected");

    bool rejected_budget = false;
    try {
        VMSettings settings;
        settings.stack_limit = 0U;
        ScriptVM vm{
            ScriptAssembler::assemble("bad_budget", "halt\n"),
            {},
            settings
        };
        (void)vm;
    } catch (const std::invalid_argument&) {
        rejected_budget = true;
    }
    expect(rejected_budget, "zero script stack budget is rejected");
}

} // namespace

int main() {
    test_assembler_compiles_arithmetic_and_event_emission();
    test_labels_and_conditional_branches_execute_correctly();
    test_waits_yield_and_carry_remaining_frame_time();
    test_instruction_budget_bounds_infinite_loops();
    test_runtime_faults_on_stack_underflow_and_integer_overflow();
    test_invalid_assembly_and_program_budgets_are_rejected();

    std::cout << "All ShellShock script VM tests passed.\n";
    return EXIT_SUCCESS;
}
