# Kix Engine

Kix Engine is an open-source native 3D engine written in **C++17**. It currently uses **OpenGL ES 3.0** on Android and a deliberately simple scene language named **KixScript**.

> **Current status: 0.3.0 — primitive meshes, a movable camera, materials, animation commands, and a basic touch scene editor.** This is an early engine/editor milestone, not a finished general-purpose engine.

## What is implemented

- Portable C++17 core with Vector3, Quaternion, Matrix4, Transform, Node, Scene, and Camera3D.
- Procedural **Cube, Sphere, Plane, and Cylinder** meshes with indexed triangles and normals.
- Mesh vertex/index data and basic Material properties: base color, roughness, and metallic.
- OpenGL ES 3.0 shader, GPU mesh buffers, depth testing, camera projection, normal-based directional lighting, and basic material shading.
- KixScript support for object shapes, transforms, materials, camera position/target, movement, and rotation over time.
- Android NativeActivity editor toolbar to add shapes, cycle the selected object, switch to move mode, and save.
- Touch camera controls: drag to orbit, pinch to zoom; in Move mode drag the selected object on the X/Y plane.
- Scene files are saved as `main.kix` in the app-private directory and loaded on the next launch.
- Android APK build for ARM64 (`arm64-v8a`) and ARM32 (`armeabi-v7a`), plus Linux and Windows core builds/tests.

## KixScript — a very small scene language

KixScript is intentionally smaller than Python. It is a beginner-friendly way to describe a 3D scene, not a full general-purpose programming language.

```text
scene "My First World"
camera_position 0 3 9
camera_target 0 0 0

plane "Ground"
position 0 -1 0
scale 5 1 5
color 0.25 0.45 0.30
material 0.9 0.0
end

sphere "Moving Ball"
position 0 0 0
scale 1 1 1
color 0.2 0.7 1.0
material 0.25 0.2
move 0 0.5 0
rotate_speed 0 90 0
end

cylinder "Pillar"
position 2 0 0
color 1 0.5 0.2
end
```

### Supported commands

| Command | Meaning |
|---|---|
| `scene "Name"` | Start a scene |
| `camera_position X Y Z` | Set camera position |
| `camera_target X Y Z` | Set the camera look-at target |
| `cube "Name"` | Create a cube |
| `sphere "Name"` | Create a sphere |
| `plane "Name"` | Create a plane |
| `cylinder "Name"` | Create a cylinder |
| `position X Y Z` | Set object position |
| `rotation X Y Z` | Set initial rotation in degrees |
| `scale X Y Z` | Set object scale |
| `color R G B` | Set base color; values are 0..1 |
| `material ROUGHNESS METALLIC` | Set basic material values; both are 0..1 |
| `move X Y Z` | Move continuously in units per second |
| `rotate_speed X Y Z` | Rotate continuously in degrees per second |
| `spin true/false` | Legacy cube spin command |
| `end` | Finish the current object |
| `# comment` | Add a comment |

All four primitive shapes support transforms, color, material, and animation commands. A malformed script reports its line number and does not replace the previous parsed scene.

## Mobile editor controls

The editor is designed for landscape phones. The toolbar actions are:

- **CUBE / SPHERE / PLANE / CYL** — create a new primitive.
- **NEXT** — select the next object in the scene.
- **MOVE** — toggle object movement mode. Drag in the viewport to move the selected object on X/Y.
- **SAVE** — write the current scene to app-private `main.kix`.

In normal mode, one-finger drag orbits the camera and two-finger pinch zooms. The saved scene loads automatically at the next start. The current editor uses a simple selection cycle; tap-to-pick, undo/redo, and a numeric inspector are not implemented yet.

## Build and run on Android

Requirements: Android SDK, Android NDK 27.2.12479018, CMake 3.22.1, JDK 17, and Gradle 8.9.

```sh
gradle --no-daemon :app:assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

APK output: `app/build/outputs/apk/debug/app-debug.apk`.

## Build and test the desktop core

Requirements: CMake 3.16+ and a C++17 compiler.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/kix_basic_scene
```

Desktop tests cover camera math, primitive mesh generation, KixScript parsing/serialization, and the existing scene graph. The GLES renderer and touch editor are built as part of the Android target.

## GitHub Actions

Every push to `main` builds and tests Linux and Windows, then builds the Android debug APK with both ARM ABIs. The APK is published as a workflow artifact.

See [docs/ROADMAP.md](docs/ROADMAP.md) for remaining work. Texture loading, external models, object picking, undo/redo, shadows, and a complete physically based renderer are future milestones.
