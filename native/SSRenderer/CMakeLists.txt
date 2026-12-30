add_library(SSRenderer
  src/pbr.cpp
  src/camera.cpp
  src/mesh.cpp
  src/mesh_package.cpp
  src/scene.cpp
  src/light.cpp
  src/color_pipeline.cpp
  src/image_based_lighting.cpp
  src/texture.cpp
)
add_library(ShellShock::Renderer ALIAS SSRenderer)

target_compile_features(SSRenderer PUBLIC cxx_std_20)
target_include_directories(SSRenderer
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(SSRenderer PUBLIC ShellShock::Geometry)
ss_configure_target(SSRenderer)
