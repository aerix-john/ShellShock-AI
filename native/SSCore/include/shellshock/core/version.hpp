#pragma once

#include <string_view>

namespace shellshock::core {

[[nodiscard]] std::string_view engine_name() noexcept;
[[nodiscard]] std::string_view engine_version() noexcept;

} // namespace shellshock::core
