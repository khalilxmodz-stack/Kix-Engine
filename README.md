# Kix Engine — Single-Game Runtime

Kix Engine is now being developed for **one specific Android open-world action/driving game** inspired by the scale and feel of Payback 2 and Payback 3. It is not intended to become a general-purpose game-making editor or a competitor to Godot or Unity.

The technical priorities are deliberately narrow:

1. Responsive vehicle and character movement.
2. Convincing rigid-body contacts, friction, suspension and collision.
3. High-quality PBR materials, lighting, shadows and reflections.
4. Large but carefully streamed environments that fit mobile hardware.
5. A stable Android runtime for ARM32 and ARM64.

The old scene editor remains as a development/debugging surface while the game runtime is built. Generic authoring features are no longer the product goal.

## Current foundation — 0.9.0

- C++17 runtime and OpenGL ES 3.0 renderer.
- Android NativeActivity build for armeabi-v7a and arm64-v8a.
- Lua 5.5 gameplay scripting with bounded source size and instruction budgets.
- OBJ mesh import, including triangulated faces, normals, UVs and basic MTL diffuse materials.
- glTF 2.0 / GLB static triangle mesh import, node transforms, PBR base colour/metallic/roughness and external or embedded image data.
- PNG and JPEG image decoding for imported base-colour textures.
- Renderer upload and draw path for imported meshes, materials and textures.
- Rigid-body properties: static, dynamic and kinematic body types, mass, friction, restitution, damping and gravity scale.
- Fixed 60 Hz substeps, AABB contact resolution, inverse-mass separation and normal/friction impulses.
- A capsule-sized character controller with gravity, jumping, horizontal movement, wall blocking and a basic step attempt.
- PBR/GGX shading, shadow mapping and a higher-detail studio image-based lighting cubemap with softbox highlights.
- Scene saves retain model paths and rigid-body settings.

## Importing a model on Android

Place model files inside the app-specific external files directory:

Android/data/com.kix.engine/files/models/

For OBJ, copy the .obj, its .mtl file and referenced image files together. For glTF, copy the .gltf plus its referenced .bin and image files, or use a self-contained .glb.

A scene object may refer to a model like this:

~~~lua
{
    type = "cube",
    name = "Player Vehicle",
    model = "models/player_car.glb",
    position = {x = 0, y = 1, z = 0},
    scale = {x = 1, y = 1, z = 1},
    body = {
        type = "dynamic",
        mass = 1200,
        friction = 0.8,
        restitution = 0.08,
        linear_damping = 0.12,
        gravity_scale = 1.0,
        use_gravity = true
    },
    collision = true
}
~~~

The Android runtime resolves relative model paths from the app-specific external files directory and uploads the imported geometry and textures after the GLES context is created. There is not yet an in-app document picker; edit the scene reference and copy files into the folder.

## C++ runtime APIs

ModelImporter::load(path, model, &error) loads .obj, .gltf or .glb assets into ImportedModel. GLES3Renderer::loadModel(key, model, &error) uploads the imported model. A SceneObjectSpec::modelPath matching that key selects it during rendering.

PhysicsWorld::step(scene, velocities, dt, groundY) advances rigid bodies. CharacterController can move a selected scene object by stable object ID and exposes jump(), grounded() and velocity().

## What this is not yet

This is a foundation, not a completed Payback-like game and not yet a production physics engine.

- OBJ/glTF support currently imports static triangle geometry. Skeletal animation, skinning, morph targets, mesh compression and glTF animation clips are not implemented.
- PNG/JPEG are decoded for albedo textures. Normal, metallic-roughness, emissive and occlusion texture maps are not yet wired into the material pipeline.
- The current rigid-body narrow phase uses AABB contacts and pairwise checks. It is suitable for early gameplay prototypes, not hundreds of moving bodies.
- The character controller is a lightweight capsule-sized collision approximation; it is not a full character motor with robust slope, stair and moving-platform handling.
- Reflections currently use image-based lighting from a generated studio environment. They are stronger and more detailed than the old single-light cubemap, but are not screen-space reflections, real-time scene probes or ray tracing.
- Vehicle suspension, tire friction, drivetrain, damage, traffic AI, pedestrian AI, navigation, audio, mission systems and world streaming remain future work.
- CI success does not replace testing on the target Android phones and GPUs.

## Build and test

Requirements: Android SDK Platform 35, NDK 27.2.12479018, CMake 3.22.1, JDK 17 and Gradle 8.9.

~~~sh
gradle --no-daemon :app:assembleDebug

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
~~~

CMake downloads official Lua 5.5.1 sources and verifies the SHA-256 digest. cgltf 1.15 and stb_image are vendored under third_party/; their license notices remain with their upstream headers and in THIRD_PARTY_NOTICES.txt.

## Project license

The original Kix Engine code is released under The Unlicense. Third-party components retain their own licenses. The project is provided "AS IS", without warranty.
