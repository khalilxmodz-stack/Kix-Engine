# Kix Engine

Kix Engine is an open-source 3D game-engine project built with **C++17**. Its runtime is native, with an Android **OpenGL ES 3.0** renderer and a tiny scene language called **KixScript**.

> **Current status: 0.2.0 — first 3D renderer milestone.** The Android app creates an OpenGL ES 3.0 context and renders a rotating, colored 3D cube. This is an early renderer demo, not yet a full editor or production-ready engine.

## What is implemented

- C++17 core: Vector3, Quaternion, Matrix4, Transform, Node, and Scene.
- KixScript parser for scene names, cubes, position, rotation, scale, color, and spin.
- OpenGL ES 3.0 shaders, vertex/index buffers, depth testing, perspective projection, and cube drawing.
- Android NativeActivity window and EGL context lifecycle.
- Android APK build for ARM64 (arm64-v8a) and ARM32 (armeabi-v7a).
- Automated Linux and Windows builds with C++ tests.

## The easy language: KixScript

You do not need to write C++ to describe a basic scene. KixScript is intentionally much smaller than Python: no variables, classes, braces, semicolons, or complicated syntax. It is a scene-description language, not a general-purpose replacement for Python.

Create a file named main.kix:

```text
scene "My First World"

cube "Player"
position 0 0 0
rotation 20 35 0
scale 1 1 1
color 0.2 0.7 1.0
spin true
end
```

Available commands:

| Command | Meaning |
|---|---|
| scene "Name" | Start a scene |
| cube "Name" | Create a cube |
| position X Y Z | Move it |
| rotation X Y Z | Rotate in degrees |
| scale X Y Z | Change its size |
| color R G B | Set color values from 0 to 1 |
| spin true | Rotate the cube automatically |
| end | Finish the cube |
| # comment | Add a comment |

Multiple cubes can be described by adding more cube/end blocks. A malformed script reports its line number rather than silently accepting unknown commands.

## Build and run on Android

Requirements: Android SDK, Android NDK 27.2.12479018, CMake 3.22.1, JDK 17, and Gradle 8.9.

```sh
gradle --no-daemon :app:assembleDebug
```

APK output:

```text
app/build/outputs/apk/debug/app-debug.apk
```

Install on a connected device:

```sh
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

The app opens in landscape mode and displays the rotating cube. The sample scene is loaded from app/src/main/assets/main.kix.

## Build and test the desktop core

Requirements: CMake 3.16+ and a C++17 compiler.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/kix_basic_scene
```

The desktop example tests the KixScript scene parser and core scene creation. The GLES renderer is currently built for the Android NativeActivity target.

## GitHub Actions

Every push to main builds and tests Linux and Windows, then builds the Android debug APK for both ARM ABIs. The APK is published as a workflow artifact.

## Next milestones

1. Camera controls and input.
2. Mesh resources and loading external 3D models.
3. Textures, materials, and lighting.
4. Physics and collision.
5. Scene editor and visual inspector.
6. More advanced rendering and mobile profiling.

See docs/ROADMAP.md for the exact implementation status.
