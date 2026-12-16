# Kix Engine Roadmap

Checked items are implemented in source and covered by desktop tests or the Android build.

## 0.3 — Mobile 3D scene editor (current)
- [x] C++17 runtime core and scene graph.
- [x] Camera3D view matrix, orbit, pan, and zoom.
- [x] Procedural cube, UV sphere, plane, and cylinder mesh generation.
- [x] Mesh vertex/index data and per-vertex normals.
- [x] Material base color, roughness, and metallic parameters.
- [x] GLES 3.0 mesh buffers, normal lighting, and material shading.
- [x] KixScript shape declarations, camera settings, and per-second movement/rotation.
- [x] Android touch camera orbit and pinch zoom.
- [x] Mobile toolbar for adding/selecting/moving objects.
- [x] Save/load KixScript scenes in Android app-private storage.
- [x] Linux and Windows core tests and Android ARM32/ARM64 APK build.

## 0.4 — Assets and interaction
- [ ] External mesh import (OBJ/glTF).
- [ ] Texture resources and image loading.
- [ ] Picking objects by tapping their rendered surface.
- [ ] Undo/redo and numeric transform inspector.
- [ ] Keyboard/mouse input abstraction.
- [ ] Collision primitives and physics.
- [ ] Fixed-timestep simulation and physics regression tests.

## 0.5 — Advanced rendering
- [ ] Shadow maps and cascaded shadows.
- [ ] Image-based lighting and complete PBR pipeline.
- [ ] Vulkan backend evaluation.
- [ ] GPU profiling and device-specific performance budgets.

## Rules
- Keep platform-specific APIs outside the portable core.
- Keep KixScript deliberately readable and beginner-friendly.
- Do not mark device-only behavior as physically tested unless it was run on a device.
