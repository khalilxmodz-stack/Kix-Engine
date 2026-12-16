-- Kix Engine 0.8 starter scene.
scene = {
  name = "Kix Creator World",
  skybox = true,
  camera = {
    position = {x=0, y=3.9, z=10},
    target = {x=0, y=0.35, z=0}
  },
  objects = {
    {
      type="cube", name="Blue Cube",
      position={x=-1.5, y=0.9, z=0},
      rotation={x=18, y=25, z=0},
      scale={x=1.55, y=1.55, z=1.55},
      color={x=0.22, y=0.62, z=0.96},
      roughness=0.32, metallic=0.08
    },
    {
      type="sphere", name="Reflection Sphere",
      position={x=1.1, y=0.95, z=0},
      scale={x=1.55, y=1.55, z=1.55},
      color={x=0.84, y=0.88, z=0.96},
      roughness=0.12, metallic=0.82
    },
    {
      type="cylinder", name="Orange Cylinder",
      position={x=3.4, y=1.1, z=0},
      scale={x=1.05, y=1.6, z=1.05},
      color={x=0.96, y=0.48, z=0.16},
      roughness=0.42, metallic=0.18
    }
  }
}
