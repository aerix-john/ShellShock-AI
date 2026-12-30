add_library(SSPhysics
  src/physics_world.cpp
  src/buoyancy.cpp
)
add_library(ShellShock::Physics ALIAS SSPhysics)

target_compile_features(SSPhysics PUBLIC cxx_std_20)
target_include_directories(SSPhysics
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(SSPhysics PUBLIC ShellShock::Geometry)
ss_configure_target(SSPhysics)
