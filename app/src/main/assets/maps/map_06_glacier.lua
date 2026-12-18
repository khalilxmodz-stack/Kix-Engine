-- Kix Glacier Run: independent road slabs with edge-aligned ramps and shelves.
local function road(name,x,y,z,sx,sy,sz,rx,ry,rz,grip,r,g,b)
 return {type="cube",name=name,position={x=x,y=y,z=z},rotation={x=rx or 0,y=ry or 0,z=rz or 0},
  scale={x=sx,y=sy,z=sz},color={x=r,y=g,z=b},roughness=0.88,metallic=0.02,collision=true,
  body={type="static",shape="box",friction=grip,restitution=0,linear_damping=0,angular_damping=0,use_gravity=false}}
end
local function prop(name,kind,x,y,z,sx,sy,sz,r,g,b)
 return {type=kind,name=name,position={x=x,y=y,z=z},scale={x=sx,y=sy,z=sz},color={x=r,y=g,z=b},
  roughness=0.98,metallic=0,collision=false}
end
scene={name="Kix Glacier Run",skybox=true,camera={position={x=0,y=5.7,z=29},target={x=0,y=0.8,z=14}},objects={
 {type="cube",name="Giant Offroad Truck",position={x=0,y=1.58,z=14},rotation={x=0,y=0,z=0},
  scale={x=1,y=1,z=1},color={x=1,y=1,z=1},roughness=0.19,metallic=0.18,collision=true,vehicle=true,
  body={type="dynamic",shape="box",collider_half_extents={x=1.28,y=0.60,z=2.12},mass=2400,friction=1.28,
  restitution=0,linear_damping=0.055,angular_damping=0.22,use_gravity=true,continuous_collision=true,ccd_threshold=0.08}},
 road("GLACIER START",0,-0.08,16,14,0.16,10,0,0,0,0.70,0.35,0.48,0.58),
 road("ICE RUNWAY",0,-0.08,-12,12,0.16,18,0,0,0,0.22,0.48,0.67,0.78),
 road("BLUE ICE CLIMB",0,5.10,-58,12,0.18,28,20,0,0,0.42,0.40,0.66,0.80),
 road("GLACIER SHELF",0,10.19,-102,14,0.16,16,0,0,0,0.28,0.62,0.78,0.88),
 road("HIGH ICE RAMP",0,15.29,-146,12,0.18,28,20,0,0,0.46,0.38,0.65,0.82),
 road("ICE SUMMIT",0,20.38,-190,16,0.16,16,0,0,0,0.36,0.68,0.82,0.90),
 road("GLACIER DROP 01",0,15.29,-234,12,0.18,28,-20,0,0,0.42,0.38,0.64,0.80),
 road("FROZEN SHELF",0,10.19,-278,14,0.16,16,0,0,0,0.25,0.58,0.75,0.86),
 road("GLACIER DROP 02",0,5.10,-322,12,0.18,28,-20,0,0,0.40,0.39,0.64,0.79),
 road("ICE RUNOUT",0,-0.08,-366,14,0.16,16,0,0,0,0.24,0.48,0.66,0.77),
 road("FROZEN BRIDGE RISE",54,1.55,-70,8,0.16,18,10,0,0,0.36,0.48,0.68,0.80),
 road("FROZEN BRIDGE DECK",54,4.75,-106,9,0.16,18,0,0,0,0.30,0.59,0.76,0.86),
 road("FROZEN BRIDGE FALL",54,1.55,-142,8,0.16,18,-10,0,0,0.35,0.47,0.67,0.79),
 prop("GLACIER NORTH PEAK","cone",-42,42,-150,34,42,32,0.64,0.76,0.84),
 prop("ICE CLIFF EAST","cube",43,22,-208,10,22,120,0.46,0.62,0.72),
 prop("ICE SPIRE","cone",83,36,-272,22,36,20,0.55,0.70,0.80),
 prop("FROZEN BOULDER 01","sphere",-22,2,-95,3,2,3,0.63,0.75,0.82),
 prop("FROZEN BOULDER 02","sphere",22,1.8,-300,2.8,1.8,2.6,0.58,0.70,0.79)
}}
