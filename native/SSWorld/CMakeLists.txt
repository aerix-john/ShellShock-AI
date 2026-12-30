add_library(SSWorld
  src/world.cpp
  src/environment.cpp
  src/world_streamer.cpp
  src/traffic_signals.cpp
  src/road_network.cpp
  src/city_generator.cpp
  src/city_district_baker.cpp
  src/world_cell_package.cpp
  src/interior_portals.cpp
)
add_library(ShellShock::World ALIAS SSWorld)

target_compile_features(SSWorld PUBLIC cxx_std_20)
target_include_directories(SSWorld
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(SSWorld PUBLIC ShellShock::Geometry ShellShock::Core)
ss_configure_target(SSWorld)
