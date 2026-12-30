#include "shellshock/core/version.hpp"

namespace shellshock::core {

std::string_view engine_name() noexcept {
    return "ShellShock AI";
}

std::string_view engine_version() noexcept {
    return "0.1.0";
}

} // namespace shellshock::core
