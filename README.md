# ShellShock AI

ShellShock AI is an independent C++ engine and AI competition platform. The project is being built around a custom runtime, geometry, physics, rendering, and agent simulation stack rather than an existing game engine.

## Current foundation

- **C++20** native engine libraries.
- **CMake** project and build configuration.
- **SSCore** engine identity and core library target.
- **SSGeometry** initial 3D vector mathematics.
- **CTest**-based foundation tests.
- Compiler warning profiles for MSVC, GCC, and Clang.

## Build

Requirements: CMake 3.20+ and a C++20-capable compiler.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

For a development build with warnings treated as errors:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DSS_ENABLE_WARNINGS_AS_ERRORS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

## Architecture direction

| Module | Responsibility | Status |
|---|---|---|
| SSCore | Engine identity and foundational runtime | Initial |
| SSGeometry | 3D math primitives | Initial |
| SSPhysics | Collision and simulation | Planned |
| SSRenderer | Rendering abstraction and GPU backends | Planned |
| SSAnimation | Animation and rig evaluation | Planned |
| SSCompute | GPU compute infrastructure | Planned |
| ShellShock Arena | Bot authoring and competitions | Planned |

The first milestone deliberately keeps dependencies minimal. Vulkan, scripting bindings, asset pipelines, and advanced simulation systems will be introduced behind clear module boundaries after the native foundation is tested.
