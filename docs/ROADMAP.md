# Kix Engine Roadmap

Checked items are implemented in source and covered by desktop tests or Android build checks. Physical-device behavior is not marked verified without device testing.

## 0.6 — Mobile editor, rendering and runtime (current)
- [x] C++17 scene core, Camera3D and procedural primitives.
- [x] Left Assets/Scene dock, 3D viewport and right Inspector.
- [x] Full scene save/restore for camera, object names, transforms, materials and animation settings.
- [x] World-space X/Y/Z transform arrows with touch dragging constrained to the selected axis.
- [x] Remove the visible editor grid while retaining a clean flat ground surface.
- [x] Directional shadow map with percentage-closer filtering.
- [x] Procedural six-face cubemap reflections with roughness-based mip selection.
- [x] RUN/STOP gravity simulation with fixed substeps and ground collision.
- [x] Slightly enlarged default primitives.
- [x] Android immersive fullscreen with focus-regain handling.

## 0.7 — Authoring and rendering quality
- [ ] Precise ray/mesh selection and multi-touch-safe editor navigation.
- [ ] HDR environment import and prefiltered physically based IBL.
- [ ] Cascaded shadows and adjustable quality settings.
- [ ] Material textures, normal maps and image import.
- [ ] Undo/redo, delete/duplicate and scrollable scene hierarchy.
- [ ] OBJ/glTF import and model resource management.

## 0.8 — Runtime systems
- [ ] Rigid-body collision between objects, friction and restitution controls.
- [ ] Shared fixed-step accumulator for physics and animation.
- [ ] Input abstraction for touch, mouse and keyboard.
- [ ] GPU profiling, device capability detection and rendering quality tiers.
- [ ] Vulkan backend evaluation.

## Technical boundaries
- The current reflection implementation is a generated cubemap, not SSR or ray tracing.
- Shadows use one directional depth map, not cascaded maps.
- Gravity collides with the flat floor; object-to-object rigid-body collisions remain future work.
- Desktop CI and APK packaging do not certify runtime behavior on every Android phone.
