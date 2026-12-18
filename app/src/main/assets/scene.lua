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

local function mountain(name, x, height, z, radius, depth, r, g, b)
  return {
    type = "cone",
    name = name,
    position = {x=x, y=height, z=z},
    scale = {x=radius, y=height, z=depth or radius},
    color = {x=r, y=g, z=b},
    roughness = 0.98,
    metallic = 0.0,
    collision = true,
    body = {
      type = "static", shape = "box", friction = 0.92,
      restitution = 0.0, linear_damping = 0.0,
      angular_damping = 0.0, use_gravity = false
    }
  }
end

local function rock(name, x, z, sx, sy, sz, r, g, b)
  return {
    type = "cone",
    name = name,
    position = {x=x, y=sy, z=z},
    scale = {x=sx, y=sy, z=sz},
    rotation = {x=0.0, y=17.0, z=4.0},
    color = {x=r, y=g, z=b},
    roughness = 0.99,
    metallic = 0.0,
    collision = true,
    body = {
      type = "static", shape = "box", friction = 0.86,
      restitution = 0.0, linear_damping = 0.0,
      angular_damping = 0.0, use_gravity = false
    }
  }
end

scene = {
  name = "Kix Offroad Pro Test Track",
  skybox = true,
  camera = {
    position = {x=0.0, y=5.2, z=18.0},
    target = {x=0.0, y=0.75, z=5.0}
  },
  objects = {
    {
      type = "cube",
      name = "Giant Offroad Truck",
      position = {x=0.0, y=1.58, z=8.0},
      rotation = {x=0.0, y=0.0, z=0.0},
      scale = {x=1.0, y=1.0, z=1.0},
      color = {x=1.0, y=1.0, z=1.0},
      roughness = 0.28,
      metallic = 0.10,
      collision = true,
      vehicle = true,
      body = {
        type="dynamic", shape="box",
        collider_half_extents={x=1.28,y=0.60,z=2.12},
        mass=2400.0, friction=1.34, restitution=0.08,
        linear_damping=0.025, angular_damping=0.14,
        use_gravity=true, continuous_collision=true, ccd_threshold=0.12
      }
    },

    -- Wide staging apron and five parallel surface tests.
    road("START GRID - ASPHALT", 0.0, -0.08, 5.0, 112.0, 0.16, 26.0, 0, 0, 0, 1.05, 0.14, 0.17, 0.21),
    road("ASPHALT - FLAT STRAIGHT", 0.0, -0.08, -27.0, 11.0, 0.16, 48.0, 0, 0, 0, 1.05, 0.16, 0.19, 0.23),
    road("GRAVEL - LOOSE SURFACE", -16.0, -0.08, -27.0, 11.0, 0.16, 48.0, 0, 0, 0, 0.62, 0.43, 0.31, 0.19),
    road("ICE - LOW GRIP", 16.0, -0.08, -27.0, 11.0, 0.16, 48.0, 0, 0, 0, 0.16, 0.22, 0.66, 0.82),
    road("HIGH GRIP TEST", -32.0, -0.08, -27.0, 11.0, 0.16, 48.0, 0, 0, 0, 1.45, 0.16, 0.39, 0.25),
    road("SPEED BUMP LANE", 32.0, -0.08, -27.0, 11.0, 0.16, 48.0, 0, 0, 0, 0.95, 0.62, 0.25, 0.10),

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
    -- Pro jump course with a progressive kicker, tabletop, long landing and exit.
    road("PRO JUMP APPROACH - BLUE", 0.0, -0.08, -164.0, 16.0, 0.16, 18.0, 0, 0, 0, 1.05, 0.13, 0.34, 0.52),
    road("PROGRESSIVE TAKEOFF - AMBER", 0.0, 0.52, -181.0, 16.0, 0.24, 17.0, 10.0, 0, 0, 0.96, 0.88, 0.40, 0.10),
    road("STEEP KICKER - RED", 0.0, 2.15, -198.0, 14.0, 0.28, 17.0, 18.0, 0, 0, 0.92, 0.76, 0.20, 0.16),
    road("TABLETOP AIR DECK - CYAN", 0.0, 4.90, -217.0, 14.0, 0.22, 21.0, 0, 0, 0, 1.00, 0.12, 0.55, 0.66),
    road("LONG LANDING - GREEN", 0.0, 2.65, -238.0, 18.0, 0.26, 25.0, -11.5, 0, 0, 0.94, 0.19, 0.49, 0.30),
    road("JUMP RUNOUT - DARK ASPHALT", 0.0, -0.08, -263.0, 20.0, 0.16, 28.0, 0, 0, 0, 1.02, 0.15, 0.20, 0.25),
    road("TAKEOFF LEFT SHOULDER", -8.35, 0.40, -181.0, 0.28, 0.34, 17.0, 10.0, 0, 0, 0.90, 0.95, 0.58, 0.10),
    road("TAKEOFF RIGHT SHOULDER", 8.35, 0.40, -181.0, 0.28, 0.34, 17.0, 10.0, 0, 0, 0.90, 0.95, 0.58, 0.10),
    road("KICKER LEFT SHOULDER", -7.35, 2.00, -198.0, 0.28, 0.38, 17.0, 18.0, 0, 0, 0.90, 0.94, 0.25, 0.13),
    road("KICKER RIGHT SHOULDER", 7.35, 2.00, -198.0, 0.28, 0.38, 17.0, 18.0, 0, 0, 0.90, 0.94, 0.25, 0.13),
    road("CROSS AXLE STEP 01", 30.0, 0.08, -169.0, 12.0, 0.18, 1.10, 0, 0, 0, 0.74, 0.50, 0.34, 0.21),
    road("CROSS AXLE STEP 02", 30.0, 0.18, -177.0, 12.0, 0.24, 1.20, 0, 0, 0, 0.70, 0.58, 0.39, 0.22),
    road("CROSS AXLE STEP 03", 30.0, 0.10, -185.0, 12.0, 0.20, 1.10, 0, 0, 0, 0.68, 0.47, 0.31, 0.20),

    -- Drift/skid pad and a visibly banked corner.
    road("DRIFT PAD - LOW GRIP", 20.0, -0.08, -91.0, 30.0, 0.16, 30.0, 0, 0, 0, 0.48, 0.28, 0.31, 0.34),
    road("BANKED CORNER", -24.0, -0.08, -91.0, 16.0, 0.16, 30.0, 0, -22, 10, 0.95, 0.22, 0.25, 0.28),

    -- Separate off-road route: ruts, angled rock shelves, mud and a rough hill climb.
    road("ROCKY TRAIL - GRAVEL", -62.0, -0.08, -26.0, 13.0, 0.16, 44.0, 0, 0, 0, 0.58, 0.39, 0.33, 0.25),
    road("ROCKY TRAIL - LEFT RUT", -64.0, -0.015, -69.0, 5.2, 0.20, 30.0, 3.5, 0, 2.0, 0.52, 0.48, 0.40, 0.29),
    road("ROCKY TRAIL - RIGHT RUT", -59.0, 0.045, -69.0, 5.2, 0.25, 30.0, -4.0, 0, -3.0, 0.52, 0.45, 0.37, 0.27),
    road("BROKEN STONE SHELF", -62.0, 0.13, -105.0, 17.0, 0.26, 22.0, 7.0, 0, -3.0, 0.72, 0.37, 0.36, 0.34),
    road("MUD PIT EXIT", -62.0, -0.08, -130.0, 22.0, 0.16, 24.0, 0, 0, 0, 0.36, 0.25, 0.22, 0.17),
    road("HILL CLIMB LOWER", -62.0, 0.45, -151.0, 16.0, 0.20, 22.0, 8.0, 0, 0, 0.74, 0.34, 0.33, 0.29),
    road("HILL CLIMB UPPER", -62.0, 2.65, -174.0, 16.0, 0.20, 22.0, 10.0, 0, 0, 0.70, 0.31, 0.31, 0.28),
    road("HILL TOP TURNOUT", -62.0, 4.7, -193.0, 24.0, 0.18, 19.0, 0, 0, 0, 0.80, 0.32, 0.33, 0.31),

    -- Tall low-poly peaks frame the test facility without obstructing the marked roads.
    mountain("NORTH WEST PEAK", -111.0, 25.0, -38.0, 25.0, 28.0, 0.25, 0.29, 0.31),
    mountain("NORTH RIDGE", -124.0, 34.0, -93.0, 30.0, 24.0, 0.29, 0.32, 0.34),
    mountain("WEST SPIRE", -110.0, 20.0, -154.0, 20.0, 26.0, 0.31, 0.33, 0.34),
    mountain("EAST NORTH PEAK", 110.0, 30.0, -42.0, 26.0, 28.0, 0.27, 0.31, 0.33),
    mountain("EAST RIDGE", 124.0, 36.0, -105.0, 31.0, 25.0, 0.30, 0.33, 0.35),
    mountain("EAST SOUTH PEAK", 110.0, 23.0, -169.0, 22.0, 28.0, 0.26, 0.30, 0.32),

    -- Physical rocks create a slalom through the rough trail, not on the asphalt lanes.
    rock("TRAIL ROCK 01", -68.0, -45.0, 1.5, 1.0, 1.4, 0.36, 0.34, 0.30),
    rock("TRAIL ROCK 02", -57.0, -55.0, 1.8, 1.2, 1.6, 0.42, 0.38, 0.32),
    rock("TRAIL ROCK 03", -67.0, -66.0, 1.4, 0.9, 1.3, 0.33, 0.31, 0.29),
    rock("TRAIL ROCK 04", -56.0, -79.0, 1.7, 1.1, 1.5, 0.40, 0.36, 0.31),
    rock("TRAIL ROCK 05", -69.0, -91.0, 1.9, 1.3, 1.7, 0.38, 0.35, 0.32),
    rock("TRAIL ROCK 06", -56.0, -105.0, 1.5, 1.0, 1.5, 0.34, 0.32, 0.29),
    rock("TRAIL ROCK 07", -68.0, -119.0, 1.8, 1.2, 1.6, 0.41, 0.37, 0.33),

    -- Extended paved mountain route beyond the jump landing.
    road("EXTENDED ASPHALT STRAIGHT", 0.0, -0.08, -306.0, 19.0, 0.18, 34.0, 0, 0, 0, 1.08, 0.12, 0.15, 0.19),
    road("GRAND SWEEP LEFT", 10.0, -0.08, -337.0, 17.0, 0.18, 36.0, 0, -25, 0, 1.02, 0.15, 0.18, 0.23),
    road("GRAND SWEEP RIGHT", 27.0, -0.08, -370.0, 17.0, 0.18, 36.0, 0, 25, 0, 1.02, 0.15, 0.18, 0.23),
    road("CANYON RUNWAY", 34.0, -0.08, -406.0, 18.0, 0.18, 38.0, 0, 0, 0, 1.08, 0.13, 0.16, 0.20),
    road("CANYON BRIDGE RISE", 34.0, 0.90, -445.0, 17.0, 0.22, 34.0, 4.0, 0, 0, 1.0, 0.25, 0.29, 0.32),
    road("CANYON BRIDGE DECK", 34.0, 3.10, -480.0, 17.0, 0.22, 38.0, 0, 0, 0, 1.0, 0.18, 0.22, 0.27),
    road("CANYON BRIDGE DESCENT", 34.0, 1.15, -518.0, 17.0, 0.22, 38.0, -4.0, 0, 0, 1.0, 0.25, 0.29, 0.32),
    road("GRAND LOOP EXIT", 34.0, -0.08, -557.0, 20.0, 0.18, 42.0, 0, 0, 0, 1.05, 0.12, 0.16, 0.20),

    -- Tall physical bumps test the long-travel monster-truck suspension.
    road("GIANT AXLE TEST LANE", -90.0, -0.08, -276.0, 14.0, 0.18, 34.0, 0, 0, 0, 0.72, 0.39, 0.34, 0.28),
    road("GIANT AXLE BUMP 01", -90.0, 0.10, -260.0, 13.0, 0.24, 1.1, 0, 0, 0, 0.76, 0.52, 0.38, 0.22),
    road("GIANT AXLE BUMP 02", -90.0, 0.16, -271.0, 13.0, 0.32, 1.2, 0, 0, 0, 0.76, 0.57, 0.42, 0.24),
    road("GIANT AXLE BUMP 03", -90.0, 0.22, -282.0, 13.0, 0.40, 1.3, 0, 0, 0, 0.76, 0.62, 0.46, 0.27),
    road("GIANT AXLE BUMP 04", -90.0, 0.28, -293.0, 13.0, 0.48, 1.4, 0, 0, 0, 0.76, 0.66, 0.50, 0.30),
    road("GIANT AXLE BUMP 05", -90.0, 0.34, -304.0, 13.0, 0.56, 1.5, 0, 0, 0, 0.76, 0.70, 0.54, 0.33)
  }
}

-- Non-colliding high-contrast markings make the new jump course easier to read.
for i = 0, 8 do
  scene.objects[#scene.objects + 1] = marking("JUMP APPROACH DASH " .. i, 0.0, -0.045, -156.0 - i * 2.0,
                                                0.22, 0.025, 0.92, 0.94, 0.96, 0.88)
end
for i = 0, 5 do
  scene.objects[#scene.objects + 1] = marking("TAKEOFF EDGE STRIPE " .. i, -7.8, 0.20, -174.0 - i * 2.0,
                                                0.12, 0.035, 0.90, 1.0, 0.78, 0.12)
  scene.objects[#scene.objects + 1] = marking("LANDING EDGE STRIPE " .. i, 8.9, 1.1, -229.0 - i * 2.0,
                                                0.12, 0.035, 0.17, 0.91, 0.46, 0.23)
end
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
for i = 0, 5 do
  scene.objects[#scene.objects + 1] = marking("GRAND LOOP DASH " .. i, 34.0, 0.015, -393.0 - i * 12.0,
                                                0.20, 0.025, 2.1, 0.94, 0.95, 0.89)
  scene.objects[#scene.objects + 1] = marking("BRIDGE EDGE LEFT " .. i, 16.7, 0.045, -453.0 - i * 8.0,
                                                0.12, 0.035, 3.2, 0.92, 0.60, 0.16)
  scene.objects[#scene.objects + 1] = marking("BRIDGE EDGE RIGHT " .. i, 51.3, 0.045, -453.0 - i * 8.0,
                                                0.12, 0.035, 3.2, 0.92, 0.60, 0.16)
end
