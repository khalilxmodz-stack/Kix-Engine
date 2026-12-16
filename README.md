# Kix Engine

Kix Engine is a **source-available, proprietary 3D engine** written in C++17. It targets Android with OpenGL ES 3.0 and uses a small scene language named KixScript. The repository is public for project visibility, but it is **not an open-source project under an OSI-approved license**.

> **Current status: 0.4.0 — mobile Inspector, independent axis editing, material controls, GGX lighting, and procedural environment reflections.** This remains an actively developed engine, not a finished production-ready editor.

## 0.4 highlights

### Scene Inspector

The Android landscape editor now includes a real-time Inspector for the selected object:

- Position: X-/X+/Y-/Y+/Z-/Z+ controls.
- Rotation: independent X/Y/Z controls in degrees.
- Scale: independent X/Y/Z controls.
- Material: roughness and metallic controls.
- Base color: independent red, green, and blue adjustments.
- Current values are displayed in the Inspector while editing.

The Move tool also has X, Y, and Z axis selection. With Move enabled, dragging in the viewport changes only the active axis. This is useful for precise placement on a phone.

### Rendering and material model

- C++17 scene core, Camera3D, transforms, and procedural Cube/Sphere/Plane/Cylinder meshes.
- OpenGL ES 3.0 indexed mesh rendering and per-vertex normals.
- GGX microfacet specular response, Schlick Fresnel, and roughness/metallic controls.
- Directional key light, hemisphere-style ambient contribution, tone mapping, and gamma correction.
- Procedural sky/ground environment reflection approximation that responds to view direction, Fresnel, metallic, and roughness.
- Depth testing and perspective camera projection.

**Rendering limitation:** the current environment reflection is generated analytically in the shader. It is not yet a captured cubemap, screen-space reflection (SSR), ray tracing, or full image-based lighting (IBL). Shadow maps and texture-based materials are also future work.

## Mobile editor controls

The toolbar actions are:

| Button | Action |
|---|---|
| CUBE / SPHERE / PLANE / CYL | Add a primitive and select it |
| NEXT | Select the next object |
| MOVE | Enable/disable axis-constrained dragging |
| EDIT | Show/hide the Inspector |
| SAVE | Save the scene to app-private `main.kix` |

When the Inspector is open, use the X/Y/Z selector at its top-right to choose the active move axis. Use the property buttons to change exact values in small steps. In the viewport, one-finger drag orbits the camera (unless Move is active); two-finger pinch zooms.

Scenes are loaded from app-private `main.kix` at startup and saved when SAVE is pressed, when the app pauses, and when it exits.

## KixScript

KixScript is intentionally smaller than Python. It is a readable scene-description language, not a general-purpose programming language.

```text
scene "Reflection Test"
camera_position 0 3 9
camera_target 0 0 0

plane "Floor"
position 0 -1.3 0
scale 5 1 5
color 0.20 0.24 0.32
material 0.82 0.0
end

sphere "Metal Ball"
position 0 0 0
color 0.78 0.82 0.90
material 0.12 0.92
end

cube "Animated Cube"
position 2 0 0
color 0.2 0.65 1.0
material 0.32 0.12
move 0 0.25 0
rotate_speed 0 35 0
end
```

Supported object commands:

| Command | Meaning |
|---|---|
| `scene "Name"` | Start a scene |
| `camera_position X Y Z` | Set camera position |
| `camera_target X Y Z` | Set camera target |
| `cube/sphere/plane/cylinder "Name"` | Create a primitive |
| `position X Y Z` | Set object position |
| `rotation X Y Z` | Set rotation in degrees |
| `scale X Y Z` | Set object scale |
| `color R G B` | Set base color, 0..1 |
| `material ROUGHNESS METALLIC` | Set material, each 0..1 |
| `move X Y Z` | Continuous movement in units/second |
| `rotate_speed X Y Z` | Continuous rotation in degrees/second |
| `spin true/false` | Legacy automatic Y spin |
| `end` | Finish the current object |
| `# comment` | Add a comment |

## Build on Android

Requirements: Android SDK, NDK 27.2.12479018, CMake 3.22.1, JDK 17, and Gradle 8.9.

```sh
gradle --no-daemon :app:assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

The APK is generated at `app/build/outputs/apk/debug/app-debug.apk` for ARM64 (`arm64-v8a`) and ARM32 (`armeabi-v7a`).

## Build and test the portable core

Requirements: CMake 3.16+ and a C++17 compiler.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/kix_basic_scene
```

GitHub Actions builds and tests Linux and Windows, and builds the Android debug APK for both ARM ABIs.

## License and permissions

Kix Engine is distributed under the custom **Kix Proprietary License (All Rights Reserved)** in [LICENSE](LICENSE), not MIT, Apache-2.0, or another open-source license.

The license does not grant permission to adapt, modify, redistribute, re-host, sublicense, or commercially exploit the source outside rights that may be granted directly by the hosting platform or required by applicable law. Written permission from the copyright holder is required for additional uses.

**Important GitHub limitation:** because this repository is currently public, GitHub's Terms of Service grant GitHub users certain rights to view and fork public repositories through GitHub. A custom LICENSE cannot cancel that platform grant. If the goal is to prevent future public forks and access, change the repository visibility to **Private** in GitHub Settings. Existing forks and copies already made by other users may remain. See [GitHub Terms of Service, Section 5](https://docs.github.com/en/site-policy/github-terms/github-terms-of-service#5-license-grant-to-other-users) and [GitHub's licensing documentation](https://docs.github.com/en/repositories/managing-your-repositorys-settings-and-features/customizing-your-repository/licensing-a-repository).

The license is a project notice/template, not a guarantee that every dispute can be won. Enforceability and available remedies depend on ownership, evidence, the facts, and applicable law. Have a qualified intellectual-property lawyer review it before relying on it or pursuing a claim.

See [docs/ROADMAP.md](docs/ROADMAP.md) for planned features.
