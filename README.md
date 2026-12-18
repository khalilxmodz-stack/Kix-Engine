# Kix Engine — Single-Game Runtime

Kix Engine is being developed for one Android open-world action/driving game. It is not intended to become a general-purpose editor. Its engineering goal is physically grounded real-time simulation and a high-quality renderer suitable for mobile hardware.

## Current runtime foundation

- C++17, OpenGL ES 3.0, Android ARM32/ARM64.
- Lua gameplay scripts.
- OBJ plus glTF 2.0 / GLB mesh import, including node hierarchies, skin weights, inverse-bind matrices and skeletal animation clips.
- PNG and JPEG texture decoding.
- PBR GGX lighting, shadow mapping, studio image-based lighting and a dynamic 96×96 vehicle reflection probe captured one cube face per frame.
- Three-dimensional collision shapes: oriented boxes, spheres, capsules, planes and static concave triangle meshes cooked into BVHs.
- GPU skeletal animation with four joint influences per vertex, inverse-bind matrices, hierarchical transforms and LINEAR/STEP/CUBICSPLINE animation sampling.
- Conservative continuous collision detection for fast dynamic bodies and vehicle chassis against static shapes and city mesh triangles.
- Oriented-box collision using the 15-axis separating-axis test (SAT).
- Sphere/box and capsule/box/sphere narrow-phase contact routines.
- Sweep-and-prune broadphase to reduce candidate collision pairs.
- Fixed substeps, restitution, friction impulses, mass weighting and angular impulses that can create spin during off-centre impacts.
- Capsule character controller with stair stepping, slope limits and ground snapping.
- Four-wheel vehicle dynamics with suspension springs/dampers, anti-roll transfer, steering, tire friction limits, throttle and braking.

## Physics design notes

The custom solver is an in-development real-time game simulation, not a validated engineering or crash-analysis solver. Static concave triangle meshes use BVH-accelerated narrow phase. CCD uses conservative swept bounding spheres for boxes/capsules and exact analytic sweeps for spheres, so it can be conservative around small gaps. Full contact manifolds, exact swept OBB/capsule casts, robust stacked-body stability, tire relaxation, wheel spin inertia, deformable chassis, soft bodies and fluid simulation remain future work.

Vehicle suspension now casts a separate ray from each wheel against static scene geometry, including BVH-accelerated triangle meshes. Spring/damper forces and tire friction are computed from each wheel's hit point and surface normal. The flat ground height remains a fallback for simple test scenes.

## Rendering notes

Current reflections use a generated studio cubemap for image-based lighting plus a dynamic 96×96 vehicle cubemap probe updated one face per frame. Screen-space reflections, probe grids, physically based exposure and temporal denoising are not yet implemented.

## Animation notes

OBJ/glTF static geometry and glTF skinning/animation clips are supported. The city, BMW and NPC models live in `bomb/`; the import workflow moves them out of the original ZIP while preserving every buffer, texture and original license file. Their assets are packaged into the Android APK and copied beside the models at first launch.

## Model and scene data

Model assets belong under the Android app's external files models directory. Scene Lua can set model = "models/vehicle.glb" and physics body properties:

~~~lua
body = {
  type = "dynamic",
  shape = "box", -- box, sphere, capsule, plane
  radius = 0.5,
  height = 1.8,
  mass = 1200,
  friction = 0.8,
  restitution = 0.08,
  linear_damping = 0.12,
  angular_damping = 0.08,
  angular_velocity = {x=0, y=0, z=0},
  gravity_scale = 1.0,
  use_gravity = true
}
~~~

C++ provides PhysicsWorld, CharacterController and VehicleDynamics APIs in the physics module.

## Build and test

~~~sh
gradle --no-daemon :app:assembleDebug
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
~~~

CI success is necessary but does not replace physical-device testing across the supported Android GPU and CPU families. The original Kix Engine code is released under The Unlicense; third-party components retain their own licenses.


## Android vehicle test runtime

The default Android scene loads the textured `bomb/ccity_building_set_1/scene.gltf` city as one static concave triangle-mesh collider, together with the procedural off-road truck. The city GLTF, `scene.bin`, and its textures are copied from the bundled model pack during the APK build. The old procedural city scene and its synthetic audio module have been removed. The app starts directly in the city driving view with left/right steering arrow buttons and separate ACCEL/BRAKE touch buttons. The controls support simultaneous multi-touch and use hold-to-accelerate/brake/steer; releasing a button immediately releases its input. No gameplay key-map system is used. The vehicle dynamics owns chassis integration while PhysicsWorld resolves contacts with city surfaces and other rigid bodies.

The NPC uses a dynamic capsule collider and continuous collision detection. Impact strength and direction scale the stumble or knockdown angular impulse and recovery delay; after the impact hold interval, a damped upright recovery torque is applied. This is a whole-character physics knockdown, not an articulated per-joint ragdoll solver.


## Dynamic vehicle reflections

When a scene contains a vehicle-enabled object, the GLES renderer captures a low-resolution cubemap around the vehicle from the surrounding static scene. It updates one of the six cubemap faces per rendered frame, regenerates the mip chain after a full capture, excludes the vehicle itself from the capture, and uses the resulting probe for that vehicle's roughness-based PBR reflections. The capture is deliberately spread across frames to control mobile GPU cost.

This is a dynamic local reflection probe, not screen-space reflections (SSR), ray tracing or a full reflection-probe grid. The probe currently captures the world around the player vehicle; arbitrary moving reflective objects and probe blending are future work.
