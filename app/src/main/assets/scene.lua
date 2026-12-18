-- Kix Engine: Offroad Pro Test Track v2.
-- Physical road segments use isolated lanes and edge-aligned ramps. No road slab
-- is buried inside another; decorative scenery has no collision volume.
local function road(name, x, y, z, sx, sy, sz, rx, ry, rz, grip, r, g, b)
  return {
    type="cube",name=name,
    position={x=x,y=y,z=z},
    rotation={x=rx or 0.0,y=ry or 0.0,z=rz or 0.0},
    scale={x=sx,y=sy,z=sz},
    color={x=r,y=g,z=b},
    roughness=0.90,metallic=0.02,
    collision=true,
    body={type="static",shape="box",friction=grip,restitution=0.0,
          linear_damping=0.0,angular_damping=0.0,use_gravity=false}
  }
end

local function marking(name,x,y,z,sx,sy,sz,r,g,b)
  return {type="cube",name=name,position={x=x,y=y,z=z},
          scale={x=sx,y=sy,z=sz},color={x=r,y=g,z=b},
          roughness=0.72,metallic=0.0,collision=false}
end

local function mountain(name,x,height,z,radius,depth,r,g,b)
  return {type="cone",name=name,position={x=x,y=height,z=z},
          scale={x=radius,y=height,z=depth or radius},
          color={x=r,y=g,z=b},roughness=0.98,metallic=0.0,collision=false}
end

local function rock(name,x,z,sx,sy,sz,r,g,b)
  return {type="cone",name=name,position={x=x,y=sy,z=z},
          scale={x=sx,y=sy,z=sz},rotation={x=0.0,y=17.0,z=4.0},
          color={x=r,y=g,z=b},roughness=0.99,metallic=0.0,collision=false}
end

scene = {
  name="Kix Offroad Pro Test Track v3 - Alpine Rides",
  skybox=true,
  camera={position={x=0.0,y=5.8,z=29.0},target={x=0.0,y=0.8,z=16.0}},
  objects={
    {
      type="cube",name="Giant Offroad Truck",
      position={x=0.0,y=1.58,z=16.0},
      rotation={x=0.0,y=0.0,z=0.0},
      scale={x=1.0,y=1.0,z=1.0},
      color={x=1.0,y=1.0,z=1.0},
      roughness=0.24,metallic=0.18,
      collision=true,vehicle=true,
      body={type="dynamic",shape="box",
            collider_half_extents={x=1.28,y=0.60,z=2.12},
            mass=2400.0,friction=1.28,restitution=0.0,
            linear_damping=0.055,angular_damping=0.22,
            use_gravity=true,continuous_collision=true,ccd_threshold=0.10}
    },

    -- A short wide staging apron touches the entrance of each straight.
    road("WIDE START APRON",0.0,-0.08,16.0,110.0,0.16,8.0,0,0,0,1.05,0.13,0.16,0.19),

    -- Five parallel materials lanes: 36 units between centers, 12-unit half width.
    road("MAIN ASPHALT STRAIGHT",0.0,-0.08,-32.0,12.0,0.16,40.0,0,0,0,1.05,0.14,0.17,0.21),
    road("GRAVEL TEST LANE",-36.0,-0.08,-32.0,12.0,0.16,40.0,0,0,0,0.62,0.43,0.31,0.19),
    road("ICE TEST LANE",36.0,-0.08,-32.0,12.0,0.16,40.0,0,0,0,0.16,0.22,0.66,0.82),
    road("HIGH GRIP TEST LANE",-72.0,-0.08,-32.0,12.0,0.16,40.0,0,0,0,1.45,0.16,0.39,0.25),
    road("SPEED BUMP TEST LANE",72.0,-0.08,-32.0,12.0,0.16,40.0,0,0,0,0.95,0.62,0.25,0.10),

    -- Corrugated gravel ribs sit on top of gravel; their bottoms touch the surface.
    road("GRAVEL RIB 01",-36.0,0.14,-8.0,10.6,0.06,0.30,0,0,0,0.62,0.48,0.39,0.27),
    road("GRAVEL RIB 02",-36.0,0.14,-20.0,10.6,0.06,0.30,0,0,0,0.62,0.48,0.39,0.27),
    road("GRAVEL RIB 03",-36.0,0.14,-32.0,10.6,0.06,0.30,0,0,0,0.62,0.48,0.39,0.27),
    road("GRAVEL RIB 04",-36.0,0.14,-44.0,10.6,0.06,0.30,0,0,0,0.62,0.48,0.39,0.27),
    road("GRAVEL RIB 05",-36.0,0.14,-56.0,10.6,0.06,0.30,0,0,0,0.62,0.48,0.39,0.27),

    -- Raised bump blocks sit on the lane surface instead of overlapping it.
    road("SPEED BUMP 01",72.0,0.19,-10.0,10.2,0.11,0.62,0,0,0,0.90,0.88,0.57,0.18),
    road("SPEED BUMP 02",72.0,0.19,-25.0,10.2,0.11,0.62,0,0,0,0.90,0.88,0.57,0.18),
    road("SPEED BUMP 03",72.0,0.19,-40.0,10.2,0.11,0.62,0,0,0,0.90,0.88,0.57,0.18),
    road("SPEED BUMP 04",72.0,0.19,-55.0,10.2,0.11,0.62,0,0,0,0.90,0.88,0.57,0.18),

    -- Main climb. Each neighboring slab meets at one end plane, never intersects.
    road("UPHILL RAMP",0.0,1.55,-88.0,12.0,0.20,16.0,6.0,0,0,1.0,0.28,0.30,0.33),
    road("ELEVATED FLAT DECK",0.0,3.26,-120.0,12.0,0.16,16.0,0,0,0,1.0,0.25,0.27,0.30),
    road("DOWNHILL RAMP",0.0,1.55,-152.0,12.0,0.20,16.0,-6.0,0,0,1.0,0.28,0.30,0.33),
    road("RAMP LANDING",0.0,-0.08,-182.0,14.0,0.16,14.0,0,0,0,1.0,0.20,0.22,0.25),

    -- A shallow jump with calculated matching heights at the front/back edges.
    road("JUMP APPROACH",0.0,-0.08,-208.0,12.0,0.16,12.0,0,0,0,1.05,0.13,0.34,0.52),
    road("PROGRESSIVE TAKEOFF",0.0,0.925,-230.0,11.0,0.20,10.0,6.0,0,0,0.96,0.88,0.40,0.10),
    road("STEEP KICKER",0.0,3.19,-250.0,11.0,0.20,10.0,7.0,0,0,0.92,0.76,0.20,0.16),
    road("TABLETOP AIR DECK",0.0,4.41,-270.0,11.0,0.20,10.0,0,0,0,1.0,0.12,0.55,0.66),
    road("LONG LANDING",0.0,2.44,-296.0,13.0,0.22,16.0,-7.0,0,0,0.94,0.19,0.49,0.30),
    road("JUMP RUNOUT",0.0,0.552,-328.0,14.0,0.16,16.0,0,0,0,1.02,0.15,0.20,0.25),

    -- Slalom pads are separate in both axes to avoid broad-box intersections.
    road("SLALOM PAD 01",150.0,-0.08,-20.0,12.0,0.16,18.0,0,10,0,1.0,0.22,0.24,0.26),
    road("SLALOM PAD 02",190.0,-0.08,-60.0,12.0,0.16,18.0,0,-14,0,1.0,0.22,0.24,0.26),
    road("SLALOM PAD 03",150.0,-0.08,-100.0,12.0,0.16,18.0,0,14,0,1.0,0.22,0.24,0.26),
    road("SLALOM PAD 04",190.0,-0.08,-140.0,12.0,0.16,18.0,0,-10,0,1.0,0.22,0.24,0.26),

    road("DRIFT PAD",260.0,-0.08,-80.0,24.0,0.16,26.0,0,0,0,0.48,0.28,0.31,0.34),
    road("BANKED CORNER",330.0,-0.08,-80.0,14.0,0.16,26.0,0,-18,8,0.95,0.22,0.25,0.28),

    -- Bridge pieces match surface heights exactly and have no shared interior.
    road("BRIDGE APPROACH",400.0,-0.08,-28.0,13.0,0.16,18.0,0,0,0,1.0,0.18,0.20,0.24),
    road("BRIDGE RISE",400.0,1.448,-64.0,13.0,0.20,18.0,5.0,0,0,1.0,0.25,0.29,0.32),
    road("BRIDGE DECK",400.0,3.036,-100.0,13.0,0.18,18.0,0,0,0,1.0,0.18,0.22,0.27),
    road("BRIDGE DESCENT",400.0,1.448,-136.0,13.0,0.20,18.0,-5.0,0,0,1.0,0.25,0.29,0.32),
    road("BRIDGE EXIT",400.0,-0.08,-172.0,13.0,0.16,18.0,0,0,0,1.0,0.16,0.19,0.23),

    -- Isolated off-road trial with its own ruts, shelf, mud and climbing section.
    road("ROCKY TRAIL",-160.0,-0.08,-30.0,14.0,0.16,35.0,0,0,0,0.58,0.39,0.33,0.25),
    road("LEFT RUT LANE",-166.0,-0.08,-88.0,4.5,0.20,16.0,3.5,0,2.0,0.52,0.48,0.40,0.29),
    road("RIGHT RUT LANE",-154.0,-0.08,-88.0,4.5,0.20,16.0,-4.0,0,-3.0,0.52,0.45,0.37,0.27),
    road("BROKEN STONE SHELF",-160.0,0.13,-126.0,15.0,0.26,12.0,5.0,0,-2.0,0.72,0.37,0.36,0.34),
    road("MUD PIT EXIT",-160.0,-0.08,-158.0,18.0,0.16,13.0,0,0,0,0.36,0.25,0.22,0.17),
    road("HILL CLIMB LOWER",-160.0,1.274,-187.0,14.0,0.20,16.0,5.0,0,0,0.74,0.34,0.33,0.29),
    road("HILL CLIMB UPPER",-160.0,4.34,-219.0,14.0,0.20,16.0,6.0,0,0,0.70,0.31,0.31,0.28),
    road("HILL TOP TURNOUT",-160.0,6.032,-251.0,20.0,0.18,16.0,0,0,0,0.80,0.32,0.33,0.31),

    -- An entirely separate obstacle lane tests cross-axle wheel articulation.
    road("GIANT AXLE TEST LANE",-280.0,-0.08,-32.0,14.0,0.16,40.0,0,0,0,0.72,0.39,0.34,0.28),
    road("GIANT AXLE BUMP 01",-280.0,0.18,-10.0,12.0,0.10,0.75,0,0,0,0.76,0.52,0.38,0.22),
    road("GIANT AXLE BUMP 02",-280.0,0.18,-30.0,12.0,0.10,0.75,0,0,0,0.76,0.57,0.42,0.24),
    road("GIANT AXLE BUMP 03",-280.0,0.18,-50.0,12.0,0.10,0.75,0,0,0,0.76,0.62,0.46,0.27),


    -- HIGH ALPINE PASS (x=760): three 24-degree climbs reach a 29-metre summit.
    -- Every ramp edge meets a flat shelf; this course is far from the original lanes.
    road("ALPINE APPROACH",760.0,-0.08,18.0,16.0,0.16,12.0,0,0,0,0.96,0.24,0.27,0.29),
    road("ALPINE CLIMB 01",760.0,4.857,-6.0,16.0,0.20,12.0,24,0,0,0.88,0.42,0.35,0.25),
    road("ALPINE SHELF 01",760.0,9.714,-30.0,16.0,0.16,12.0,0,0,0,0.94,0.28,0.31,0.29),
    road("ALPINE CLIMB 02",760.0,14.571,-54.0,16.0,0.20,12.0,24,0,0,0.84,0.40,0.33,0.24),
    road("ALPINE SHELF 02",760.0,19.428,-78.0,16.0,0.16,12.0,0,0,0,0.92,0.27,0.30,0.28),
    road("ALPINE CLIMB 03",760.0,24.285,-102.0,16.0,0.20,12.0,24,0,0,0.82,0.39,0.32,0.23),
    road("ALPINE SUMMIT",760.0,29.142,-126.0,18.0,0.18,12.0,0,0,0,0.96,0.31,0.34,0.31),
    road("ALPINE DESCENT 01",760.0,24.285,-150.0,16.0,0.20,12.0,-24,0,0,0.86,0.39,0.33,0.25),
    road("ALPINE HIGH SHELF",760.0,19.428,-174.0,16.0,0.16,12.0,0,0,0,0.92,0.27,0.30,0.28),
    road("ALPINE DESCENT 02",760.0,14.571,-198.0,16.0,0.20,12.0,-24,0,0,0.84,0.38,0.32,0.24),
    road("ALPINE LOW SHELF",760.0,9.714,-222.0,16.0,0.16,12.0,0,0,0,0.92,0.27,0.30,0.28),
    road("ALPINE DESCENT 03",760.0,4.857,-246.0,16.0,0.20,12.0,-24,0,0,0.84,0.38,0.32,0.24),
    road("ALPINE RUNOUT",760.0,-0.08,-270.0,18.0,0.16,12.0,0,0,0,0.96,0.22,0.25,0.27),

    -- RIDGE KNIFE COURSE (x=1300): narrower 28-degree climbs, isolated 540 units away.
    road("RIDGE APPROACH",1300.0,-0.08,18.0,12.0,0.16,10.0,0,0,0,0.90,0.23,0.26,0.29),
    road("RIDGE CLIMB 01",1300.0,4.668,-2.0,12.0,0.18,10.0,28,0,0,0.82,0.46,0.36,0.24),
    road("RIDGE SHELF 01",1300.0,9.336,-22.0,12.0,0.15,10.0,0,0,0,0.90,0.29,0.31,0.28),
    road("RIDGE CLIMB 02",1300.0,14.004,-42.0,12.0,0.18,10.0,28,0,0,0.78,0.43,0.34,0.23),
    road("RIDGE SUMMIT",1300.0,18.672,-62.0,14.0,0.16,10.0,0,0,0,0.92,0.32,0.34,0.30),
    road("RIDGE DESCENT 01",1300.0,14.004,-82.0,12.0,0.18,10.0,-28,0,0,0.80,0.43,0.34,0.24),
    road("RIDGE SHELF 02",1300.0,9.336,-102.0,12.0,0.15,10.0,0,0,0,0.90,0.29,0.31,0.28),
    road("RIDGE DESCENT 02",1300.0,4.668,-122.0,12.0,0.18,10.0,-28,0,0,0.80,0.43,0.34,0.24),
    road("RIDGE RUNOUT",1300.0,-0.08,-142.0,14.0,0.16,10.0,0,0,0,0.92,0.22,0.25,0.28),

    -- Mountains and rocks are decorative; they cannot collide as oversized boxes.
    mountain("WEST PEAK",-480.0,24.0,-45.0,23.0,26.0,0.25,0.29,0.31),
    mountain("WEST RIDGE",-520.0,32.0,-125.0,28.0,24.0,0.29,0.32,0.34),
    mountain("EAST PEAK",480.0,28.0,-62.0,26.0,28.0,0.27,0.31,0.33),
    mountain("EAST RIDGE",525.0,34.0,-150.0,30.0,25.0,0.30,0.33,0.35),
    rock("TRAIL ROCK 01",-180.0,-58.0,1.5,1.0,1.4,0.36,0.34,0.30),
    rock("TRAIL ROCK 02",-140.0,-73.0,1.8,1.2,1.6,0.42,0.38,0.32),
    rock("TRAIL ROCK 03",-182.0,-95.0,1.4,0.9,1.3,0.33,0.31,0.29),
    rock("TRAIL ROCK 04",-139.0,-112.0,1.7,1.1,1.5,0.40,0.36,0.31),
    rock("TRAIL ROCK 05",-181.0,-139.0,1.9,1.3,1.7,0.38,0.35,0.32)
  }
}

-- Non-colliding markings show the road edges and driving lines.
for i=0,8 do
  scene.objects[#scene.objects+1]=marking("MAIN ASPHALT DASH "..i,0.0,0.012,-4.0-i*7.0,
                                         0.18,0.024,2.4,0.92,0.93,0.88)
  scene.objects[#scene.objects+1]=marking("JUMP APPROACH DASH "..i,0.0,-0.045,-202.0-i*2.2,
                                         0.22,0.025,0.92,0.94,0.96,0.88)
end
for i=0,6 do
  scene.objects[#scene.objects+1]=marking("GRAVEL MARK "..i,-36.0,0.012,-8.0-i*7.0,
                                         0.14,0.024,2.0,0.83,0.75,0.59)
  scene.objects[#scene.objects+1]=marking("ICE MARK "..i,36.0,0.012,-8.0-i*7.0,
                                         0.14,0.024,2.0,0.83,0.94,1.0)
end
for i=0,5 do
  scene.objects[#scene.objects+1]=marking("BRIDGE EDGE LEFT "..i,386.0,0.045,-40.0-i*24.0,
                                         0.12,0.035,3.2,0.92,0.60,0.16)
  scene.objects[#scene.objects+1]=marking("BRIDGE EDGE RIGHT "..i,414.0,0.045,-40.0-i*24.0,
                                         0.12,0.035,3.2,0.92,0.60,0.16)
end
