# Kix Engine Roadmap

Only checked items are implemented in the repository.

## 0.1 — Portable core (current)
- [x] C++17 CMake project.
- [x] Vector3, quaternion, and Matrix4 mathematics.
- [x] Position, rotation, scale, and local transforms.
- [x] Parent/child scene graph and hierarchical world matrices.
- [x] Scene creation, selection, and frame updates.
- [x] Desktop tests and Android ABI build checks.
- [ ] API stability review and expanded coverage.

## 0.2 — Rendering foundation
- [ ] Render-device interface and graphics-resource lifetime rules.
- [ ] Camera and viewport.
- [ ] Mesh and vertex/index buffers.
- [ ] OpenGL ES 3.x backend.
- [ ] Basic materials, depth testing, and 3D draw calls.

## 0.3 — Content and interaction
- [ ] Asset loading and resource cache.
- [ ] Keyboard, mouse, and touch input abstraction.
- [ ] Android application host and lifecycle handling.
- [ ] A 3D example running on a physical Android device.

## 0.4 — Physics
- [ ] Transform-aware collision primitives.
- [ ] Broad/narrow phase collision and rigid-body integration.
- [ ] Fixed timestep and regression tests.

## 0.5 — Editor and advanced graphics
- [ ] Scene inspector and object hierarchy.
- [ ] Save/load scene format.
- [ ] PBR materials, lighting, and shadows.
- [ ] Vulkan backend evaluation and mobile profiling.

## Development rules
- Keep core independent of platform-specific windowing and graphics APIs.
- Prefer small modules with automated tests.
- Keep Android ARM32 and ARM64 checks in CI.
- Do not mark a feature complete until it builds and has an appropriate test or example.
