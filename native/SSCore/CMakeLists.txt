add_library(SSCore
  src/version.cpp
  src/job_system.cpp
)
add_library(ShellShock::Core ALIAS SSCore)

target_compile_features(SSCore PUBLIC cxx_std_20)
target_include_directories(SSCore
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
find_package(Threads REQUIRED)
target_link_libraries(SSCore PUBLIC Threads::Threads)
ss_configure_target(SSCore)
