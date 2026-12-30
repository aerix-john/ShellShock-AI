add_library(SSArena
  src/race_course.cpp
  src/race_session.cpp
)
add_library(ShellShock::Arena ALIAS SSArena)

target_compile_features(SSArena PUBLIC cxx_std_20)
target_include_directories(SSArena
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(SSArena PUBLIC ShellShock::Geometry)
ss_configure_target(SSArena)
