# Kix Engine Roadmap

Checked items are implemented in source and covered by desktop tests or the Android build.

## 0.4 — Mobile Inspector and reflective materials (current)
- [x] C++17 runtime core, scene graph, and Camera3D.
- [x] Procedural Cube, Sphere, Plane, and Cylinder meshes with normals.
- [x] Mesh GPU buffers and material base color/roughness/metallic properties.
- [x] Android Inspector showing current object values.
- [x] Independent Position, Rotation, and Scale controls for X/Y/Z.
- [x] Independent red, green, and blue material color controls.
- [x] Roughness and metallic material controls.
- [x] Axis-constrained MOVE tool for X/Y/Z.
- [x] GGX microfacet specular response and Schlick Fresnel.
- [x] Directional lighting, hemisphere ambient contribution, tone mapping, and gamma correction.
- [x] Procedural sky/ground environment reflection approximation.
- [x] Scene save/load and README/license documentation.
- [ ] Physical-device interaction and performance verification.

## 0.5 — Real environment and shadows
- [ ] HDR environment maps and prefiltered cubemap IBL.
- [ ] Real-time screen-space reflections (SSR) or a suitable mobile reflection technique.
- [ ] Directional shadow maps with PCF filtering.
- [ ] Texture resources and image loading.
- [ ] Per-object picking by touching rendered surfaces.
- [ ] Undo/redo and editable numeric text fields.
- [ ] External OBJ/glTF mesh loading.

## 0.6 — Runtime systems
- [ ] Keyboard/mouse/touch input abstraction.
- [ ] Collision primitives and physics.
- [ ] Fixed-timestep simulation and physics regression tests.
- [ ] GPU profiling and device-specific performance budgets.
- [ ] Vulkan backend evaluation.

## Rules
- Keep platform-specific APIs outside the portable core.
- Keep KixScript deliberately readable and beginner-friendly.
- Do not describe procedural environment reflections as ray tracing, SSR, or a captured HDR cubemap.
- Do not mark device-only behavior as physically tested unless it was run on a device.
