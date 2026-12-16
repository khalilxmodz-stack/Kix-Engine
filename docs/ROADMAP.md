# Kix Engine Roadmap

This roadmap distinguishes implemented 0.7 features from planned work. A feature is not called device-verified merely because the Android APK builds.

## 0.7.1 — Mobile authoring and key input

- [x] C++17 scene core, Camera3D and procedural cube, sphere, plane and cylinder meshes.
- [x] Android NativeActivity application using OpenGL ES 3.0.
- [x] Landscape editor with Assets/Scene dock, central viewport and right Inspector.
- [x] Flat editor floor without the earlier visible grid.
- [x] Larger starter primitives, larger new-primitive defaults and one-time scale migration for older saved scenes.
- [x] World-space X/Y/Z transform handles with expanded touch hit testing and axis-constrained dragging.
- [x] Inspector position, rotation, scale, roughness, metallic and RGB controls.
- [x] Eight-swatch color picker and RGB fine adjustment.
- [x] Per-object Active Collision toggle persisted in KixScript.
- [x] Optional AABB object-to-object contacts when both objects enable Active Collision.
- [x] RUN/STOP gravity simulation and floor contact.
- [x] Sixteen draggable virtual input buttons with A–Z key assignment.
- [x] Physical keyboard input for supported mapped keys.
- [x] KixScript input block with key.map(KEY_NAME) conditions and selected-object coordinate updates.
- [x] Persistence for scene, camera, transforms, materials, collision flags, input script and virtual-key layout.
- [x] Fullscreen launch theme plus runtime immersive-sticky flags.
- [x] GGX lighting, one directional shadow map and generated cubemap reflections.
- [x] Linux/Windows core tests and Android ARM32/ARM64 packaging in CI.

## 0.7.1 — Android startup stability patch

- [x] Apply fullscreen flags through the NativeActivity window API.
- [x] Add EGL RGB565 fallback and startup-stage diagnostics.
- [x] Recover graphics after focus regain when EGL context is lost.
- [x] Cap rendering at 60 FPS on mobile GPUs.

## 0.8 — Scene editing workflow

- [ ] Accurate ray-based mesh picking and gizmo ray/plane intersection.
- [ ] Scrollable scene hierarchy and object delete/duplicate.
- [ ] Undo/redo and multi-selection.
- [ ] More flexible color controls and user material presets.
- [ ] Scene/project browser and asset management.
- [ ] Model import (OBJ first, then glTF).

## 0.9 — Runtime and physics

- [ ] General collision shapes and rotated-object collision bounds.
- [ ] Mass, friction, restitution and collision layers.
- [ ] Stable fixed-step accumulator with tunable simulation settings.
- [ ] More input events and script value types.
- [ ] Script validation feedback and editor-side script editing.

## 1.0 — Rendering and platform growth

- [ ] User-imported textures and normal maps.
- [ ] HDR environment import and prefiltered image-based lighting.
- [ ] Cascaded shadow maps and graphics quality presets.
- [ ] GPU timing/profiling and device capability detection.
- [ ] Vulkan backend evaluation.

## Known limitations in 0.7.0

- Object selection is approximate screen-space center-radius picking, not mesh ray picking.
- Gizmo dragging projects the selected world axis into screen space; it is not yet a full ray/plane constraint solver.
- Active Collision is a lightweight AABB response. Both objects must enable it; rotated bounds and full rigid-body behavior are not implemented.
- The KixScript input runtime is intentionally limited to simple variables, key conditions and selected-object position changes.
- Reflections use a procedural cubemap, not SSR, HDRI or ray tracing.
- Shadows use one directional depth map, not cascaded shadow maps.
- Android immersive mode behavior and frame rate still require testing on physical devices with different firmware and GPUs.
