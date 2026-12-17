# Kix Single-Game Runtime Roadmap

The target is one Android open-world action/driving game, not a general-purpose game engine. Feature status reflects committed code and CI tests; CI is not physical-device verification.

## 0.9.0 — Asset and physics foundation
- [x] Static OBJ geometry import with UVs, normals, triangulation and basic MTL diffuse material support.
- [x] glTF 2.0 / GLB static geometry import, node world transforms and PBR base material factors.
- [x] PNG/JPEG base-colour image decoding and imported texture upload.
- [x] Imported model draw path and shadow-map support.
- [x] Per-object model path and persistent rigid-body parameters.
- [x] Static, dynamic and kinematic rigid-body modes.
- [x] Fixed-step simulation with AABB contacts, mass-weighted separation, restitution and friction impulses.
- [x] Basic character controller with gravity, jump, movement, wall blocking and rudimentary step attempt.
- [x] Higher-detail studio IBL with multiple softbox reflections.

## 0.9.x — Driving-game physics
- [ ] Dedicated vehicle body, four wheel contact points and suspension spring/damper model.
- [ ] Tire grip curve, lateral slip, handbrake and traction/braking forces.
- [ ] Drivetrain, gears, steering response and speed-sensitive steering.
- [ ] Stable capsule controller with slope limits, stair stepping and moving-platform support.
- [ ] Spatial broadphase (grid or dynamic AABB tree) to replace pairwise collision checks.
- [ ] Collision layers, trigger volumes and ray/shape queries.
- [ ] Debug overlays for velocity, contact normals, wheel forces and collision bounds.

## 0.10 — Game rendering and assets
- [ ] Normal, metallic-roughness, emissive and occlusion texture maps.
- [ ] Normal mapping, tone mapping and colour grading.
- [ ] Dynamic reflection probes for vehicles and selected environment locations.
- [ ] Optional screen-space reflections with low-end fallback.
- [ ] LODs, frustum culling, instancing and compressed mobile texture formats.
- [ ] glTF animation clips and skeletal mesh support.

## 0.11 — World and gameplay
- [ ] Streaming city blocks, traffic lanes and pedestrian zones.
- [ ] Vehicle and pedestrian AI, navigation and traffic signals.
- [ ] Damage, weapons, pickups and mission triggers.
- [ ] Audio, touch controls and optional controller support.
- [ ] Save slots, performance telemetry and graphics quality settings.

## 1.0 — First playable game
- [ ] One complete playable district.
- [ ] Player vehicle, on-foot movement and vehicle entry/exit.
- [ ] Traffic, police/chase prototype and several mission types.
- [ ] Stable frame pacing and memory budgets on ARM32 and ARM64.
- [ ] Repeatable install/build/release process and device QA.

## Current constraints
- Imported models are static meshes only; skeletal animation and morph targets are not supported.
- OBJ MTL support currently handles diffuse colour, shininess-to-roughness conversion and map_Kd.
- glTF texture import currently wires only the base-colour image.
- Rigid-body collision is AABB-based and uses pairwise object checks.
- The character controller is a capsule-sized AABB approximation.
- Reflections use a generated studio cubemap, not scene-captured probes or SSR.
- Android model files are currently loaded from the app-specific external models/ directory referenced by scene Lua; an in-app document picker is not included.
