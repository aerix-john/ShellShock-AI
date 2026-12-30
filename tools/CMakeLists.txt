add_executable(shellshock_city_baker
  city_baker/main.cpp
)
target_link_libraries(shellshock_city_baker PRIVATE ShellShock::World)
ss_configure_target(shellshock_city_baker)
