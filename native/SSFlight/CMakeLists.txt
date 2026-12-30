add_library(SSFlight
  src/quadrotor.cpp
)
add_library(ShellShock::Flight ALIAS SSFlight)

target_compile_features(SSFlight PUBLIC cxx_std_20)
target_include_directories(SSFlight
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(SSFlight PUBLIC ShellShock::Physics)
ss_configure_target(SSFlight)
