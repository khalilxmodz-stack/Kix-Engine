# Asset Import and Runtime Data

Kix uses stable scene object IDs and a model property in Lua scene data.

## Supported model inputs

- .obj: positions, UVs, normals, polygon triangulation, negative indices, object/group boundaries and basic .mtl materials (Kd, Ns, map_Kd).
- .gltf / .glb: glTF 2.x static triangle primitives, node world transforms, indices, vertex positions/normals/UV0, metallic/roughness and base-colour factors, plus external/data-URI/buffer-view base-colour images.
- .png / .jpg / .jpeg: decoded to RGBA for GLES texture upload.

Skinned meshes, morph targets, animation clips, Draco/Meshopt compression, multiple UV sets, normal/occlusion/emissive maps and alpha blend modes are not implemented in this milestone.

## Android model location

The NativeActivity checks:

<externalDataPath>/models/

A scene value of model = "models/vehicle.glb" resolves from <externalDataPath>/models/vehicle.glb. Other relative model values resolve under <externalDataPath>/models/ as well.

For OBJ, keep the MTL and texture files alongside the OBJ with their relative names. For glTF, keep external .bin and image references at the same relative folder paths.

There is no in-app SAF picker yet. Files must be placed in the app-specific external files directory using a file manager or ADB.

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
