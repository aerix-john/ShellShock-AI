#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace shellshock::script {

enum class Opcode : std::uint8_t {
    PushInteger,
    Add,
    Subtract,
    Equal,
    LessThan,
    Duplicate,
    Pop,
    Jump,
    JumpIfZero,
    WaitSeconds,
    EmitEvent,
    Halt
};

struct Instruction final {
    Opcode opcode{Opcode::Halt};
    std::int64_t integer_operand{0};
    double numeric_operand{0.0};
};

struct CompiledScript final {
    std::string name;
    std::vector<Instruction> instructions;

    void validate() const;
};

class ScriptAssembler final {
public:
    // Assembly syntax supports labels and: push, add, sub, eq, lt, dup, pop,
    // jump, jz, wait, emit, halt. Lines may contain # comments.
    [[nodiscard]] static CompiledScript assemble(
        std::string_view name,
        std::string_view source);
};

enum class ExecutionState : std::uint8_t {
    Ready,
    Running,
    Waiting,
    Halted,
    Faulted
};

struct VMSettings final {
    std::size_t instruction_budget_per_update{256U};
    std::size_t stack_limit{128U};
};

class ScriptVM final {
public:
    using EventSink =
        std::function<void(std::uint32_t event_id, std::int64_t payload)>;

    explicit ScriptVM(
        CompiledScript script,
        EventSink event_sink = {},
        VMSettings settings = {});

    void start();
    void reset();
    void update(double delta_seconds);

    [[nodiscard]] ExecutionState state() const noexcept { return state_; }
    [[nodiscard]] std::size_t instruction_pointer() const noexcept {
        return instruction_pointer_;
    }
    [[nodiscard]] std::size_t stack_depth() const noexcept {
        return stack_.size();
    }
    [[nodiscard]] double remaining_wait_seconds() const noexcept {
        return remaining_wait_seconds_;
    }
    [[nodiscard]] const std::string& fault_message() const noexcept {
        return fault_message_;
    }
    [[nodiscard]] const CompiledScript& script() const noexcept {
        return script_;
    }

private:
    void fault(std::string message) noexcept;
    [[nodiscard]] std::int64_t pop_value();

    CompiledScript script_;
    EventSink event_sink_;
    VMSettings settings_;
    std::vector<std::int64_t> stack_;
    std::size_t instruction_pointer_{0U};
    double remaining_wait_seconds_{0.0};
    ExecutionState state_{ExecutionState::Ready};
    std::string fault_message_;
};

} // namespace shellshock::script
