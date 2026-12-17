# Physics Runtime

## Collision shapes

Each scene object has a rigid-body description. Supported collision shapes are Box, Sphere, Capsule and Plane. Boxes are oriented using the object's Euler rotation; their narrow phase uses the 15 possible separating axes. Broadphase bounds are world-space AABBs, but narrow-phase box contacts are oriented.

Sphere-box and capsule-box contacts use local-space closest-point routines. Capsule-capsule uses segment-segment closest points. Planes may be rotated and use their transformed local up vector.

The broadphase sorts collider bounds by minimum X and only visits pairs whose X ranges overlap. A Y/Z bounds check rejects distant pairs before narrow phase.

## Rigid-body response

Dynamic bodies have mass, linear/angular damping, gravity scale, friction and restitution. A contact impulse is applied at an approximate contact point; the solver includes inverse mass and a diagonal box inertia approximation to produce angular response during off-centre impacts.

This is a game-runtime solver under active development. It does not yet provide a full manifold solver, robust stacking, continuous collision detection for every shape, deformable bodies or triangle mesh collision.

## Character movement

The character controller uses a capsule-shaped collision approximation, substepped movement, wall sliding, a step-height attempt, walkable-plane slope limit and ground snap. Arbitrary triangle mesh sweeps and moving-platform support remain future work.

## Vehicle dynamics

VehicleDynamics models four wheels, suspension compression, spring/damper force, anti-roll load transfer, front steering, rear drive force, friction-limited lateral force, throttle, brake and handbrake. The current wheel-ground query uses the configured ground height; collision with non-flat terrain still needs raycasts or shape casts.

## Data in Lua

~~~lua
body = {
  type = "dynamic",
  shape = "box", -- box, sphere, capsule or plane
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


## Android runtime wiring

A scene object with vehicle = true is driven by the native VehicleDynamics step while the application RUN simulation is active. The engine does not also integrate that chassis as an ordinary free rigid body; the general physics world still includes it in collision broadphase/contact response. The single-game runtime forwards the virtual joystick and mapped keyboard values to throttle, steering, brake and handbrake.


## Dynamic reflection probe

The renderer creates one local cubemap around the first object marked vehicle = true. It captures one cube face per frame at 96×96, excludes the vehicle from the capture to prevent self-reflection, uses the existing PBR pipeline to render surrounding scene geometry into the probe, and samples the mipmapped cubemap for the vehicle material. The capture is incremental and refreshed over six frames.

This is not SSR. Screen-space ray marching, temporal filtering, probe grids and support for multiple moving probes are not yet implemented.
