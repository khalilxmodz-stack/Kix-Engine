-- Kix Desert Dunes: independent road slabs with edge-aligned ramps and shelves.
local function road(name,x,y,z,sx,sy,sz,rx,ry,rz,grip,r,g,b)
 return {type="cube",name=name,position={x=x,y=y,z=z},rotation={x=rx or 0,y=ry or 0,z=rz or 0},
  scale={x=sx,y=sy,z=sz},color={x=r,y=g,z=b},roughness=0.88,metallic=0.02,collision=true,
  body={type="static",shape="box",friction=grip,restitution=0,linear_damping=0,angular_damping=0,use_gravity=false}}
end
local function prop(name,kind,x,y,z,sx,sy,sz,r,g,b)
 return {type=kind,name=name,position={x=x,y=y,z=z},scale={x=sx,y=sy,z=sz},color={x=r,y=g,z=b},
  roughness=0.98,metallic=0,collision=false}
end
scene={name="Kix Desert Dunes",skybox=true,camera={position={x=0,y=5.6,z=29},target={x=0,y=0.8,z=14}},objects={
 {type="cube",name="Giant Offroad Truck",position={x=0,y=1.58,z=14},rotation={x=0,y=0,z=0},
  scale={x=1,y=1,z=1},color={x=1,y=1,z=1},roughness=0.19,metallic=0.18,collision=true,vehicle=true,
  body={type="dynamic",shape="box",collider_half_extents={x=1.28,y=0.60,z=2.12},mass=2400,friction=1.28,
  restitution=0,linear_damping=0.055,angular_damping=0.22,use_gravity=true,continuous_collision=true,ccd_threshold=0.08}},
 road("DESERT START",0,-0.08,16,15,0.16,10,0,0,0,0.84,0.48,0.34,0.20),
 road("SAND RUNWAY",0,-0.08,-12,13,0.16,18,0,0,0,0.76,0.62,0.43,0.24),
 road("DUNE CLIMB 01",0,3.36,-52,13,0.18,22,17,0,0,0.72,0.78,0.56,0.31),
 road("DUNE CREST 01",0,6.73,-86,14,0.16,12,0,0,0,0.78,0.69,0.48,0.27),
 road("DUNE DROP 01",0,3.36,-120,13,0.18,22,-17,0,0,0.74,0.77,0.54,0.30),
 road("SAND FLAT",0,-0.08,-154,15,0.16,12,0,0,0,0.82,0.59,0.39,0.21),
 road("DUNE CLIMB 02",0,4.22,-192,13,0.18,26,18,0,0,0.70,0.82,0.61,0.34),
 road("DUNE HIGH CREST",0,8.44,-234,15,0.16,16,0,0,0,0.78,0.70,0.49,0.28),
 road("DUNE DROP 02",0,4.22,-276,13,0.18,26,-18,0,0,0.72,0.79,0.57,0.31),
 road("DESERT RUNOUT",0,-0.08,-318,15,0.16,16,0,0,0,0.82,0.60,0.40,0.22),
 road("SAND SLALOM A",48,-0.08,-44,9,0.16,15,0,12,0,0.72,0.70,0.48,0.26),
 road("SAND SLALOM B",82,-0.08,-82,9,0.16,15,0,-12,0,0.68,0.76,0.54,0.29),
 road("SAND SLALOM C",48,-0.08,-120,9,0.16,15,0,10,0,0.72,0.70,0.48,0.26),
 road("SAND JUMP",82,2.20,-170,9,0.18,18,14,0,0,0.72,0.89,0.65,0.34),
 prop("DUNE NORTH","cone",-40,20,-115,38,20,32,0.78,0.55,0.29),
 prop("DUNE EAST","cone",132,27,-205,45,27,35,0.79,0.57,0.30),
 prop("DESERT MESA","cube",-88,15,-265,18,15,52,0.64,0.43,0.25),
 prop("SANDSTONE SPIRE","cone",110,34,-80,20,34,20,0.70,0.43,0.24),
 prop("DUNE BOULDER","sphere",-22,1.8,-180,2.8,1.8,3.2,0.54,0.37,0.22)
}}
