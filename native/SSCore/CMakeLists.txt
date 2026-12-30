add_library(SSCore
  src/version.cpp
)
add_library(ShellShock::Core ALIAS SSCore)

target_compile_features(SSCore PUBLIC cxx_std_20)
target_include_directories(SSCore
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
ss_configure_target(SSCore)
