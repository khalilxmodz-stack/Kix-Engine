-- Kix Engine city driving test scene.
-- The car, city and pedestrian are loaded from the bundled kixEngine.zip model pack.
scene = {
  name = "Kix City Drive",
  skybox = true,
  camera = {
    position = {x=0.0, y=4.2, z=10.0},
    target = {x=0.0, y=0.7, z=0.0}
  },
  objects = {
    {
      type = "cube",
      name = "City Buildings And Roads",
      model = "models/kixEngine/ccity_building_set_1/scene.gltf",
      position = {x=0.0, y=0.0, z=0.0},
      rotation = {x=0.0, y=0.0, z=0.0},
      scale = {x=1.0, y=1.0, z=1.0},
      color = {x=1.0, y=1.0, z=1.0},
      roughness = 0.88,
      metallic = 0.02,
      collision = true,
      body = {type="static", shape="triangle_mesh", use_gravity=false}
    },
    {
      type = "cube",
      name = "BMW M3 Touring",
      model = "models/kixEngine/2023_bmw_m3_touring/scene.gltf",
      position = {x=0.0, y=0.88, z=0.0},
      rotation = {x=0.0, y=0.0, z=0.0},
      scale = {x=1.0, y=1.0, z=1.0},
      color = {x=1.0, y=1.0, z=1.0},
      roughness = 0.28,
      metallic = 0.62,
      collision = true,
      vehicle = true,
      body = {
        type="dynamic", shape="box",
        collider_half_extents={x=1.05,y=0.48,z=2.32},
        mass=1380.0, friction=0.92, restitution=0.04,
        linear_damping=0.025, angular_damping=0.09,
        use_gravity=true, continuous_collision=true, ccd_threshold=0.18
      }
    },
    {
      type = "cube",
      name = "Pedestrian NPC",
      model = "models/kixEngine/game_npc_character/scene.gltf",
      position = {x=2.8, y=0.95, z=-5.0},
      rotation = {x=0.0, y=0.0, z=0.0},
      scale = {x=1.0, y=1.0, z=1.0},
      color = {x=1.0, y=1.0, z=1.0},
      roughness = 0.78,
      metallic = 0.0,
      collision = true,
      npc = true,
      body = {
        type="dynamic", shape="capsule",
        radius=0.34, height=1.72, mass=78.0,
        friction=0.82, restitution=0.025,
        linear_damping=0.18, angular_damping=0.72,
        use_gravity=true, continuous_collision=true, ccd_threshold=0.12
      }
    }
  }
}
