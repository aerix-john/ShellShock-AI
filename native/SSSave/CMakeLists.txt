add_library(SSSave
  src/save_game.cpp
)
add_library(ShellShock::Save ALIAS SSSave)

target_compile_features(SSSave PUBLIC cxx_std_20)
target_include_directories(SSSave
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(SSSave PUBLIC ShellShock::World ShellShock::Gameplay)
ss_configure_target(SSSave)
