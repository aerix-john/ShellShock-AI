# ShellShock AI

ShellShock AI is an independent C++ engine and AI competition platform. It is being built around a custom runtime, geometry, physics, rendering, and agent simulation stack rather than an existing game engine.

## Current foundation

- **C++20** native engine libraries and CMake build configuration.
- **SSCore** engine identity and foundational runtime target.
- **SSGeometry** initial 3D vector mathematics.
- **SSPhysics** fixed-step rigid-body translation with gravity, force and impulse support, quadratic aerodynamic drag, ground-plane collision, restitution, and friction.
- **CTest** tests for core math and physics behavior.
- **GitHub Actions** configure, build, and test workflow with compiler warnings treated as errors.

The current physics milestone is intentionally a foundation, not a finished high-end simulation. It currently models spherical bodies against a ground plane. Rotational dynamics, complex collision meshes, fluid interaction, vehicle-specific lift/thrust, and advanced contact solving remain future work.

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
| SSPhysics | Fixed-step rigid-body translation and ground contact | First implementation |
| SSRenderer | Rendering abstraction and GPU backends | Planned |
| SSAnimation | Animation and rig evaluation | Planned |
| SSCompute | GPU compute infrastructure | Planned |
| ShellShock Arena | Bot authoring and competitions | Planned |

The next realism milestones are six-degree-of-freedom rigid-body dynamics, vehicle and drone propulsion models, more complete collision detection, then physically based rendering and environment systems. Vulkan, scripting bindings, and asset pipelines will be introduced behind clear module boundaries.
