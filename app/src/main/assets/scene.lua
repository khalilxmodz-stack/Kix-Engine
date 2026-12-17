-- Kix single-game vehicle physics test scene.
scene = {
  name = "Kix Vehicle Test",
  skybox = true,
  camera = {
    position = {x=0, y=2.7, z=8.5},
    target = {x=0, y=-0.05, z=0}
  },
  objects = {
    {
      type="cube", name="Player Vehicle",
      position={x=0, y=-0.15, z=0},
      rotation={x=0, y=0, z=0},
      scale={x=0.9, y=0.35, z=1.8},
      color={x=0.13, y=0.38, z=0.88},
      roughness=0.24, metallic=0.72,
      collision=true, vehicle=true,
      body={
        type="dynamic", shape="box", mass=1250,
        friction=0.85, restitution=0.08,
        linear_damping=0.03, angular_damping=0.08,
        use_gravity=true
      }
    },
    {
      type="cube", name="Impact Test Barrier",
      position={x=0, y=-0.15, z=-9},
      scale={x=5.0, y=1.4, z=0.25},
      color={x=0.72, y=0.19, z=0.12},
      roughness=0.72, metallic=0.02,
      collision=true,
      body={type="static", shape="box", mass=1, use_gravity=false}
    }
  }
}
