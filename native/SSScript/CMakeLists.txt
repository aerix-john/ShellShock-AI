add_library(SSScript
  src/script_vm.cpp
)
add_library(ShellShock::Script ALIAS SSScript)

target_compile_features(SSScript PUBLIC cxx_std_20)
target_include_directories(SSScript
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
ss_configure_target(SSScript)
