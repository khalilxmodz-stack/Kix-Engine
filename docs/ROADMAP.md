# Kix Engine Roadmap

Checked items are implemented in source and are covered by a build, test, or example.

## 0.2 — First renderer milestone (current)
- [x] C++17 runtime core and scene graph.
- [x] Vector, quaternion, transform, and matrix math.
- [x] Small KixScript scene-description parser.
- [x] OpenGL ES 3.0 shaders and cube mesh.
- [x] EGL window/context management with Android NativeActivity.
- [x] Debug APK build for Android ARM64 and ARM32.
- [x] Linux and Windows core builds and tests.
- [ ] Touch-driven camera and object controls.

## 0.3 — Renderer and assets
- [ ] Camera component and configurable view/projection.
- [ ] Mesh resource API and external model loading.
- [ ] Texture loading and material resources.
- [ ] Lighting and shadow foundations.
- [ ] Frame timing and GPU profiling.

## 0.4 — Physics and interaction
- [ ] Input abstraction for touch, keyboard, and mouse.
- [ ] Collision primitives and broad phase.
- [ ] Rigid-body simulation with fixed timestep.
- [ ] Physics regression tests.

## 0.5 — Editor and advanced graphics
- [ ] Scene hierarchy and inspector.
- [ ] Save/load scene format and KixScript editor.
- [ ] PBR materials and shadow maps.
- [ ] Vulkan backend evaluation.
- [ ] Mobile performance budgets.

## Rules
- Keep platform-specific APIs outside the portable core.
- Keep KixScript deliberately readable and beginner-friendly.
- Test every new runtime feature on desktop or Android before marking it complete.
