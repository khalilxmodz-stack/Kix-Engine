-- Kix Alpine Summit: independent road slabs with edge-aligned ramps and shelves.
local function road(name,x,y,z,sx,sy,sz,rx,ry,rz,grip,r,g,b)
 return {type="cube",name=name,position={x=x,y=y,z=z},rotation={x=rx or 0,y=ry or 0,z=rz or 0},
  scale={x=sx,y=sy,z=sz},color={x=r,y=g,z=b},roughness=0.88,metallic=0.02,collision=true,
  body={type="static",shape="box",friction=grip,restitution=0,linear_damping=0,angular_damping=0,use_gravity=false}}
end
local function prop(name,kind,x,y,z,sx,sy,sz,r,g,b)
 return {type=kind,name=name,position={x=x,y=y,z=z},scale={x=sx,y=sy,z=sz},color={x=r,y=g,z=b},
  roughness=0.98,metallic=0,collision=false}
end
scene={name="Kix Alpine Summit",skybox=true,camera={position={x=0,y=6,z=30},target={x=0,y=0.8,z=14}},objects={
 {type="cube",name="Giant Offroad Truck",position={x=0,y=1.58,z=14},rotation={x=0,y=0,z=0},
  scale={x=1,y=1,z=1},color={x=1,y=1,z=1},roughness=0.19,metallic=0.18,collision=true,vehicle=true,
  body={type="dynamic",shape="box",collider_half_extents={x=1.28,y=0.60,z=2.12},mass=2400,friction=1.28,
  restitution=0,linear_damping=0.055,angular_damping=0.22,use_gravity=true,continuous_collision=true,ccd_threshold=0.08}},
 road("ALPINE START APRON",0,-0.08,16,14,0.16,10,0,0,0,1.00,0.20,0.24,0.28),
 road("ALPINE APPROACH",0,-0.08,-12,12,0.16,18,0,0,0,1.00,0.24,0.28,0.32),
 road("ALPINE CLIMB 01",0,4.85,-54,12,0.18,24,22,0,0,0.92,0.37,0.42,0.45),
 road("ALPINE SHELF 01",0,9.70,-92,13,0.16,14,0,0,0,0.98,0.29,0.36,0.42),
 road("ALPINE CLIMB 02",0,14.55,-130,12,0.18,24,22,0,0,0.88,0.36,0.40,0.43),
 road("ALPINE SUMMIT DECK",0,19.40,-168,15,0.16,14,0,0,0,0.96,0.70,0.75,0.78),
 road("ALPINE DESCENT 01",0,14.55,-206,12,0.18,24,-22,0,0,0.92,0.35,0.41,0.45),
 road("ALPINE LOWER SHELF",0,9.70,-244,13,0.16,14,0,0,0,0.98,0.29,0.36,0.42),
 road("ALPINE DESCENT 02",0,4.85,-282,12,0.18,24,-22,0,0,0.91,0.35,0.41,0.45),
 road("ALPINE RUNOUT",0,-0.08,-320,14,0.16,14,0,0,0,1.00,0.22,0.26,0.30),
 road("RIDGE TURNOUT",52,0.8,-80,8,0.16,14,7,0,0,0.88,0.33,0.39,0.42),
 road("RIDGE HIGH PAD",52,2.55,-110,9,0.16,16,0,0,0,0.92,0.40,0.46,0.48),
 road("RIDGE DROP",52,0.8,-140,8,0.16,14,-7,0,0,0.88,0.33,0.39,0.42),
 prop("ALPINE NORTH PEAK","cone",-42,34,-120,30,34,28,0.56,0.61,0.64),
 prop("ALPINE EAST PEAK","cone",46,42,-205,34,42,31,0.48,0.55,0.61),
 prop("ALPINE WEST RIDGE","cube",-58,17,-235,12,18,90,0.35,0.43,0.49),
 prop("SNOW ROCK 01","sphere",-20,1.2,-48,2.2,1.2,2.2,0.72,0.77,0.79),
 prop("SNOW ROCK 02","sphere",24,1.5,-270,2.8,1.5,2.4,0.69,0.74,0.77)
}}
