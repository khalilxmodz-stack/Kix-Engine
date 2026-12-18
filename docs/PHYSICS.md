# Physics Runtime

## Collision shapes

Each scene object has a rigid-body description. Supported collision shapes are Box, Sphere, Capsule, Plane and static TriangleMesh. Boxes are oriented using the object's Euler rotation; their narrow phase uses the 15 possible separating axes. Broadphase bounds are world-space AABBs, but narrow-phase box contacts are oriented.

Sphere-box and capsule-box contacts use local-space closest-point routines. Capsule-capsule uses segment-segment closest points. Planes may be rotated and use their transformed local up vector.

The broadphase sorts collider bounds by minimum X and only visits pairs whose X ranges overlap. A Y/Z bounds check rejects distant pairs before narrow phase. Static concave model colliders are cooked into a triangle BVH; its nodes are queried in mesh-local space before triangles are transformed into world space. Box/triangle contacts use SAT, while sphere and capsule contacts use closest-point/segment-to-triangle tests.

## Rigid-body response

Dynamic bodies have mass, linear/angular damping, gravity scale, friction and restitution. A contact impulse is applied at an approximate contact point; the solver includes inverse mass and a diagonal box inertia approximation to produce angular response during off-centre impacts.

This is a game-runtime solver under active development. It does not yet provide a full manifold solver, validated structural/crash analysis, robust stacking, deformable bodies or dynamic concave meshes.

## Character movement

The character controller uses a capsule-shaped collision approximation, substepped movement, wall sliding, a step-height attempt, walkable-plane slope limit and ground snap. Triangle BVH surfaces can provide collision and floor support, but the controller still does not perform an exact swept-capsule-vs-triangle time-of-impact query; moving-platform support remains future work.

## Vehicle dynamics

VehicleDynamics models four wheels with independent raycasts against static planes, boxes and BVH-accelerated triangle meshes. Each wheel samples its contact point/normal and applies suspension spring/damper force, anti-roll load transfer, front steering, rear drive and a combined friction-circle limit. Engine torque fades into the configured top speed; steering lock progressively reduces as speed rises. Rolling resistance, aerodynamic drag and speed-dependent downforce improve high-speed stability. The chassis enters the same conservative swept-collision stage as other dynamic bodies. A ground-height plane is retained only as a fallback when no mesh/box surface is hit.

## Data in Lua

~~~lua
body = {
  type = "dynamic",
  shape = "box", -- box, sphere, capsule, plane or triangle_mesh
  radius = 0.5,
  height = 1.8,
  mass = 1200,
  friction = 0.8,
  restitution = 0.08,
  linear_damping = 0.12,
  angular_damping = 0.08,
  angular_velocity = {x=0, y=0, z=0},
  gravity_scale = 1.0,
  use_gravity = true,
  continuous_collision = true,
  ccd_threshold = 0.20
}
~~~


## Android runtime wiring

A scene object with vehicle = true is driven by the native VehicleDynamics step while the application RUN simulation is active. The engine does not also integrate that chassis as an ordinary free rigid body; the general physics world still includes it in collision broadphase/contact response. The Android runtime forwards the left steering stick and the separate right-side GAS/BRAKE touch buttons. There is no key-map editor or key-mapping gameplay layer.


## Pedestrian collision response

The bundled pedestrian uses a dynamic capsule collider with continuous collision detection and angular impulses from off-centre car contacts. Impact magnitude and push direction determine the knockdown angular impulse and recovery delay; light glancing hits create a smaller stumble while high-speed hits cause a stronger fall. Afterwards a damped upright torque gradually recovers the whole character. This is a whole-body fall/recovery system. It is not a full articulated ragdoll with independent joint constraints or a dedicated hit-reaction animation clip.

## Dynamic reflection probe

The renderer creates one local cubemap around the first object marked vehicle = true. It captures one cube face per frame at 96×96, excludes the vehicle from the capture to prevent self-reflection, uses the existing PBR pipeline to render surrounding scene geometry into the probe, and samples the mipmapped cubemap for the vehicle material. The capture is incremental and refreshed over six frames.

This is not SSR. Screen-space ray marching, temporal filtering, probe grids and support for multiple moving probes are not yet implemented.

## Static city geometry and continuous collision detection

Use an imported static city/building model as a concave collider:

~~~lua
{
  model = "models/city_block.glb",
  collision = true,
  body = {
    type = "static",
    shape = "triangle_mesh"
  }
}
~~~

When Android loads that model, it combines its non-skinned triangle primitives and builds a BVH. The BVH is runtime-only and is rebuilt when the model is loaded; it is not copied into the saved Lua scene. Static concave meshes are supported; dynamic triangle meshes are rejected. For mobile memory, triangle collider cooking is currently limited to 1,000,000 vertices and 300,000 triangles per object.

Continuous collision detection is enabled by default for dynamic rigid bodies. Bodies are swept only when their frame displacement exceeds the larger of `ccd_threshold` and 30% of their conservative bounding radius. The sweep uses analytical sphere/box/plane tests and conservative advancement against triangle BVHs. Boxes and capsules use an enclosing sphere for the sweep, so CCD is conservative and can stop slightly early near tight gaps; the discrete narrow phase then supplies detailed contacts. This is intended to prevent fast projectiles and vehicle chassis from crossing thin static walls, not to claim a complete industrial-grade CCD solver.
