#include "shellshock/script/script_vm.hpp"

#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace shellshock::script {
namespace {

struct ParsedLine final {
    std::size_t source_line{0U};
    std::string command;
    std::vector<std::string> operands;
    std::size_t instruction_index{0U};
};

[[nodiscard]] bool valid_identifier(std::string_view text) noexcept {
    if (text.empty()) {
        return false;
    }
    const auto is_first = [](char value) {
        return (value >= 'a' && value <= 'z') ||
               (value >= 'A' && value <= 'Z') ||
               value == '_';
    };
    const auto is_rest = [&is_first](char value) {
        return is_first(value) || (value >= '0' && value <= '9');
    };
    if (!is_first(text.front())) {
        return false;
    }
    for (const char value : text.substr(1U)) {
        if (!is_rest(value)) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] std::int64_t parse_integer(
    const std::string& token,
    std::size_t line_number) {
    std::int64_t value = 0;
    const auto result = std::from_chars(
        token.data(), token.data() + token.size(), value);
    if (result.ec != std::errc{} ||
        result.ptr != token.data() + token.size()) {
        throw std::invalid_argument(
            "Script line " + std::to_string(line_number) +
            ": invalid integer operand '" + token + "'");
    }
    return value;
}

[[nodiscard]] double parse_number(
    const std::string& token,
    std::size_t line_number) {
    char* end = nullptr;
    const double value = std::strtod(token.c_str(), &end);
    if (end == token.c_str() ||
        end != token.c_str() + token.size() ||
        !std::isfinite(value)) {
        throw std::invalid_argument(
            "Script line " + std::to_string(line_number) +
            ": invalid numeric operand '" + token + "'");
    }
    return value;
}

void require_operand_count(
    const ParsedLine& line,
    std::size_t expected) {
    if (line.operands.size() != expected) {
        throw std::invalid_argument(
            "Script line " + std::to_string(line.source_line) +
            ": command '" + line.command + "' expects " +
            std::to_string(expected) + " operand(s)");
    }
}

[[nodiscard]] Opcode parse_opcode(
    const ParsedLine& line) {
    const auto& command = line.command;
    if (command == "push") return Opcode::PushInteger;
    if (command == "add") return Opcode::Add;
    if (command == "sub") return Opcode::Subtract;
    if (command == "eq") return Opcode::Equal;
    if (command == "lt") return Opcode::LessThan;
    if (command == "dup") return Opcode::Duplicate;
    if (command == "pop") return Opcode::Pop;
    if (command == "jump") return Opcode::Jump;
    if (command == "jz") return Opcode::JumpIfZero;
    if (command == "wait") return Opcode::WaitSeconds;
    if (command == "emit") return Opcode::EmitEvent;
    if (command == "halt") return Opcode::Halt;

    throw std::invalid_argument(
        "Script line " + std::to_string(line.source_line) +
        ": unknown command '" + command + "'");
}

[[nodiscard]] bool recognized_opcode(Opcode opcode) noexcept {
    switch (opcode) {
    case Opcode::PushInteger:
    case Opcode::Add:
    case Opcode::Subtract:
    case Opcode::Equal:
    case Opcode::LessThan:
    case Opcode::Duplicate:
    case Opcode::Pop:
    case Opcode::Jump:
    case Opcode::JumpIfZero:
    case Opcode::WaitSeconds:
    case Opcode::EmitEvent:
    case Opcode::Halt:
        return true;
    }
    return false;
}

[[nodiscard]] std::int64_t checked_add(
    std::int64_t lhs,
    std::int64_t rhs) {
    if ((rhs > 0 &&
         lhs > std::numeric_limits<std::int64_t>::max() - rhs) ||
        (rhs < 0 &&
         lhs < std::numeric_limits<std::int64_t>::min() - rhs)) {
        throw std::overflow_error("Script integer addition overflowed");
    }
    return lhs + rhs;
}

[[nodiscard]] std::int64_t checked_subtract(
    std::int64_t lhs,
    std::int64_t rhs) {
    if ((rhs < 0 &&
         lhs > std::numeric_limits<std::int64_t>::max() + rhs) ||
        (rhs > 0 &&
         lhs < std::numeric_limits<std::int64_t>::min() + rhs)) {
        throw std::overflow_error("Script integer subtraction overflowed");
    }
    return lhs - rhs;
}

} // namespace

void CompiledScript::validate() const {
    if (name.empty() || instructions.empty()) {
        throw std::invalid_argument("Compiled script requires a name and instructions");
    }

    for (std::size_t index = 0U; index < instructions.size(); ++index) {
        const auto& instruction = instructions[index];
        if (!recognized_opcode(instruction.opcode)) {
            throw std::invalid_argument("Compiled script contains an unknown opcode");
        }

        if (instruction.opcode == Opcode::Jump ||
            instruction.opcode == Opcode::JumpIfZero) {
            if (instruction.integer_operand < 0 ||
                static_cast<std::uint64_t>(instruction.integer_operand) >=
                    static_cast<std::uint64_t>(instructions.size())) {
                throw std::invalid_argument("Compiled script branch target is out of range");
            }
        } else if (instruction.opcode == Opcode::WaitSeconds) {
            if (!std::isfinite(instruction.numeric_operand) ||
                instruction.numeric_operand <= 0.0) {
                throw std::invalid_argument("Compiled script wait duration must be positive");
            }
        } else if (instruction.opcode == Opcode::EmitEvent) {
            if (instruction.integer_operand <= 0 ||
                static_cast<std::uint64_t>(instruction.integer_operand) >
                    static_cast<std::uint64_t>(
                        std::numeric_limits<std::uint32_t>::max())) {
                throw std::invalid_argument("Compiled script event ID is out of range");
            }
        }
    }
}

CompiledScript ScriptAssembler::assemble(
    std::string_view name,
    std::string_view source) {
    if (name.empty()) {
        throw std::invalid_argument("Script name cannot be empty");
    }

    std::unordered_map<std::string, std::size_t> labels;
    std::vector<ParsedLine> parsed_lines;
    std::istringstream input{std::string(source)};
    std::string raw_line;
    std::size_t line_number = 0U;
    std::size_t instruction_index = 0U;

    while (std::getline(input, raw_line)) {
        ++line_number;
        const std::size_t comment = raw_line.find('#');
        if (comment != std::string::npos) {
            raw_line.resize(comment);
        }

        std::istringstream line_stream{raw_line};
        std::string first_token;
        if (!(line_stream >> first_token)) {
            continue;
        }

        if (!first_token.empty() && first_token.back() == ':') {
            first_token.pop_back();
            if (!valid_identifier(first_token) ||
                !labels.emplace(first_token, instruction_index).second) {
                throw std::invalid_argument(
                    "Script line " + std::to_string(line_number) +
                    ": invalid or duplicate label");
            }
            if (!(line_stream >> first_token)) {
                continue;
            }
        }

        ParsedLine parsed;
        parsed.source_line = line_number;
        parsed.command = first_token;
        parsed.instruction_index = instruction_index;
        std::string operand;
        while (line_stream >> operand) {
            parsed.operands.push_back(std::move(operand));
        }
        parsed_lines.push_back(std::move(parsed));
        ++instruction_index;
    }

    CompiledScript compiled;
    compiled.name = std::string(name);
    compiled.instructions.reserve(parsed_lines.size());

    for (const auto& line : parsed_lines) {
        const Opcode opcode = parse_opcode(line);
        Instruction instruction;
        instruction.opcode = opcode;

        switch (opcode) {
        case Opcode::PushInteger:
            require_operand_count(line, 1U);
            instruction.integer_operand =
                parse_integer(line.operands[0U], line.source_line);
            break;
        case Opcode::Jump:
        case Opcode::JumpIfZero: {
            require_operand_count(line, 1U);
            const auto iterator = labels.find(line.operands[0U]);
            if (iterator == labels.end()) {
                throw std::invalid_argument(
                    "Script line " + std::to_string(line.source_line) +
                    ": unknown label '" + line.operands[0U] + "'");
            }
            instruction.integer_operand =
                static_cast<std::int64_t>(iterator->second);
            break;
        }
        case Opcode::WaitSeconds:
            require_operand_count(line, 1U);
            instruction.numeric_operand =
                parse_number(line.operands[0U], line.source_line);
            break;
        case Opcode::EmitEvent:
            require_operand_count(line, 1U);
            instruction.integer_operand =
                parse_integer(line.operands[0U], line.source_line);
            break;
        case Opcode::Add:
        case Opcode::Subtract:
        case Opcode::Equal:
        case Opcode::LessThan:
        case Opcode::Duplicate:
        case Opcode::Pop:
        case Opcode::Halt:
            require_operand_count(line, 0U);
            break;
        }
        compiled.instructions.push_back(instruction);
    }

    compiled.validate();
    return compiled;
}

ScriptVM::ScriptVM(
    CompiledScript script,
    EventSink event_sink,
    VMSettings settings)
    : script_(std::move(script)),
      event_sink_(std::move(event_sink)),
      settings_(settings) {
    script_.validate();
    if (settings_.instruction_budget_per_update == 0U ||
        settings_.stack_limit == 0U) {
        throw std::invalid_argument("Script VM budgets must be positive");
    }
    stack_.reserve(settings_.stack_limit);
}

void ScriptVM::start() {
    reset();
    state_ = ExecutionState::Running;
}

void ScriptVM::reset() {
    stack_.clear();
    instruction_pointer_ = 0U;
    remaining_wait_seconds_ = 0.0;
    fault_message_.clear();
    state_ = ExecutionState::Ready;
}

void ScriptVM::fault(std::string message) noexcept {
    fault_message_ = std::move(message);
    state_ = ExecutionState::Faulted;
}

std::int64_t ScriptVM::pop_value() {
    if (stack_.empty()) {
        throw std::runtime_error("Script stack underflow");
    }
    const std::int64_t value = stack_.back();
    stack_.pop_back();
    return value;
}

void ScriptVM::update(double delta_seconds) {
    if (!std::isfinite(delta_seconds) || delta_seconds < 0.0) {
        throw std::invalid_argument("Script VM delta must be finite and non-negative");
    }
    if (state_ == ExecutionState::Ready ||
        state_ == ExecutionState::Halted ||
        state_ == ExecutionState::Faulted) {
        return;
    }

    double remaining_delta = delta_seconds;
    if (state_ == ExecutionState::Waiting) {
        if (remaining_delta < remaining_wait_seconds_) {
            remaining_wait_seconds_ -= remaining_delta;
            return;
        }
        remaining_delta -= remaining_wait_seconds_;
        remaining_wait_seconds_ = 0.0;
        state_ = ExecutionState::Running;
    }

    std::size_t executed = 0U;
    try {
        while (executed < settings_.instruction_budget_per_update &&
               state_ == ExecutionState::Running) {
            if (instruction_pointer_ >= script_.instructions.size()) {
                throw std::runtime_error("Script reached the end without Halt");
            }

            const Instruction instruction =
                script_.instructions[instruction_pointer_];
            ++instruction_pointer_;
            ++executed;

            switch (instruction.opcode) {
            case Opcode::PushInteger:
                if (stack_.size() >= settings_.stack_limit) {
                    throw std::runtime_error("Script stack limit exceeded");
                }
                stack_.push_back(instruction.integer_operand);
                break;
            case Opcode::Add: {
                const std::int64_t rhs = pop_value();
                const std::int64_t lhs = pop_value();
                stack_.push_back(checked_add(lhs, rhs));
                break;
            }
            case Opcode::Subtract: {
                const std::int64_t rhs = pop_value();
                const std::int64_t lhs = pop_value();
                stack_.push_back(checked_subtract(lhs, rhs));
                break;
            }
            case Opcode::Equal: {
                const std::int64_t rhs = pop_value();
                const std::int64_t lhs = pop_value();
                stack_.push_back(lhs == rhs ? 1 : 0);
                break;
            }
            case Opcode::LessThan: {
                const std::int64_t rhs = pop_value();
                const std::int64_t lhs = pop_value();
                stack_.push_back(lhs < rhs ? 1 : 0);
                break;
            }
            case Opcode::Duplicate:
                if (stack_.empty()) {
                    throw std::runtime_error("Script stack underflow");
                }
                if (stack_.size() >= settings_.stack_limit) {
                    throw std::runtime_error("Script stack limit exceeded");
                }
                stack_.push_back(stack_.back());
                break;
            case Opcode::Pop:
                (void)pop_value();
                break;
            case Opcode::Jump:
                instruction_pointer_ =
                    static_cast<std::size_t>(instruction.integer_operand);
                break;
            case Opcode::JumpIfZero: {
                const std::int64_t condition = pop_value();
                if (condition == 0) {
                    instruction_pointer_ =
                        static_cast<std::size_t>(instruction.integer_operand);
                }
                break;
            }
            case Opcode::WaitSeconds:
                if (remaining_delta >= instruction.numeric_operand) {
                    remaining_delta -= instruction.numeric_operand;
                } else {
                    remaining_wait_seconds_ =
                        instruction.numeric_operand - remaining_delta;
                    remaining_delta = 0.0;
                    state_ = ExecutionState::Waiting;
                }
                break;
            case Opcode::EmitEvent: {
                const std::int64_t payload = pop_value();
                if (!event_sink_) {
                    throw std::runtime_error("Script attempted to emit an event without an event sink");
                }
                event_sink_(
                    static_cast<std::uint32_t>(instruction.integer_operand),
                    payload);
                break;
            }
            case Opcode::Halt:
                state_ = ExecutionState::Halted;
                break;
            }
        }
    } catch (const std::exception& exception) {
        fault(exception.what());
    }

    if (executed >= settings_.instruction_budget_per_update &&
        state_ == ExecutionState::Running) {
        // Execution resumes on the next update; the instruction budget bounds
        // how much work a script can do in a single simulation frame.
        return;
    }
}

} // namespace shellshock::script
