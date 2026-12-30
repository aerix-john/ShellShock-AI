add_library(SSGeometry INTERFACE)
add_library(ShellShock::Geometry ALIAS SSGeometry)

target_compile_features(SSGeometry INTERFACE cxx_std_20)
target_include_directories(SSGeometry
  INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
