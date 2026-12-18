-- Kix Engine default world: the textured city model bundled in bomb/.
scene = {
  name="Kix Metro City Model",
  skybox=true,
  camera={
    position={x=-135.0,y=7.0,z=-92.0},
    target={x=-145.0,y=1.0,z=-92.0}
  },
  objects={
    {
      type="cube",
      name="Giant Offroad Truck",
      position={x=-145.0,y=1.78,z=-92.0},
      rotation={x=0.0,y=90.0,z=0.0},
      scale={x=1.0,y=1.0,z=1.0},
      color={x=1.0,y=1.0,z=1.0},
      roughness=0.24,
      metallic=0.18,
      collision=true,
      vehicle=true,
      body={
        type="dynamic",shape="box",
        collider_half_extents={x=1.28,y=0.60,z=2.12},
        mass=2400.0,friction=1.28,restitution=0.0,
        linear_damping=0.055,angular_damping=0.22,
        use_gravity=true,continuous_collision=true,ccd_threshold=0.10
      }
    },
    {
      type="cube",
      name="CCity Building Set - Full City",
      position={x=0.0,y=0.0,z=0.0},
      rotation={x=0.0,y=0.0,z=0.0},
      scale={x=0.01,y=0.01,z=0.01},
      color={x=1.0,y=1.0,z=1.0},
      roughness=0.92,
      metallic=0.0,
      model="bomb/ccity_building_set_1/scene.gltf",
      collision=true,
      body={
        type="static",shape="triangle_mesh",
        friction=1.0,restitution=0.0,
        linear_damping=0.0,angular_damping=0.0,
        use_gravity=false,continuous_collision=true
      }
    }
  }
}
