# Asset Import and Runtime Data

Kix uses stable scene object IDs and a model property in Lua scene data.

## Supported model inputs

- .obj: positions, UVs, normals, polygon triangulation, negative indices, object/group boundaries and basic .mtl materials (Kd, Ns, map_Kd).
- .gltf / .glb: glTF 2.x triangle primitives, node hierarchy, positions/normals/UV0, metallic/roughness and base-colour factors, plus external/data-URI/buffer-view base-colour images. Skinned primitives also import JOINTS_0/WEIGHTS_0, skin joint nodes, inverse-bind matrices and animation tracks.
- .png / .jpg / .jpeg: decoded to RGBA for GLES texture upload.

GPU skeletal skinning is supported for up to 256 joints per skin, with four vertex influences (JOINTS_0/WEIGHTS_0). The runtime evaluates node hierarchies and LINEAR, STEP and CUBICSPLINE translation/rotation/scale tracks; rotation LINEAR tracks use quaternion SLERP. The first animation clip loops automatically. Morph-target animation, JOINTS_1/WEIGHTS_1, Draco/Meshopt compression, multiple UV sets, normal/occlusion/emissive maps and alpha blend modes are not implemented. The color pass is GPU-skinned; shadow/reflection capture passes still use the unskinned mesh pose in this iteration.

## Bundled car, city and NPC

The root `kixEngine.zip` contains three models used in the default Android driving scene: `2023_bmw_m3_touring`, `ccity_building_set_1`, and `game_npc_character`. Gradle unpacks their complete folders (glTF, `.bin`, images and original `license.txt`) into generated APK assets. On first launch the NativeActivity copies these files to `<externalDataPath>/models/kixEngine/` using a generated asset manifest, so external glTF texture and buffer URIs resolve normally. Do not remove the license files or rename their relative texture paths.

## Android model location

The NativeActivity checks:

<externalDataPath>/models/

A scene value of model = "models/vehicle.glb" resolves from <externalDataPath>/models/vehicle.glb. Other relative model values resolve under <externalDataPath>/models/ as well.

For OBJ, keep the MTL and texture files alongside the OBJ with their relative names. For glTF, keep external .bin and image references at the same relative folder paths.

The built-in driving scene uses the bundled paths automatically. Custom models can still be placed in the app-specific external files directory using a file manager or ADB; there is no in-app SAF picker yet.

## Import API

~~~cpp
kix::ImportedModel model;
std::string error;
if (!kix::ModelImporter::load("vehicle.glb", model, &error)) {
    // log error
}
renderer.loadModel("models/vehicle.glb", model, &error);
~~~

Set the matching SceneObjectSpec::modelPath or Lua model property to the same renderer key.

## Physics data in Lua

~~~lua
body = {
    type = "dynamic", -- static, dynamic or kinematic
    mass = 1200,
    friction = 0.8,
    restitution = 0.08,
    linear_damping = 0.12,
    gravity_scale = 1.0,
    use_gravity = true
}
collision = true
~~~

Mass is clamped to a positive range; friction, restitution, damping and gravity scale are bounded during scene loading.

## Skeletal animation authoring

Use glTF 2.0 or GLB with a `skin`, `inverseBindMatrices`, `JOINTS_0` and `WEIGHTS_0` on each skinned primitive, and animation channels targeting node translation, rotation or scale. Four influences are normalized at import. Joint indices are checked against the skin. Skin palettes are uploaded as a small RGBA32F texture, avoiding GLES uniform-array limits and supporting ARM32/ARM64 OpenGL ES 3.0 devices. The renderer automatically loops animation clip 0 using elapsed runtime time.

## Static concave collision import

For a city or building model, set its Lua body to `type = "static"`, `shape = "triangle_mesh"`, and `collision = true`. Android builds a triangle BVH from the imported, non-skinned primitive geometry at model-load time. Keep triangle counts within the mobile cooking limits documented in [PHYSICS.md](PHYSICS.md).
