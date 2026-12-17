# Kix Single-Game Runtime Roadmap

The target is one mobile open-world driving/action game. Work is prioritized around physical behavior rather than generic editor features.

## Physics milestone
- [x] Sphere, capsule, oriented-box and plane collision shape definitions.
- [x] 15-axis SAT for oriented box vs oriented box.
- [x] Sphere/sphere, sphere/box, capsule/sphere and capsule/box narrow-phase contacts.
- [x] Sweep-and-prune broadphase.
- [x] Mass-weighted penetration correction and restitution/friction impulses.
- [x] Off-centre collision impulses can create angular velocity.
- [x] Fixed-step integration and angular damping.
- [x] Character capsule approximation, stair stepping, slope-angle limit and ground snapping.
- [x] Four-wheel suspension springs/dampers, anti-roll load transfer, steering, tire-force limits, throttle and brakes.
- [x] Android test-scene wiring: joystick/keyboard driving controls feed the native vehicle runtime.

## Next physics work
- [ ] Triangle mesh and convex-hull collision, with cooking/cache for static environment geometry.
- [ ] Continuous collision detection and robust time-of-impact handling for fast bodies.
- [ ] Contact manifolds with multiple points, warm starting and iterative solver passes.
- [ ] Full friction tensor, rolling resistance, angular constraints and stable stacking.
- [ ] Wheel raycasts against arbitrary scene geometry and heightfield terrain.
- [ ] Wheel rotational inertia, tire slip curves, combined slip, relaxation and load sensitivity.
- [ ] Engine torque curve, gearbox, differential, ABS and traction control.
- [ ] Character sweep tests, proper capsule-vs-triangle movement, stable slopes and step-down.
- [ ] Collision layers, triggers, raycasts, shape casts and debug visualizers.

## Rendering
- [ ] Screen-space reflections with depth/normal/material buffers and mobile quality tiers.
- [x] Dynamic 96×96 scene-captured vehicle cubemap probe, updated one face per frame.
- [ ] Probe grids, multi-probe blending and moving-object probe updates.
- [ ] HDR environment pipeline, exposure and tone mapping.
- [ ] Normal/roughness/metallic/emissive texture maps and normal mapping.
- [ ] GPU instancing, LODs and frustum/occlusion culling.

## Animation
- [ ] glTF skins, joints and inverse-bind matrices.
- [ ] Animation clips, keyframe interpolation and animation blending.
- [ ] GPU skinning, attachment sockets and ragdoll handoff.

## Game runtime
- [ ] World collision streaming, city blocks and terrain.
- [ ] Character/vehicle enter-exit system, traffic and pedestrian AI.
- [ ] Damage, missions, audio and save-game systems.
- [ ] Profiling on actual ARM32 and ARM64 devices and GPU vendors.

The current physics solver remains a custom real-time approximation and is not a validated engineering simulation. The vehicle suspension currently samples the configured ground plane; wheel collision against arbitrary world geometry is not finished.
