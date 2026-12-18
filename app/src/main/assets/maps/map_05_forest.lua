-- Kix Forest Trail: independent road slabs with edge-aligned ramps and shelves.
local function road(name,x,y,z,sx,sy,sz,rx,ry,rz,grip,r,g,b)
 return {type="cube",name=name,position={x=x,y=y,z=z},rotation={x=rx or 0,y=ry or 0,z=rz or 0},
  scale={x=sx,y=sy,z=sz},color={x=r,y=g,z=b},roughness=0.88,metallic=0.02,collision=true,
  body={type="static",shape="box",friction=grip,restitution=0,linear_damping=0,angular_damping=0,use_gravity=false}}
end
local function prop(name,kind,x,y,z,sx,sy,sz,r,g,b)
 return {type=kind,name=name,position={x=x,y=y,z=z},scale={x=sx,y=sy,z=sz},color={x=r,y=g,z=b},
  roughness=0.98,metallic=0,collision=false}
end
scene={name="Kix Forest Trail",skybox=true,camera={position={x=0,y=5.4,z=28},target={x=0,y=0.8,z=14}},objects={
 {type="cube",name="Giant Offroad Truck",position={x=0,y=1.58,z=14},rotation={x=0,y=0,z=0},
  scale={x=1,y=1,z=1},color={x=1,y=1,z=1},roughness=0.19,metallic=0.18,collision=true,vehicle=true,
  body={type="dynamic",shape="box",collider_half_extents={x=1.28,y=0.60,z=2.12},mass=2400,friction=1.28,
  restitution=0,linear_damping=0.055,angular_damping=0.22,use_gravity=true,continuous_collision=true,ccd_threshold=0.08}},
 road("FOREST START",0,-0.08,16,13,0.16,10,0,0,0,1.00,0.20,0.29,0.19),
 road("PINE TRAIL",0,-0.08,-12,11,0.16,18,0,0,0,0.82,0.25,0.36,0.22),
 road("FOREST CLIMB",0,3.10,-50,11,0.18,20,17,0,0,0.78,0.31,0.38,0.23),
 road("WOODEN LOOKOUT",0,6.18,-82,12,0.16,12,0,0,0,0.94,0.43,0.30,0.17),
 road("FOREST DESCENT",0,3.10,-114,11,0.18,20,-17,0,0,0.80,0.31,0.38,0.23),
 road("ROOTS RUNOUT",0,-0.08,-146,13,0.16,12,0,0,0,0.86,0.24,0.32,0.19),
 road("RIDGE CLIMB 02",0,4.25,-190,11,0.18,26,18,0,0,0.76,0.36,0.38,0.23),
 road("FOREST RIDGE TOP",0,8.67,-232,13,0.16,16,0,0,0,0.92,0.32,0.36,0.25),
 road("RIDGE DROP 02",0,4.25,-274,11,0.18,26,-18,0,0,0.77,0.35,0.37,0.23),
 road("FOREST FINISH",0,-0.08,-316,13,0.16,16,0,0,0,0.96,0.20,0.29,0.18),
 road("LOG BRIDGE RISE",46,1.4,-50,7,0.16,16,10,0,0,0.88,0.40,0.25,0.13),
 road("LOG BRIDGE TOP",46,4.2,-82,8,0.16,16,0,0,0,0.92,0.48,0.29,0.15),
 road("LOG BRIDGE DROP",46,1.4,-114,7,0.16,16,-10,0,0,0.88,0.40,0.25,0.13),
 prop("PINE TREE 01","cone",-28,17,-45,7,17,7,0.13,0.35,0.18),
 prop("PINE TREE 02","cone",28,22,-92,9,22,9,0.12,0.31,0.16),
 prop("PINE TREE 03","cone",-31,19,-160,8,19,8,0.15,0.39,0.20),
 prop("PINE TREE 04","cone",32,24,-225,10,24,10,0.12,0.33,0.16),
 prop("PINE TREE 05","cone",-29,18,-286,8,18,8,0.13,0.36,0.18),
 prop("FOREST ROCK 01","sphere",-18,1.4,-76,2.8,1.4,2.4,0.37,0.39,0.30),
 prop("FOREST ROCK 02","sphere",18,1.8,-246,3.2,1.8,2.8,0.34,0.37,0.29),
 prop("FAR GREEN RIDGE","cone",-74,35,-180,32,35,26,0.20,0.34,0.21)
}}
