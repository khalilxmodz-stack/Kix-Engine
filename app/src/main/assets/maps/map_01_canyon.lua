-- Kix Canyon Run: independent road slabs with edge-aligned ramps and shelves.
local function road(name,x,y,z,sx,sy,sz,rx,ry,rz,grip,r,g,b)
 return {type="cube",name=name,position={x=x,y=y,z=z},rotation={x=rx or 0,y=ry or 0,z=rz or 0},
  scale={x=sx,y=sy,z=sz},color={x=r,y=g,z=b},roughness=0.88,metallic=0.02,collision=true,
  body={type="static",shape="box",friction=grip,restitution=0,linear_damping=0,angular_damping=0,use_gravity=false}}
end
local function prop(name,kind,x,y,z,sx,sy,sz,r,g,b)
 return {type=kind,name=name,position={x=x,y=y,z=z},scale={x=sx,y=sy,z=sz},color={x=r,y=g,z=b},
  roughness=0.98,metallic=0,collision=false}
end
scene={name="Kix Canyon Run",skybox=true,camera={position={x=0,y=5.5,z=29},target={x=0,y=0.8,z=14}},objects={
 {type="cube",name="Giant Offroad Truck",position={x=0,y=1.58,z=14},rotation={x=0,y=0,z=0},
  scale={x=1,y=1,z=1},color={x=1,y=1,z=1},roughness=0.19,metallic=0.18,collision=true,vehicle=true,
  body={type="dynamic",shape="box",collider_half_extents={x=1.28,y=0.60,z=2.12},mass=2400,friction=1.28,
  restitution=0,linear_damping=0.055,angular_damping=0.22,use_gravity=true,continuous_collision=true,ccd_threshold=0.08}},
 road("CANYON START APRON",0,-0.08,16,14,0.16,10,0,0,0,1.02,0.18,0.20,0.22),
 road("CANYON RUNWAY",0,-0.08,-12,12,0.16,18,0,0,0,1.02,0.20,0.22,0.24),
 road("RED ROCK CLIMB",0,3.90,-54,12,0.18,24,18,0,0,0.96,0.55,0.27,0.17),
 road("CANYON TOP SHELF",0,7.80,-92,13,0.16,14,0,0,0,1.00,0.35,0.27,0.22),
 road("CANYON DESCENT",0,3.90,-130,12,0.18,24,-18,0,0,0.98,0.50,0.25,0.15),
 road("CANYON LANDING",0,-0.08,-168,14,0.16,14,0,0,0,1.00,0.19,0.21,0.23),
 road("JUMP APPROACH",0,-0.08,-200,12,0.16,18,0,0,0,1.02,0.16,0.30,0.36),
 road("CANYON KICKER",0,2.86,-242,12,0.18,20,16,0,0,0.94,0.90,0.42,0.12),
 road("HIGH JUMP DECK",0,5.73,-272,12,0.16,10,0,0,0,1.00,0.14,0.49,0.53),
 road("CANYON LANDING RAMP",0,2.86,-304,13,0.18,20,-16,0,0,0.94,0.20,0.42,0.23),
 road("CANYON RUNOUT",0,-0.08,-338,14,0.16,14,0,0,0,1.00,0.17,0.19,0.22),
 road("SIDE CLIFF BRIDGE",52,0.90,-62,8,0.16,16,8,0,0,0.90,0.36,0.30,0.24),
 road("SIDE BRIDGE DECK",52,3.15,-92,8,0.16,14,0,0,0,0.96,0.31,0.27,0.23),
 road("SIDE BRIDGE DROP",52,0.90,-122,8,0.16,16,-8,0,0,0.92,0.36,0.30,0.24),
 prop("WEST CANYON WALL","cube",-34,16,-120,8,18,170,0.38,0.23,0.16),
 prop("EAST CANYON WALL","cube",34,18,-130,8,20,180,0.44,0.26,0.17),
 prop("FAR BUTTE","cone",-62,30,-165,25,30,24,0.47,0.25,0.17),
 prop("RED SPIRE","cone",68,24,-224,18,24,20,0.51,0.28,0.19),
 prop("CANYON BOULDER 01","sphere",-22,1.4,-48,2.2,1.4,2.5,0.45,0.29,0.20),
 prop("CANYON BOULDER 02","sphere",22,1.6,-156,2.8,1.6,2.5,0.42,0.25,0.18)
}}
