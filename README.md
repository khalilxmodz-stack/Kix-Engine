# Kix Engine

Kix Engine is a source-available, proprietary 3D engine written in C++17. It targets Android using OpenGL ES 3.0 and the beginner-friendly KixScript scene language.

> **Current version: 0.6.0 — world-space transform gizmos, directional shadow maps, environment cubemap reflections, full scene save/restore, gravity simulation, and immersive fullscreen.**

## 0.6 — Editor, rendering and runtime

- **True 3D transform handles:** select an object, enable MOVE, then drag the red X, green Y, or blue Z arrow. The object moves on that world axis. Inspector controls remain available for precise adjustments.
- **Clean flat world:** the old camera-following grid is removed. A large flat floor remains as the editor ground.
- **Shadow maps:** a directional 1024×1024 depth map with 3×3 PCF filtering creates shadows from objects onto the floor and other objects.
- **Cubemap reflections:** a generated six-face environment cubemap is mipmapped and sampled using material roughness/metallic values. This is a mobile-friendly reflection path instead of SSR.
- **Run / gravity:** RUN starts a fixed-substep gravity simulation (9.81 m/s²). Dynamic primitives fall and settle on the flat ground. STOP pauses the simulation.
- **Full scene persistence:** Save and pause/exit saving store the scene name, camera position/target, each object's type/name, transform, material values and animation settings in KixScript. Saving writes to a temporary file and renames it into place.
- **Bigger starter objects:** the initial cube, sphere and cylinder have been enlarged modestly.
- **Immersive fullscreen:** Android status/navigation bars are hidden using immersive-sticky mode and restored after window focus returns.

## Editor controls

Tap a shape or its Scene row to select it. Turn on MOVE, then drag one of the 3D axis arrows. Drag elsewhere in the viewport to orbit the camera; pinch to zoom. The left dock contains the primitive assets and hierarchy. The right Inspector adjusts position, rotation, scale, RGB, roughness and metallic. SAVE stores the scene. RUN / STOP toggles simulation.

## Rendering

- OpenGL ES 3.0 indexed mesh rendering and per-vertex normals.
- GGX microfacet BRDF, Schlick Fresnel, directional lighting, tone mapping and gamma correction.
- Directional depth shadow map: 1024×1024 with polygon offset and 3×3 percentage-closer filtering.
- Procedural environment cubemap with mipmaps and roughness-selected reflection levels.

The environment map is a generated sky/ground cubemap. It is **not** HDR image-based lighting, SSR or ray tracing. The current shadow system is one directional map, not cascaded shadow maps. Performance and visual quality depend on the phone's GPU.

## KixScript

KixScript is a compact scene-description language designed to be easier to read than a general-purpose programming language.

```text
scene "Creator Scene"
camera_position 0 4 12
camera_target 0 0 0

sphere "Metal Ball"
position 1 2 0
color 0.82 0.86 0.95
material 0.12 0.9
end
```

Supported commands include scene/camera declarations, cube, sphere, plane, cylinder, position, rotation, scale, color, material, move, rotate_speed, spin and end.

## Android build

Requirements: Android SDK, NDK 27.2.12479018, CMake 3.22.1, JDK 17 and Gradle 8.9.

```sh
gradle --no-daemon :app:assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

The APK contains native ARM64 and ARM32 libraries.

## Portable build and tests

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

GitHub Actions builds/tests Linux and Windows and packages the Android APK. A successful CI build is not a substitute for visual and performance testing on a physical phone.

## License

Kix Engine uses the custom Kix Proprietary License (All Rights Reserved), not an OSI-approved open-source license. Public GitHub repositories remain subject to GitHub's platform terms; change repository visibility to Private to prevent future public access and forks. Review LICENSE and obtain legal advice before relying on it.
