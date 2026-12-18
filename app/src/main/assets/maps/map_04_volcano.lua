-- Kix Volcano Rim: independent road slabs with edge-aligned ramps and shelves.
local function road(name,x,y,z,sx,sy,sz,rx,ry,rz,grip,r,g,b)
 return {type="cube",name=name,position={x=x,y=y,z=z},rotation={x=rx or 0,y=ry or 0,z=rz or 0},
  scale={x=sx,y=sy,z=sz},color={x=r,y=g,z=b},roughness=0.88,metallic=0.02,collision=true,
  body={type="static",shape="box",friction=grip,restitution=0,linear_damping=0,angular_damping=0,use_gravity=false}}
end
local function prop(name,kind,x,y,z,sx,sy,sz,r,g,b)
 return {type=kind,name=name,position={x=x,y=y,z=z},scale={x=sx,y=sy,z=sz},color={x=r,y=g,z=b},
  roughness=0.98,metallic=0,collision=false}
end
scene={name="Kix Volcano Rim",skybox=true,camera={position={x=0,y=5.8,z=29},target={x=0,y=0.8,z=14}},objects={
 {type="cube",name="Giant Offroad Truck",position={x=0,y=1.58,z=14},rotation={x=0,y=0,z=0},
  scale={x=1,y=1,z=1},color={x=1,y=1,z=1},roughness=0.19,metallic=0.18,collision=true,vehicle=true,
  body={type="dynamic",shape="box",collider_half_extents={x=1.28,y=0.60,z=2.12},mass=2400,friction=1.28,
  restitution=0,linear_damping=0.055,angular_damping=0.22,use_gravity=true,continuous_collision=true,ccd_threshold=0.08}},
 road("VOLCANO START",0,-0.08,16,15,0.16,10,0,0,0,0.96,0.20,0.18,0.17),
 road("LAVA FIELD STRAIGHT",0,-0.08,-12,13,0.16,18,0,0,0,0.88,0.27,0.22,0.20),
 road("VOLCANO RAMP 01",0,5.10,-58,13,0.18,28,20,0,0,0.90,0.39,0.23,0.18),
 road("CRATER RIM EAST",0,10.19,-102,15,0.16,16,0,0,0,0.96,0.24,0.20,0.19),
 road("VOLCANO RAMP 02",0,15.29,-146,13,0.18,28,20,0,0,0.88,0.45,0.22,0.16),
 road("CRATER SUMMIT",0,20.38,-190,17,0.16,16,0,0,0,0.98,0.30,0.25,0.21),
 road("RIM DESCENT 01",0,15.29,-234,13,0.18,28,-20,0,0,0.90,0.42,0.21,0.16),
 road("LAVA SHELF",0,10.19,-278,15,0.16,16,0,0,0,0.95,0.26,0.19,0.16),
 road("RIM DESCENT 02",0,5.10,-322,13,0.18,28,-20,0,0,0.90,0.42,0.23,0.18),
 road("VOLCANO RUNOUT",0,-0.08,-366,15,0.16,16,0,0,0,0.98,0.20,0.18,0.17),
 road("ASH BRIDGE",58,1.2,-85,8,0.16,16,9,0,0,0.84,0.35,0.30,0.27),
 road("ASH BRIDGE DECK",58,3.75,-115,9,0.16,14,0,0,0,0.90,0.29,0.24,0.21),
 road("ASH BRIDGE DROP",58,1.2,-145,8,0.16,16,-9,0,0,0.84,0.35,0.30,0.27),
 prop("VOLCANO CONE","cone",92,46,-170,44,46,42,0.25,0.19,0.17),
 prop("CRATER INNER ROCK","cone",92,24,-170,23,24,21,0.62,0.19,0.10),
 prop("OBSIDIAN SPIRE","cone",-52,34,-242,22,34,20,0.22,0.20,0.21),
 prop("BASALT WALL","cube",-42,16,-120,9,17,150,0.26,0.23,0.22),
 prop("LAVA BOULDER","sphere",26,2,-300,3,2,3,0.31,0.20,0.17)
}}
