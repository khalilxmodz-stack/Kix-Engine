# Kix Engine

**Kix Engine 0.7.1** is a mobile-first 3D scene editor and runtime built with **C++17** and **OpenGL ES 3.0**. The Android application uses NativeActivity and supports ARM64 and ARM32.

Kix uses a compact scene language called **KixScript**. It is designed for readable scene setup and a small, practical input-script subset rather than trying to reproduce all of Python.

## 0.7.1 startup stability patch

- Android fullscreen flags now use the NativeActivity window API instead of calling Java Activity/View methods directly from the native render thread.
- EGL configuration falls back to RGB565 when the preferred RGBA8 configuration is unavailable.
- EGL context/surface failures, renderer initialization, first-frame startup and native crash signals are logged with Kix-specific tags.
- The render loop is capped at 60 FPS on drivers that do not pace buffer swaps.
- Graphics are reinitialized after the app regains focus if the EGL context was lost.

## Editor

The landscape editor is arranged around three areas:

- **Assets and Scene** on the left: create cubes, spheres, planes and cylinders, and select objects from the scene list.
- **3D viewport** in the center: orbit the camera, pinch to zoom, select objects and use the world-space transform gizmo.
- **Inspector** on the right: adjust position, rotation, scale, roughness, metallic, RGB channels and collision state.

The top bar contains **KEY MAP**, **MOVE**, **SAVE** and **RUN/STOP**. There is no bottom editor dock.

### Transforming objects

Select an object and drag the red X, green Y or blue Z handle directly; the arrows work even when **MOVE** is not toggled. The MOVE button remains available for axis-guided free-space movement. The touch hit area extends beyond the thin rendered axis line to make selection easier. Inspector axis buttons remain available for precise adjustments.

Object picking currently uses a projected screen-space radius around each object's center. It is deliberately simple and is not yet ray/triangle mesh picking.

### Object size

The starter scene and newly created primitives use larger dimensions than earlier builds. Existing user scenes are upgraded once when first opened by 0.7. The upgrade scales non-plane objects by 1.35 and writes the new scene format marker so it is not repeated.

### Color

Open **COLOR PICKER** in the Inspector and choose one of eight color swatches. Use the RGB minus/plus controls for smaller channel adjustments. The picker currently provides preset colors and RGB stepping; it is not a free-form HSV or operating-system color dialog.

### Active Collision

**ACTIVE COLLISION: ON/OFF** controls whether an object participates in object-to-object contacts during RUN.

The current collision solver uses axis-aligned bounding boxes (AABB). Both objects in a pair must have Active Collision enabled. Contact resolution separates overlapping objects along the axis of minimum penetration and removes velocity along that axis. Planes are excluded from pairwise contacts.

This is a lightweight primitive collision system, not a full rigid-body physics engine: rotated mesh bounds are not computed, and there are no mass, friction, joints, continuous collision detection or general-purpose shape colliders. RUN also applies gravity to non-plane objects and resolves them against the editor floor.

### Fullscreen

The Android application uses a fullscreen launch theme, the window fullscreen flag and immersive-sticky system UI flags. The status bar is hidden from launch rather than relying only on a later focus callback. Android can temporarily reveal system bars after an edge gesture; the app reapplies immersive mode when it regains focus.

Actual behavior can still vary by Android version and device firmware.

## 16-button Key Map

Press **KEY MAP** in the top bar to edit the on-screen input layout.

1. Tap one of the 16 virtual buttons to select it.
2. Tap a letter in the A–Z assignment strip to assign that key to the selected button.
3. Drag a virtual button to move it anywhere in the viewport.
4. Leave Key Map mode, press **RUN**, then hold a virtual button to send its mapped key while it is pressed.

The 16 button positions and key assignments are stored in the scene. Physical keyboards are also supported for mapped letters and the built-in Space/Enter/arrow key names.

The default layout includes movement keys and action keys. Multiple buttons may be assigned to the same letter.

## KixScript

KixScript describes a scene, its camera, object transforms, materials, animation values, collision flags and the virtual-key layout.

### Scene example

```text
scene "My First Scene"
camera_position 0 4 10
camera_target 0 0 0

cube "Player"
position 0 1 0
scale 1.5 1.5 1.5
color 0.2 0.6 1.0
material 0.35 0.1
collision true
end
```

### Key Map input example

Use an `input_script` block at scene level:

```text
scene "Key Map Demo"

cube "Player"
position 0 1 0
end

input_script
jump_force = 0.25
if key.map(KEY_A):
    y -= jump_force
end_input_script
```

When the mapped A button (or physical A key) is held while the scene is running, the input script subtracts `jump_force` from the selected object's Y position each frame.

The current input-script subset supports:
- Scalar numeric assignments, for example `jump_force = 0.25`.
- `if key.map(KEY_NAME):` conditions.
- Indented `x`, `y` and `z` assignment, `+=` and `-=` operations on the selected object.
- Scalar variables on the right-hand side of those operations.

This is a deliberately small runtime language. It does not yet support functions, loops, classes, general expressions, multiple object references, or the full Python language. Script execution is tied to RUN and the currently selected object.

### Scene persistence

SAVE, Android pause and normal app exit write the scene as KixScript. The saved data includes:

- Scene name and camera position/target.
- Object type, name, position, rotation, scale and material.
- Movement/rotation settings and spin state.
- Active Collision flags.
- All 16 Key Map names and normalized viewport positions.
- The input-script source.

Writes use a temporary file followed by a rename to avoid replacing the previous scene with a partial write.

## Rendering

The renderer uses OpenGL ES 3.0 and includes:

- Indexed procedural cube, sphere, plane and cylinder meshes.
- Per-pixel GGX microfacet lighting and Schlick Fresnel.
- One directional 1024×1024 depth shadow map with 3×3 percentage-closer filtering.
- A generated six-face environment cubemap with mipmaps and roughness-based reflection sampling.
- A flat editor floor without the old visible grid.

The reflections are **cubemap environment reflections**, not screen-space reflections (SSR), HDR environment import, ray tracing or path tracing. The shadow system is one directional map, not cascaded shadow maps. The environment is generated by the engine and is not a user-imported HDRI.

## Build

### Android requirements

- Android SDK Platform 35
- Android NDK `27.2.12479018`
- CMake `3.22.1`
- JDK 17
- Gradle 8.9

Build and install a debug APK:

```sh
gradle --no-daemon :app:assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

The app packages native libraries for:
- `arm64-v8a`
- `armeabi-v7a`

### Desktop core and tests

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

GitHub Actions builds and tests the desktop core and packages Android builds. CI success verifies the build and automated tests only; it does not replace visual, touch, GPU or performance testing on a physical Android device.

## Project layout

```text
include/kix/       Public engine headers
src/kix/           Core, math, physics, scripting and rendering
src/platform/      Android NativeActivity integration
app/               Android Gradle application and starter scene
tests/             Core and runtime-system regression tests
docs/              Development roadmap
examples/          Desktop scene example
```

## Current boundaries

This release focuses on primitive-based scene creation and a small mobile runtime. Model import, texture authoring, undo/redo, advanced mesh selection, a general-purpose scripting language, full rigid-body dynamics, and additional rendering backends are not included in 0.7.0.

## License

Kix Engine uses the custom **Kix Proprietary License (All Rights Reserved)** in LICENSE. It is source-available, but it is **not** an OSI-approved open-source project. Public GitHub repository visibility and GitHub's platform terms are separate from the rights granted by the project license. Make the repository private if the source must not be publicly accessible.
