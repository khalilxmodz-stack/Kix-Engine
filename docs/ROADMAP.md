# Kix Engine Roadmap

Checked items are implemented in source and covered by desktop tests or Android build checks. Physical-device behavior must be verified on a device before being marked device-tested.

## 0.5 — Mobile creator workspace (current)
- [x] C++17 runtime core, scene graph, and Camera3D.
- [x] Cube, Sphere, Plane, and Cylinder procedural meshes.
- [x] Dock-based mobile layout: left Assets/Scene tree, center viewport, right Inspector.
- [x] Drag-and-drop primitive placement from the left dock into the world.
- [x] Tap viewport or hierarchy to select an object.
- [x] Rename selected objects using Android's soft keyboard.
- [x] Live position values displayed near selected objects.
- [x] Axis-specific MOVE tool for X, Y, and Z.
- [x] Inspector controls for position, rotation, scale, RGB color, roughness, and metallic.
- [x] Bottom toolbar removed; top-bar Save and Move actions.
- [x] Camera-following floating-origin flat ground and visible grid.
- [x] Brighter ambient and procedural environment lighting/reflections.
- [x] Save/load KixScript in app-private storage.

## 0.6 — Rendering and scene authoring
- [ ] Actual GPU picking / ray-object intersection for precise selection.
- [ ] HDR cubemap environment lighting and prefiltered IBL.
- [ ] Screen-space reflections (SSR) or a mobile reflection alternative.
- [ ] Directional shadow maps with PCF filtering.
- [ ] Textures and image import.
- [ ] Undo/redo and numeric keyboard fields in the Inspector.
- [ ] External OBJ/glTF model import.
- [ ] Snap-to-grid and transform handles with axis arrows.

## 0.7 — Runtime systems
- [ ] Physics and collision.
- [ ] Fixed-timestep simulation.
- [ ] Input abstraction for touch, mouse, and keyboard.
- [ ] GPU profiling and per-device performance budgets.
- [ ] Vulkan backend evaluation.

## Rules
- Keep platform-specific APIs outside the portable core.
- Keep KixScript readable and beginner-friendly.
- Do not describe procedural reflections as ray tracing, SSR, or captured HDR IBL.
