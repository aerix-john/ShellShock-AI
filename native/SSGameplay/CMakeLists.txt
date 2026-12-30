add_library(SSGameplay
  src/character_motor.cpp
  src/vehicle_controller.cpp
  src/agents.cpp
  src/mission_director.cpp
  src/third_person_camera.cpp
  src/vehicle_seats.cpp
  src/vehicle_suspension.cpp
  src/vehicle_catalog.cpp
)
add_library(ShellShock::Gameplay ALIAS SSGameplay)

target_compile_features(SSGameplay PUBLIC cxx_std_20)
target_include_directories(SSGameplay
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(SSGameplay PUBLIC ShellShock::Physics ShellShock::Renderer ShellShock::World)
ss_configure_target(SSGameplay)
