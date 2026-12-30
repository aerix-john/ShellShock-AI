# ShellShock AI

ShellShock AI is an original open-world city game and custom C++ engine. Its long-term direction is a large, explorable urban world with driving, pedestrians, traffic, missions, dynamic time and weather, and systemic world simulation. It is being built around its own runtime, geometry, physics, rendering, and gameplay stack rather than an existing game engine or copied franchise assets.

## Current foundation

- **C++20** native engine libraries and CMake build configuration.
- **SSCore** engine identity and foundational runtime target.
- **SSGeometry** 3D vectors, unit-quaternion orientation math, and column-major 4×4 transforms.
- **SSPhysics** fixed-step rigid-body translation and rotation, smooth interpolated render transforms, gravity, force/impulse and torque support, principal inertia, gyroscopic precession, quadratic aerodynamic drag relative to configurable wind velocity, ground-plane response, sphere-to-sphere collision impulses, static collision bodies for arena geometry, swept continuous collision detection to prevent tunneling, penetration correction, and friction that transfers motion into spin.
- **SSFlight** virtual quadrotor model with four independently commanded motors, first-order motor spool response, thrust, rotor reaction torque, force-at-arm dynamics, and a normalized throttle/roll/pitch/yaw mixer for simulation agents.
- **SSWorld** deterministic grid-based world partitioning, streaming-cell deltas, generation-safe entity lifetimes, cell/type queries, and an accelerated pausable day/night clock; smooth weather presets for clear, cloudy, rain, storm, and fog, plus time-of-day solar/ambient lighting and wind/visibility outputs.
- **SSGameplay** camera-relative third-person character movement with sprint/jump and arcade vehicle handling with throttle, reverse, braking, lateral grip, handbrake, and speed-sensitive steering; route-following pedestrian and traffic agents with waypoint dwell, turning, and speed control; an event-driven mission director with sequential objectives, timed waits, prerequisites, unlocks, and completion/failure states; a smoothed third-person follow camera with orbit, pitch limits, zoom, and shoulder offset; vehicle seat occupancy with driver/passenger assignment, moving mounted poses, and safe world-space dismounts.
- **SSSave** versioned, checksummed save files for player transforms, world seed, game clock, currency, persistent entities, and mission progress.
- **SSArena** checkpoint race courses with directional gate validation, lap progression, crossing-fraction lap timing, multi-participant race sessions, and ranked leaderboards.
- **SSRenderer** perspective camera/view-projection matrices, sphere/AABB view-frustum culling, procedural indexed UV spheres and hard-edged box meshes with tangents/UVs/bounds, render-scene instance management and visible-item collection, CPU reference implementation of Cook–Torrance/GGX physically based direct lighting, directional/point/spot light sampling with inverse-square and soft-cone attenuation, ACES/Reinhard exposure and tone mapping with sRGB output conversion, 9-coefficient spherical-harmonics diffuse environment lighting, semantic-aware texture mip generation (linear, sRGB, and renormalized normal maps), bilinear/trilinear texture sampling, and repeat/clamp addressing, ambient approximation, and a matching HLSL shader source.
- **CTest** tests for core math, physics behavior, virtual flight dynamics, renderer systems, open-world partition/entity/clock/weather systems, and player/vehicle gameplay controllers, and NPC route simulation, and event-driven mission progression, and versioned save/load validation.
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
| SSWorld | Open-world partitioning, entity registry, and day/night clock | First implementation |
| SSGameplay | Character, vehicle, NPC, and mission systems | First implementation |
| SSSave | Versioned world/mission save files | First implementation |
| SSAnimation | Animation and rig evaluation | Planned |
| SSCompute | GPU compute infrastructure | Planned |
| ShellShock Arena | Bot authoring and competitions | Planned |

## Open-world game roadmap

The target is an original open-world city experience. The first world milestone provides deterministic sector coordinates, entity identity, and a game clock; it does not yet load city assets or render a playable city. Next gameplay milestones are crowd schedules and traffic-light rules, mission scripting and save state, a controllable third-person camera, weather/time presentation, and district-by-district streaming of actual world content. The aim is to build these as original systems and content, not to reproduce another game's map, story, characters, or assets. Vulkan, scripting bindings, and asset pipelines will be introduced behind clear module boundaries.
