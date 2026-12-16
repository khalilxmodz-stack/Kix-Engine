# Kix Engine Roadmap
Feature status reflects committed code and automated checks; CI is not physical-device verification.

## 0.8.0 — Lua Creator
- [x] Remove active KixScript parser and input interpreter.
- [x] Store camera, objects, materials, key layout and skybox independently in SceneDocument.
- [x] Add embedded Lua 5.5.1 runtime and Lua scene serialization.
- [x] Migrate old 0.7 scene saves once through a compatibility importer.
- [x] Add Lua `update(dt)`, `Kix`, `Input.is_down`, `Keys` and `Joystick.left` bindings.
- [x] Limit script sizes and instruction execution; omit filesystem/process/debug libraries.
- [x] Add a large interactive virtual left joystick when RUN is active.
- [x] Keep single-finger camera orbit and two-finger pinch zoom.
- [x] Enlarge toolbar, asset tiles, Inspector controls and virtual buttons.
- [x] Add UVs to primitive meshes and PPM P3 albedo texture loading.
- [x] Render the generated cubemap as a skybox and use it for material reflections.
- [x] Save texture assignment and skybox state in Lua scenes.
- [x] Add Lua runtime and legacy migration regression tests.

## 0.8.x — Content workflow
- [ ] PNG/JPEG image decoding and Android document-picker import.
- [ ] Texture preview, UV tiling/offset and material presets.
- [ ] Import a six-face skybox or equirectangular HDR environment.
- [ ] Object duplicate/delete, scrollable scene list and undo/redo.
- [ ] In-app Lua editor with syntax highlighting, error panel and save.
- [ ] OBJ then glTF model import.

## 0.9 — Gameplay foundation
- [ ] Entity/component API and stable Lua handles for scene objects.
- [ ] Player controller, camera follow and character collider.
- [ ] Fixed-step physics, friction, restitution and collision layers.
- [ ] Input actions, gamepad support and configurable mobile control layouts.

## 1.0 — Payback-style prototype
- [ ] Vehicle physics and car controller.
- [ ] Third-person character movement, weapons and damage.
- [ ] Opponent/pedestrian AI and navigation.
- [ ] Streaming city blocks, traffic and mission framework.
- [ ] Audio, save slots, profiling and game export workflow.

## Current limits
- Lua currently operates on the selected object, not a full Entity/Component API.
- Texture importer currently supports PPM P3 only; PNG/JPEG/document picker are not part of 0.8.0.
- Skybox is procedural, not imported HDRI.
- Picking/gizmo drag remain approximate; physics and collision are not a full commercial engine.
- Android touch/GPU/performance still need testing on physical devices.
