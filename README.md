# ShellShock AI

ShellShock AI is an original open-world urban game built on a custom C++ engine. The primary game is a seamless, explorable city: walkable neighborhoods, drivable roads, enterable buildings, pedestrians, road traffic, dynamic weather, day/night cycles, activities, and story/side missions. It is not a tank game or a bot-arena game. The flight and race prototypes are optional legacy experiments and are disabled in the default build. All world content, characters, vehicles, storylines, and visual identity are original.

## Current foundation

- **C++20** native engine libraries and CMake build configuration.
- **SSCore** engine identity, a sparse-set/data-oriented ECS with generation-safe entities and component queries, and a multithreaded job system with futures, idle barriers, exception propagation, and orderly shutdown.
- **SSGeometry** 3D vectors, unit-quaternion orientation math, and column-major 4×4 transforms.
- **SSPhysics** fixed-step rigid-body translation and rotation, gravity, forces/torques, gyroscopic response, swept sphere contacts, plus spherical-cap buoyancy, water-current drag, and rotational damping; advanced vehicle suspension, deformable bodies, buoyancy, and articulated characters remain on the roadmap.
- **SSWorld** deterministic city-sector partitioning, generation-safe world entities, an asynchronous cell streamer with pending/resident memory budgets, cancellable requests, and day/night/environment systems; smooth weather presets for clear, cloudy, rain, storm, and fog, plus time-of-day solar/ambient lighting and wind/visibility outputs.
- **SSGameplay** camera-relative third-person character movement with sprint/jump and vehicle dynamics with four-point spring/damper suspension, grounded wheel contacts, tire-friction limits, powered/braked wheels, steering response, and an optional arcade controller; route-following pedestrian and traffic agents with waypoint dwell, turning, speed control, and red/amber/green signal compliance; an event-driven mission director with sequential objectives, timed waits, prerequisites, unlocks, and completion/failure states; a smoothed third-person follow camera with orbit, pitch limits, zoom, and shoulder offset; vehicle seat occupancy with driver/passenger assignment, moving mounted poses, and safe world-space dismounts.
- **SSSave** versioned, checksummed save files for player transforms, world seed, game clock, currency, persistent entities, and mission progress.
- **SSScript** a small mission/event scripting assembler and bytecode VM with labels, branching, checked arithmetic, timed waits, event emission, instruction budgets, and fault isolation.
- **SSRenderer** perspective camera/view-projection matrices, sphere/AABB view-frustum culling, procedural indexed UV spheres and hard-edged box meshes with tangents/UVs/bounds, render-scene instance management and visible-item collection, CPU reference implementation of Cook–Torrance/GGX physically based direct lighting, directional/point/spot light sampling with inverse-square and soft-cone attenuation, ACES/Reinhard exposure and tone mapping with sRGB output conversion, 9-coefficient spherical-harmonics diffuse environment lighting, semantic-aware texture mip generation (linear, sRGB, and renormalized normal maps), bilinear/trilinear texture sampling, and repeat/clamp addressing, ambient approximation, and a matching HLSL shader source.
- **CTest** tests for core math, physics behavior, virtual flight dynamics, renderer systems, open-world partition/entity/clock/weather systems, and player/vehicle gameplay controllers, and NPC route simulation, and event-driven mission progression, and versioned save/load validation.
- **GitHub Actions** configure, build, and test workflow with compiler warnings treated as errors.

The physics foundation is intentionally incremental: current dynamic contacts primarily use spherical bounds. The city target requires richer vehicle collision shapes, suspension, wheel/tire response, character capsules, static world meshes, water interaction, and animation-driven collision.

## City asset bake pipeline

Build a deterministic starter district, then package its cell folder for the asynchronous world streamer:

```sh
cmake --build build --target shellshock_city_baker
./build/tools/shellshock_city_baker --output build/city_source --cell-x 0 --cell-z 0 --seed 42 --blocks-x 2 --blocks-z 2
python tools/asset_pipeline/pack_world.py --source build/city_source --output build/world --world-id shellshock-city
```

The baker writes district metadata, building parcels, street props, road lanes, and traffic-signal intersections. The packer turns each `x_z` folder into a reproducible `.sscell` bundle and emits `world_manifest.json`.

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

## Primary game architecture

| Module | Responsibility | Status |
|---|---|---|
| SSCore | Entity/component runtime and multithreaded jobs | First implementation |
| SSGeometry | Vector and quaternion math | Initial |
| SSPhysics | Fixed-step 6-DOF rigid-body state and collisions | Early implementation |
| SSRenderer | PBR reference math and HLSL shader source | Early foundation |
| SSRenderer | Rendering abstraction and GPU backends | Planned |
| SSWorld | Open-world partitioning, entity registry, and day/night clock | First implementation |
| SSGameplay | Character, vehicle, NPC, and mission systems | First implementation |
| SSSave | Versioned world/mission save files | First implementation |
| SSScript | Compiled mission/event bytecode runtime | First implementation |
| SSAnimation | Animation and rig evaluation | Planned |
| SSCompute | GPU compute infrastructure | Planned |
| ShellShock Arena | Bot authoring and competitions | Planned |

## Open-world production roadmap

1. **World runtime:** sparse-set ECS, job system, memory-budgeted asynchronous district/interior streaming, deterministic district generation, connected roads, building parcel descriptors, street furniture, persistent entity IDs, and repeatable simulation. The cell loader reserves memory before dispatch, runs off-thread, rejects oversized payloads, validates `.sscell` packages and every asset checksum, and releases budget on unload.
2. **Player experience:** third-person character locomotion, animation state machines, interaction prompts, camera collision, and seamless enter/exit for vehicles and interiors.
3. **City simulation:** advanced multi-axle suspension/tire response, pedestrians with schedules and navigation, signal-controlled traffic with configurable junction cycles, crowds, shops/services, and ambient events.
4. **World presentation:** a real GPU renderer with HLSL shader permutations, PBR materials, shadowing, reflections, atmospheric scattering, volumetric weather, water, and GPU-driven foliage/prop placement.
5. **Content production:** an original mission/dialogue runtime, save checkpoints, Python asset validation/conversion tools, C# editor tools, and platform-specific build pipelines.

The current repository is an engine/gameplay foundation, not yet a finished playable open-world game. The default build is focused on the city project. The earlier bot-racing/flight code can still be built separately with `-DSS_BUILD_BOT_ARENA_EXPERIMENTS=ON`; it is not the main game. Platform-specific console shader formats and SDK integrations will only be enabled where their official toolchains are available.
