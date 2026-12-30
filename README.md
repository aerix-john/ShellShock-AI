# ShellShock AI

ShellShock AI is an independent C++ engine and AI competition platform. It is being built around a custom runtime, geometry, physics, rendering, and agent simulation stack rather than an existing game engine.

## Current foundation

- **C++20** native engine libraries and CMake build configuration.
- **SSCore** engine identity and foundational runtime target.
- **SSGeometry** 3D vectors, unit-quaternion orientation math, and column-major 4×4 transforms.
- **SSPhysics** fixed-step rigid-body translation and rotation, smooth interpolated render transforms, gravity, force/impulse and torque support, principal inertia, gyroscopic precession, quadratic aerodynamic drag relative to configurable wind velocity, ground-plane response, sphere-to-sphere collision impulses, static collision bodies for arena geometry, swept continuous collision detection to prevent tunneling, penetration correction, and friction that transfers motion into spin.
- **SSFlight** virtual quadrotor model with four independently commanded motors, first-order motor spool response, thrust, rotor reaction torque, force-at-arm dynamics, and a normalized throttle/roll/pitch/yaw mixer for simulation agents.
- **SSArena** checkpoint race courses with directional gate validation, lap progression, crossing-fraction lap timing, multi-participant race sessions, and ranked leaderboards.
- **SSRenderer** perspective camera/view-projection matrices, sphere/AABB view-frustum culling, procedural indexed UV spheres and hard-edged box meshes with tangents/UVs/bounds, render-scene instance management and visible-item collection, CPU reference implementation of Cook–Torrance/GGX physically based direct lighting, directional/point/spot light sampling with inverse-square and soft-cone attenuation, ACES/Reinhard exposure and tone mapping with sRGB output conversion, 9-coefficient spherical-harmonics diffuse environment lighting, semantic-aware texture mip generation (linear, sRGB, and renormalized normal maps), bilinear/trilinear texture sampling, and repeat/clamp addressing, ambient approximation, and a matching HLSL shader source.
- **CTest** tests for core math, physics behavior, virtual flight dynamics, and render interpolation.
- **GitHub Actions** configure, build, and test workflow with compiler warnings treated as errors.

The flight module is a game/simulation model. Its rotor and response values are configurable simulation parameters, not hardware specifications or real-world flight instructions. The ground friction setting is a dimensionless coefficient used with each body's surface friction. The physics milestone remains a deliberately small, dependency-free foundation. Bodies currently use spherical collision bounds. Dynamic and immovable static bodies can share a world. Pairwise sphere contacts resolve penetration, restitution, and friction impulses including angular response. The sweep-and-prune broad phase and swept sphere tests improve sparse-scene handling and catch fast pairwise crossings. Box/convex meshes, multi-point manifolds, joints, fluid interaction, and advanced constraint solving remain future work.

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
| SSGeometry | Vector and quaternion math | Initial |
| SSPhysics | Fixed-step 6-DOF rigid-body state and collisions | Early implementation |
| SSFlight | Virtual quadrotor motor and force model | First implementation |
| SSArena | Checkpoint racing, multi-bot sessions, and leaderboards | First implementation |
| SSRenderer | PBR reference math and HLSL shader source | Early foundation |
| SSRenderer | Rendering abstraction and GPU backends | Planned |
| SSAnimation | Animation and rig evaluation | Planned |
| SSCompute | GPU compute infrastructure | Planned |
| ShellShock Arena | Bot authoring and competitions | Planned |

Next milestones include race participant management and leaderboards, expanded collision shapes and contact manifolds, articulated constraints, and a complete GPU rendering backend with image-based lighting. Vulkan, scripting bindings, and asset pipelines will be introduced behind clear module boundaries.
