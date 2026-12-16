# Kix Engine

Kix Engine is a **source-available, proprietary 3D engine** written in C++17. It targets Android with OpenGL ES 3.0 and uses a compact scene language named KixScript. The repository is public for project visibility, but it is not an OSI-approved open-source project.

> **Current status: 0.5.0 — dock-based mobile 3D editor, infinite-style flat grid world, drag-and-drop primitives, object selection, rename, and a live Inspector.**

## 0.5 — Godot-inspired mobile workspace

The Android editor now uses three docked areas:

- **Left dock:** primitive asset library and scene hierarchy. Drag Cube, Sphere, Plane, or Cylinder from the library into the world. Tap an item in the hierarchy to select it.
- **Center viewport:** bright flat ground, camera-relative grid, object selection, camera orbit, object placement, and XYZ position labels beside the selected object.
- **Right Inspector:** selected object's Position, Rotation, Scale, RGB color, Roughness, and Metallic values.

The bottom toolbar has been removed. The top bar contains MOVE and SAVE. The selected object's name can be edited from RENAME SELECTED on the left or by tapping the name field in the Inspector; the Android keyboard opens for text entry.

### Moving objects

Select an object in the viewport or scene hierarchy. Turn on MOVE in the top bar, then choose X, Y, or Z in the right Inspector. Drag in the viewport to move only along that axis. The XYZ readout beside the object updates as it moves. The Inspector's +/- buttons also edit each axis independently.

When MOVE is off, dragging in the viewport orbits the camera. Pinch with two fingers to zoom. Dropping a primitive from the left Assets dock places it at the world location under the finger.

### Infinite-style flat world

The editor creates a large flat ground tile and re-centers it around the camera target. Its 100-unit grid follows the camera, so the boundary remains outside the view as you navigate. The world is always flat; this is a floating-origin editor floor, not a finite mesh object in the scene hierarchy.

## Rendering

- C++17 scene core, Camera3D, transforms, and procedural Cube/Sphere/Plane/Cylinder meshes.
- OpenGL ES 3.0 indexed mesh rendering and per-vertex normals.
- GGX microfacet specular response, Schlick Fresnel, roughness/metallic controls.
- Directional key light, brighter hemisphere-style ambient contribution, tone mapping, and gamma correction.
- Procedural sky/ground environment reflections affected by camera view, Fresnel, metallic, and roughness.
- Depth testing, perspective camera projection, and a camera-following grid.

**Rendering limitation:** the current reflection is a procedural environment approximation generated in a shader. It is not a captured HDR cubemap, screen-space reflection (SSR), ray tracing, or full image-based lighting (IBL). Shadow maps and texture-based materials remain future work.

## KixScript

KixScript is intentionally smaller than Python. It is a readable scene-description language, not a full general-purpose language.

```text
scene "Creator Scene"
camera_position 0 4 12
camera_target 0 0 0

sphere "Metal Ball"
position 0 0 0
color 0.82 0.86 0.95
material 0.12 0.9
end

cube "Moving Cube"
position 2 0 0
color 0.2 0.65 1
move 0 0.25 0
rotate_speed 0 35 0
end
```

Supported commands include `scene`, `camera_position`, `camera_target`, `cube`, `sphere`, `plane`, `cylinder`, `position`, `rotation`, `scale`, `color`, `material`, `move`, `rotate_speed`, `spin`, and `end`.

## Build on Android

Requirements: Android SDK, NDK 27.2.12479018, CMake 3.22.1, JDK 17, and Gradle 8.9.

```sh
gradle --no-daemon :app:assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

APK output: `app/build/outputs/apk/debug/app-debug.apk`. The APK targets ARM64 (`arm64-v8a`) and ARM32 (`armeabi-v7a`).

## Build and test the portable core

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

GitHub Actions builds and tests Linux and Windows, and builds the Android debug APK for both ARM ABIs.

## License and permissions

Kix Engine is distributed under the custom **Kix Proprietary License (All Rights Reserved)** in [LICENSE](LICENSE), not MIT, Apache-2.0, or another OSI-approved open-source license. Additional modification, redistribution, or commercial-use rights require written permission, subject to applicable law and rights granted by GitHub's Terms of Service.

Because the repository is public, GitHub's Terms of Service still grant certain rights to view and fork public repositories through GitHub. A custom license cannot cancel that platform grant. To prevent future public access and GitHub forks, change repository visibility to **Private**. Existing forks and copies may remain. See [GitHub Terms, Section 5](https://docs.github.com/en/site-policy/github-terms/github-terms-of-service#5-license-grant-to-other-users).

The license is a template and does not guarantee the outcome of legal action. Ownership, evidence, applicable law, and the facts matter. Consult an intellectual-property lawyer before relying on it in a dispute.

See [docs/ROADMAP.md](docs/ROADMAP.md) for upcoming renderer and editor work.
