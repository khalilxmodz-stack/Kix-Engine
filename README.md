# Kix Engine

**Project status: PAUSED.** Kix Engine is an educational, fully open-source project shared to help other developers study how a small 3D engine and mobile scene editor are built. Active development is currently stopped. This repository is provided as a learning resource and a starting point for your own experiments.

**Do whatever you want with the original Kix Engine code.** The project is released under **The Unlicense**: you may copy it, study it, modify it, fork it, publish it, redistribute it, include it in other projects, and use or sell derived work for personal, educational, or commercial purposes. You do not need to ask for permission or provide attribution for the portions covered by The Unlicense.

The project is a learning engine, not a finished commercial game engine. Some planned features are incomplete, and no ongoing maintenance, support, compatibility, or future updates are promised. It is provided without warranty. Check the included third-party notices for dependencies that retain their own licenses.

## 0.8.1 — Black-screen hotfix

- Fixed malformed escaped line endings in the GLSL skybox shaders that prevented OpenGL ES from compiling the skybox and stopped renderer startup.
- Skybox and shadow-map setup now fail independently: the editor can still render the scene when either optional pass is unavailable.
- Renderer startup now reports the final OpenGL ES error instead of failing silently.

## 0.8.0 — Lua Creator

- The active KixScript language has been replaced by Lua. New projects use `scene.lua` and `main.lua`.
- A one-time legacy importer reads existing 0.7 `.kix` scenes and saves them into Lua format. It is migration-only, not an active scene/script language.
- The Lua bridge exposes `Kix`, `Input`, `Keys` and `Joystick.left`.
- `update(dt)` runs once per frame while RUN is active. Lua scripts have a source-size limit and execution instruction budget; filesystem, process, package and debug libraries are not opened.
- A large left virtual joystick controls the selected object while RUN is active. One-finger dragging outside the joystick orbits the camera; two-finger pinch zooms.
- Toolbar buttons, primitive tiles, Inspector actions and in-game touch buttons have larger touch targets.
- Generated cubemap is now drawn as a skybox and also feeds environment reflections.
- Primitive meshes include UV coordinates. The PBR material shader can sample named PPM textures with mipmaps.
- Scene saves retain camera, stable object IDs and parent IDs, transforms, colors, material settings, textures, physics flags, key mapping and skybox state.
- Older 0.8.x `scene.lua` files without IDs remain compatible: IDs are assigned on load and persisted on the next save.

## Lua scene example

```lua
scene = {
    name = "My Game",
    skybox = true,
    camera = {
        position = {x = 0, y = 3, z = 9},
        target = {x = 0, y = 0, z = 0}
    },
    objects = {
        {
            type = "cube",
            name = "Player",
            position = {x = 0, y = 1, z = 0},
            scale = {x = 1.5, y = 1.5, z = 1.5},
            color = {x = 0.2, y = 0.6, z = 1.0},
            texture = "checker",
            roughness = 0.4,
            metallic = 0.1
        }
    }
}
```

## Lua gameplay example

```lua
local move_speed = 4.0
function update(dt)
    local stick = Joystick.left
    if stick.active then
        Kix.move_selected(stick.x * move_speed * dt, 0, stick.y * move_speed * dt)
    end
end
```

## Lua API

| API | Description |
|---|---|
| `function update(dt)` | Called once per RUN frame. |
| `Joystick.left.x/y` | Normalized joystick axis values, from -1 to 1. |
| `Joystick.left.active` | Whether the user is touching the virtual stick. |
| `Joystick.left.magnitude` | Current stick magnitude, from 0 to 1. |
| `Input.is_down("KEY_W")` | Test a physical or virtual key assignment. |
| `Keys.KEY_W` | Current mapped key state. |
| `Kix.move_selected(x,y,z)` | Move the selected object in camera-relative ground space. |
| `Kix.get_selected_position()` | Return selected object's x, y and z. |
| `Kix.set_selected_position(x,y,z)` | Set selected object's position. |
| `Kix.set_selected_texture("checker")` | Assign a loaded texture by name. |
| `Kix.log("message")` | Write a message to Android/native logs. |

The current bridge is intentionally small and controls the selected object. A full Entity/Component scripting API is planned for a later version.

## Scene model

`SceneDocument` is the single scene data model shared by the engine scene registry, Android editor, Lua loader, physics and renderer. `Scene` remains as a source-compatible type alias. Every object has a stable 32-bit `id` and an optional `parent` ID; missing IDs in older scene files are assigned automatically. Parent references, duplicate IDs and cycles are validated when loading.

The standalone `Node` helper remains available, but it is no longer a competing scene container used by `Engine`.

## Textures

The current importer supports **ASCII PPM (P3)** files up to 2048×2048 pixels. Texture assets are added under `app/src/main/assets/textures/`, loaded by name at renderer startup and assigned through the Inspector texture button or Lua. Included samples are `checker` and `stone`.

PNG/JPEG loading, Android's file/document picker, binary PPM and texture preview are future work.

## Wicked Engine study

Kix borrows broad architectural ideas rather than source code: keep scripting and graphics separate, expose engine functions to Lua instead of putting renderer logic in scripts, and treat materials/environment maps as first-class render resources. Kix remains a small custom GLES3 engine and does not copy Wicked Engine's renderer or desktop platform implementation.

## Rendering

- OpenGL ES 3.0.
- GGX microfacet lighting and Schlick Fresnel.
- One directional 1024×1024 depth shadow map with 3×3 PCF.
- Procedural cubemap skybox and roughness-based environment reflections.
- UV-mapped cube, sphere, plane and cylinder meshes.
- Per-object PPM albedo texture sampling.

The skybox and reflections currently use the same generated cubemap; they are not imported HDRI, SSR or ray tracing. Object picking is still approximate center-radius selection. This release does not yet include glTF/OBJ import, a complete rigid-body engine, vehicle physics, audio, networking or a full export pipeline.

## Build

Requirements: Android SDK Platform 35, NDK 27.2.12479018, CMake 3.22.1, JDK 17 and Gradle 8.9.

```sh
gradle --no-daemon :app:assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

CMake downloads the official Lua 5.5.1 source archive and checks its SHA-256 before building it as a static library. CI build/test success does not replace visual, touch and GPU verification on a physical phone.

## Project layout

```text
include/kix/       Engine public headers and scene document
src/kix/           Core, physics, Lua runtime, meshes and renderer
src/platform/      Android NativeActivity integration
app/               Android app, Lua scenes/scripts and texture assets
tests/             Core, physics, Lua and migration tests
docs/              Development roadmap
examples/          Lua quick-start
```

## License

The original Kix Engine code in this repository is released under **The Unlicense**. It is fully open source and dedicated to the public domain to the extent permitted by law. You may use, copy, modify, merge, publish, distribute, sublicense, and sell it for any purpose, including commercial use, without asking for permission or providing attribution.

- Main project license: [The Unlicense](LICENSE)
- Third-party notices: [THIRD_PARTY_NOTICES.txt](app/src/main/assets/THIRD_PARTY_NOTICES.txt)

**Third-party components keep their own licenses.** In particular, the build downloads and embeds Lua 5.5.1, which is licensed separately under the MIT License. Its required copyright and permission notice is included in the Android app assets and linked above.

The project is provided "AS IS", without warranty. Development is paused, and no maintenance or support is promised.
