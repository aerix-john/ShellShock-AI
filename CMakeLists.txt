cmake_minimum_required(VERSION 3.20)
project(ShellShockAI VERSION 0.1.0 LANGUAGES CXX)

option(SS_BUILD_TESTS "Build ShellShock engine tests" ON)
option(SS_ENABLE_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(ShellShockWarnings)

add_subdirectory(native/SSCore)
add_subdirectory(native/SSGeometry)
add_subdirectory(native/SSPhysics)
add_subdirectory(native/SSFlight)
add_subdirectory(native/SSArena)
add_subdirectory(native/SSRenderer)
add_subdirectory(native/SSWorld)
add_subdirectory(native/SSGameplay)
add_subdirectory(native/SSSave)

if(SS_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
