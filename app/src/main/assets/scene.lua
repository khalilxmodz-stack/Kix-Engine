-- Kix Engine: car-only vehicle physics test facility.
-- Every road segment is a static collider; road friction is read by each wheel.
local function road(name, x, y, z, sx, sy, sz, rx, ry, rz, grip, r, g, b)
  return {
    type = "cube",
    name = name,
    position = {x=x, y=y, z=z},
    rotation = {x=rx or 0.0, y=ry or 0.0, z=rz or 0.0},
    scale = {x=sx, y=sy, z=sz},
    color = {x=r, y=g, z=b},
    roughness = 0.92,
    metallic = 0.01,
    collision = true,
    body = {
      type = "static",
      shape = "box",
      friction = grip,
      restitution = 0.0,
      linear_damping = 0.0,
      angular_damping = 0.0,
      use_gravity = false
    }
  }
end

local function marking(name, x, y, z, sx, sy, sz, r, g, b)
  return {
    type = "cube",
    name = name,
    position = {x=x, y=y, z=z},
    scale = {x=sx, y=sy, z=sz},
    color = {x=r, y=g, z=b},
    roughness = 0.75,
    metallic = 0.0,
    collision = false
  }
end

scene = {
  name = "Kix Vehicle Test Track",
  skybox = true,
  camera = {
    position = {x=0.0, y=5.2, z=18.0},
    target = {x=0.0, y=0.75, z=5.0}
  },
  objects = {
    {
      type = "cube",
      name = "BMW M3 Touring",
      model = "models/bomb/2023_bmw_m3_touring/scene.gltf",
      position = {x=0.0, y=0.90, z=8.0},
      rotation = {x=0.0, y=0.0, z=0.0},
      scale = {x=1.0, y=1.0, z=1.0},
      color = {x=1.0, y=1.0, z=1.0},
      roughness = 0.28,
      metallic = 0.62,
      collision = true,
      vehicle = true,
      body = {
        type="dynamic", shape="box",
        collider_half_extents={x=1.05,y=0.44,z=2.32},
        mass=1380.0, friction=0.92, restitution=0.02,
        linear_damping=0.025, angular_damping=0.09,
        use_gravity=true, continuous_collision=true, ccd_threshold=0.18
      }
    },

    -- Wide staging apron and five parallel surface tests.
    road("START GRID - ASPHALT", 0.0, -0.08, 5.0, 112.0, 0.16, 26.0, 0, 0, 0, 1.05, 0.20, 0.22, 0.25),
    road("ASPHALT - FLAT STRAIGHT", 0.0, -0.08, -27.0, 11.0, 0.16, 48.0, 0, 0, 0, 1.05, 0.19, 0.20, 0.23),
    road("GRAVEL - LOOSE SURFACE", -16.0, -0.08, -27.0, 11.0, 0.16, 48.0, 0, 0, 0, 0.62, 0.34, 0.28, 0.20),
    road("ICE - LOW GRIP", 16.0, -0.08, -27.0, 11.0, 0.16, 48.0, 0, 0, 0, 0.16, 0.35, 0.61, 0.72),
    road("HIGH GRIP TEST", -32.0, -0.08, -27.0, 11.0, 0.16, 48.0, 0, 0, 0, 1.45, 0.18, 0.25, 0.22),
    road("SPEED BUMP LANE", 32.0, -0.08, -27.0, 11.0, 0.16, 48.0, 0, 0, 0, 0.95, 0.23, 0.22, 0.20),

    -- Five transverse bumps: suspension response and chassis stability.
    road("BUMP 01", 32.0, 0.07, -10.0, 10.0, 0.14, 0.70, 0, 0, 0, 1.0, 0.82, 0.47, 0.12),
    road("BUMP 02", 32.0, 0.09, -19.0, 10.0, 0.18, 0.70, 0, 0, 0, 1.0, 0.82, 0.47, 0.12),
    road("BUMP 03", 32.0, 0.11, -28.0, 10.0, 0.22, 0.70, 0, 0, 0, 1.0, 0.82, 0.47, 0.12),
    road("BUMP 04", 32.0, 0.09, -37.0, 10.0, 0.18, 0.70, 0, 0, 0, 1.0, 0.82, 0.47, 0.12),
    road("BUMP 05", 32.0, 0.07, -46.0, 10.0, 0.14, 0.70, 0, 0, 0, 1.0, 0.82, 0.47, 0.12),

    -- Corrugated gravel strips with slightly raised tops.
    road("GRAVEL RIB 01", -16.0, 0.035, -12.0, 10.6, 0.07, 0.42, 0, 0, 0, 0.62, 0.48, 0.39, 0.27),
    road("GRAVEL RIB 02", -16.0, 0.035, -18.0, 10.6, 0.07, 0.42, 0, 0, 0, 0.62, 0.48, 0.39, 0.27),
    road("GRAVEL RIB 03", -16.0, 0.035, -24.0, 10.6, 0.07, 0.42, 0, 0, 0, 0.62, 0.48, 0.39, 0.27),
    road("GRAVEL RIB 04", -16.0, 0.035, -30.0, 10.6, 0.07, 0.42, 0, 0, 0, 0.62, 0.48, 0.39, 0.27),
    road("GRAVEL RIB 05", -16.0, 0.035, -36.0, 10.6, 0.07, 0.42, 0, 0, 0, 0.62, 0.48, 0.39, 0.27),
    road("GRAVEL RIB 06", -16.0, 0.035, -42.0, 10.6, 0.07, 0.42, 0, 0, 0, 0.62, 0.48, 0.39, 0.27),

    -- Winding/slalom course on the far side of the starting apron.
    road("S TURN 01", 48.0, -0.08, -17.0, 11.0, 0.16, 18.0, 0, 10, 0, 1.0, 0.22, 0.24, 0.26),
    road("S TURN 02", 51.0, -0.08, -33.0, 11.0, 0.16, 18.0, 0, -14, 0, 1.0, 0.22, 0.24, 0.26),
    road("S TURN 03", 47.0, -0.08, -49.0, 11.0, 0.16, 18.0, 0, 14, 0, 1.0, 0.22, 0.24, 0.26),
    road("S TURN 04", 51.0, -0.08, -65.0, 11.0, 0.16, 18.0, 0, -10, 0, 1.0, 0.22, 0.24, 0.26),

    -- Uphill, flat elevated deck, and downhill: all surfaces are physical colliders.
    road("UPHILL RAMP", 0.0, 1.12, -74.0, 12.0, 0.20, 20.0, 6.4, 0, 0, 1.0, 0.28, 0.30, 0.33),
    road("ELEVATED FLAT DECK", 0.0, 2.12, -96.0, 12.0, 0.16, 24.0, 0, 0, 0, 1.0, 0.25, 0.27, 0.30),
    road("DOWNHILL RAMP", 0.0, 1.12, -118.0, 12.0, 0.20, 20.0, -6.4, 0, 0, 1.0, 0.28, 0.30, 0.33),
    road("RAMP LANDING", 0.0, -0.08, -142.0, 18.0, 0.16, 30.0, 0, 0, 0, 1.0, 0.20, 0.22, 0.25),

    -- Drift/skid pad and a visibly banked corner.
    road("DRIFT PAD - LOW GRIP", 20.0, -0.08, -91.0, 30.0, 0.16, 30.0, 0, 0, 0, 0.48, 0.28, 0.31, 0.34),
    road("BANKED CORNER", -24.0, -0.08, -91.0, 16.0, 0.16, 30.0, 0, -22, 10, 0.95, 0.22, 0.25, 0.28)
  }
}

-- Lane markings are non-colliding so they never interfere with wheel raycasts.
for i = 0, 6 do
  scene.objects[#scene.objects + 1] = marking("ASPHALT DASH " .. i, 0.0, 0.012, -8.0 - i * 6.0,
                                                0.18, 0.024, 2.4, 0.92, 0.93, 0.88)
end
for i = 0, 4 do
  scene.objects[#scene.objects + 1] = marking("GRAVEL MARK " .. i, -16.0, 0.012, -10.0 - i * 8.0,
                                                0.14, 0.024, 2.0, 0.83, 0.75, 0.59)
  scene.objects[#scene.objects + 1] = marking("ICE MARK " .. i, 16.0, 0.012, -10.0 - i * 8.0,
                                                0.14, 0.024, 2.0, 0.83, 0.94, 1.0)
end
