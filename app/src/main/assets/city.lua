-- Kix Metro City: a mobile-first open-world city sandbox for action-driving gameplay.
-- Six Off-Road test environments remain available in /maps but are not shown at startup.
local function road(name,x,y,z,sx,sy,sz,rx,ry,rz,r,g,b,grip)
 return {type="cube",name=name,position={x=x,y=y,z=z},rotation={x=rx or 0,y=ry or 0,z=rz or 0},
  scale={x=sx,y=sy,z=sz},color={x=r,y=g,z=b},roughness=0.91,metallic=0.01,collision=true,
  body={type="static",shape="box",friction=grip or 1.02,restitution=0,linear_damping=0,angular_damping=0,use_gravity=false}}
end
local function prop(name,kind,x,y,z,sx,sy,sz,r,g,b)
 local object={type=kind,name=name,position={x=x,y=y,z=z},scale={x=sx,y=sy,z=sz},
  color={x=r,y=g,z=b},roughness=0.88,metallic=0,collision=false}
 scene.objects[#scene.objects+1]=object
 return object
end
local function building(name,x,z,sx,sy,sz,r,g,b)
 local object={type="cube",name=name,position={x=x,y=sy,z=z},scale={x=sx,y=sy,z=sz},
  color={x=r,y=g,z=b},roughness=0.83,metallic=0.06,collision=true,
  body={type="static",shape="box",friction=0.78,restitution=0,linear_damping=0,angular_damping=0,use_gravity=false}}
 scene.objects[#scene.objects+1]=object
 return object
end
local function tree(name,x,z,size)
 prop(name.." TRUNK","cylinder",x,size*0.75,z,size*0.17,size*0.75,size*0.17,0.30,0.19,0.10)
 prop(name.." CROWN","sphere",x,size*2.0,z,size*0.78,size*0.95,size*0.78,0.12,0.38,0.20)
end
local function mark(name,x,y,z,sx,sy,sz,r,g,b)
 prop(name,"cube",x,y,z,sx,sy,sz,r,g,b)
end
local function curvedRoad(name,cx,cz,radius,startAngle,endAngle,segments,width,grip,r,g,b)
 for i=0,segments-1 do
  local a0=startAngle+(endAngle-startAngle)*i/segments
  local a1=startAngle+(endAngle-startAngle)*(i+1)/segments
  local mid=(a0+a1)*0.5
  local x=cx+radius*math.cos(mid)
  local z=cz+radius*math.sin(mid)
  scene.objects[#scene.objects+1]=road(name.." "..i,x,0.02,z,width,0.12,radius*math.abs(a1-a0)*0.62,0,-mid*57.2957795,0,r,g,b,grip)
 end
end
scene={name="Kix Metro City",skybox=true,
 camera={position={x=0,y=6.2,z=174},target={x=0,y=0.9,z=154}},
 objects={
  {type="cube",name="Player City Vehicle",position={x=0,y=1.58,z=145},rotation={x=0,y=0,z=0},
   scale={x=1,y=1,z=1},color={x=0.95,y=0.20,z=0.08},roughness=0.20,metallic=0.48,
   collision=true,vehicle=true,body={type="dynamic",shape="box",collider_half_extents={x=1.28,y=0.60,z=2.12},
   mass=2400,friction=1.25,restitution=0,linear_damping=0.045,angular_damping=0.20,
   use_gravity=true,continuous_collision=true,ccd_threshold=0.08}},
  -- Ground-level road grid: broad avenues, neighbourhood streets and outer ring.
  road("CITY MAIN AVENUE X",0,-0.08,0,240,0.12,8.2,0,0,0,0.115,0.135,0.16,1.08),
  road("CITY MAIN AVENUE Z",0,-0.08,0,8.2,0.12,240,0,0,0,0.115,0.135,0.16,1.08),
  road("NORTH BOULEVARD",0,-0.08,90,240,0.12,7.2,0,0,0,0.17,0.19,0.21,1.00),
  road("SOUTH BOULEVARD",0,-0.08,-90,240,0.12,7.2,0,0,0,0.17,0.19,0.21,1.00),
  road("WEST BOULEVARD",-90,-0.08,0,7.2,0.12,240,0,0,0,0.17,0.19,0.21,1.00),
  road("EAST BOULEVARD",90,-0.08,0,7.2,0.12,240,0,0,0,0.17,0.19,0.21,1.00),
  road("OUTER WEST ROAD",-180,-0.08,0,7.0,0.12,240,0,0,0,0.14,0.17,0.19,0.96),
  road("OUTER EAST ROAD",180,-0.08,0,7.0,0.12,240,0,0,0,0.14,0.17,0.19,0.96),
  road("OUTER NORTH ROAD",0,-0.08,180,240,0.12,7.0,0,0,0,0.14,0.17,0.19,0.96),
  road("OUTER SOUTH ROAD",0,-0.08,-180,240,0.12,7.0,0,0,0,0.14,0.17,0.19,0.96),
  -- Expressway over the avenue, raised ramps and a second elevated crossing.
  road("EXPRESSWAY WEST RAMP",-184,2.9,0,58,0.16,7.4,0,0,2.85,0.11,0.14,0.18,1.08),
  road("EXPRESSWAY WEST DECK",-90,5.9,0,42,0.18,7.4,0,0,0,0.10,0.13,0.17,1.10),
  road("EXPRESSWAY CENTRAL DECK",0,5.9,0,54,0.18,7.4,0,0,0,0.10,0.13,0.17,1.10),
  road("EXPRESSWAY EAST DECK",90,5.9,0,42,0.18,7.4,0,0,0,0.10,0.13,0.17,1.10),
  road("EXPRESSWAY EAST RAMP",184,2.9,0,58,0.16,7.4,0,0,-2.85,0.11,0.14,0.18,1.08),
  road("HIGH LEVEL NORTH CONNECTOR",0,3.6,90,7.0,0.16,38,0,0,0,0.12,0.15,0.19,1.02),
  road("HIGH LEVEL SOUTH CONNECTOR",0,3.6,-90,7.0,0.16,38,0,0,0,0.12,0.15,0.19,1.02),
  road("NORTH CONNECTOR RISE",0,1.9,154,7.0,0.16,26,3.96,0,0,0.12,0.15,0.19,1.02),
  road("SOUTH CONNECTOR DESCENT",0,1.9,-154,7.0,0.16,26,-3.96,0,0,0.12,0.15,0.19,1.02),
  road("EXPRESSWAY PIER 01",-130,2.8,0,2.2,2.8,2.2,0,0,0,0.37,0.40,0.43),
  road("EXPRESSWAY PIER 02",-65,2.8,0,2.2,2.8,2.2,0,0,0,0.37,0.40,0.43),
  road("EXPRESSWAY PIER 03",65,2.8,0,2.2,2.8,2.2,0,0,0,0.37,0.40,0.43),
  road("EXPRESSWAY PIER 04",130,2.8,0,2.2,2.8,2.2,0,0,0,0.37,0.40,0.43),
  -- Four broad curved bypasses assembled from short, collision-aligned sections.
  road("CENTRAL MEDIAN",0,0.08,0,0.16,0.025,225,0,0,0,0.96,0.73,0.19,0.75),
  road("NORTH MEDIAN",0,0.08,90,0.13,0.025,215,0,0,0,0.96,0.73,0.19,0.75),
  road("SOUTH MEDIAN",0,0.08,-90,0.13,0.025,215,0,0,0,0.96,0.73,0.19,0.75)
 }}
-- Add outer ring curves after the scene object list exists, preserving all 8 short ramp segments.
curvedRoad("RIVERSIDE CURVE",235,95,48,3.14159265,4.71238898,4,7.0,0.95,0.13,0.16,0.19)
curvedRoad("HARBOR CURVE",235,-95,48,1.57079633,3.14159265,4,7.0,0.95,0.13,0.16,0.19)
curvedRoad("OLD TOWN CURVE",-235,95,48,0,1.57079633,4,7.0,0.95,0.13,0.16,0.19)
curvedRoad("SOUTH QUARTER CURVE",-235,-95,48,-1.57079633,0,4,7.0,0.95,0.13,0.16,0.19)
-- Four varied districts arranged around a downtown core.
for ix=-2,1 do
 for iz=-2,1 do
  local cx=ix*90+45
  local cz=iz*90+45
  local downtown=math.abs(cx)<70 and math.abs(cz)<70
  local industrial=cx>60 and cz<-60
  local residential=cx<0 and cz>0
  local baseHeight=downtown and 17 or (industrial and 8 or (residential and 7 or 11))
  local colors
  if downtown then colors={{0.22,0.29,0.36},{0.34,0.39,0.43},{0.16,0.22,0.29}}
  elseif industrial then colors={{0.47,0.37,0.26},{0.53,0.48,0.39},{0.31,0.37,0.40}}
  elseif residential then colors={{0.70,0.53,0.37},{0.66,0.65,0.56},{0.43,0.54,0.49}}
  else colors={{0.49,0.56,0.62},{0.64,0.65,0.61},{0.36,0.43,0.48}} end
  local count=downtown and 3 or 2
  for k=1,count do
   local ox=(k==1 or k==3) and -18 or 18
   local oz=(k<=2) and -17 or 17
   local w=downtown and 8 or (industrial and 13 or 9)
   local d=downtown and 8 or (industrial and 12 or 9)
   local h=baseHeight+((ix*7+iz*5+k*3)%7)*2
   local c=colors[((k+ix-iz)%3)+1]
   building("CITY BLOCK "..ix.." "..iz.." BUILDING "..k,cx+ox,cz+oz,w,h,d,c[1],c[2],c[3])
  end
 end
end
-- Landmarks, parks, industrial waterfront and sports area.
building("METRO CENTRAL TOWER",0,-46,12,38,12,0.18,0.28,0.38)
building("GLASS FINANCIAL TOWER",30,42,10,31,10,0.28,0.48,0.58)
building("RIVER HOTEL",135,45,13,18,12,0.56,0.48,0.36)
building("CITY HALL",-135,-45,15,15,12,0.74,0.72,0.63)
building("FREIGHT DEPOT",135,-135,19,7,13,0.43,0.38,0.31)
building("CAR WORKSHOP",205,120,15,8,12,0.38,0.43,0.46)
building("HARBOR WAREHOUSE",250,35,20,8,14,0.46,0.40,0.32)
prop("CITY PARK LAWN","plane",-135,0,135,37,0.2,37,0.17,0.37,0.19)
for i=0,3 do tree("PARK TREE "..i,-160+(i%2)*34,112+math.floor(i/2)*40,4.0) end
prop("HARBOR WATER","plane",278,-0.15,-75,48,0.15,115,0.12,0.34,0.48)
prop("HARBOR PIER","cube",250,0.22,-75,20,0.30,52,0.42,0.34,0.25)
prop("CITY STADIUM","cylinder",260,0,-175,28,5,25,0.28,0.34,0.39)
prop("STADIUM ROOF","cylinder",260,5.1,-175,30,0.45,27,0.72,0.76,0.79)
prop("STADIUM FIELD","plane",260,0.25,-175,19,0.12,16,0.14,0.39,0.18)
for i=0,5 do
 prop("STREET LIGHT POLE "..i,"cylinder",-180+i*72,3.3,12,0.12,3.3,0.12,0.12,0.14,0.16)
 prop("STREET LIGHT HEAD "..i,"cube",-180+i*72,6.65,12,0.75,0.12,0.25,0.95,0.83,0.56)
end
-- High-contrast lane markings and crosswalks.
for i=0,7 do
 local along=-192+i*55
 mark("MAIN AVENUE DASH "..i,0,0.075,along,0.16,0.025,5.2,0.94,0.91,0.78)
 mark("NORTH BOULEVARD DASH "..i,along,0.075,90,5.2,0.025,0.14,0.91,0.90,0.82)
 mark("SOUTH BOULEVARD DASH "..i,along,0.075,-90,5.2,0.025,0.14,0.91,0.90,0.82)
end
for i=0,3 do
 local along=-135+i*90
 mark("MAIN AVENUE STOP BAR "..i,0,0.075,along,2.4,0.025,0.10,0.95,0.94,0.88)
end
for i=0,6 do
 mark("PEDESTRIAN CROSSWALK "..i,-5.4+i*1.8,0.075,90,0.62,0.025,3.0,0.92,0.92,0.87)
end
mark("CITY DISTRICT ENTRY STRIPE",0,0.09,180,6.0,0.035,0.55,0.96,0.72,0.18)
-- Ambient traffic: low-poly collision bodies with separate dark glass roofs.
local trafficColors={{0.78,0.12,0.08},{0.10,0.36,0.72},{0.82,0.78,0.64},{0.16,0.20,0.24},
 {0.12,0.48,0.32},{0.68,0.70,0.73},{0.72,0.34,0.10},{0.28,0.20,0.48}}
for i=1,10 do
 local c=trafficColors[i%#trafficColors+1]
 scene.objects[#scene.objects+1]={type="cube",name="CITY TRAFFIC BODY "..i,
  position={x=-180,y=0.55,z=130-(i-1)*29},rotation={x=0,y=0,z=0},scale={x=1.08,y=0.43,z=2.05},
  color={x=c[1],y=c[2],z=c[3]},roughness=0.30,metallic=0.34,collision=true,
  body={type="kinematic",shape="box",mass=1200,friction=0.95,restitution=0,linear_damping=0,angular_damping=0,use_gravity=false}}
 scene.objects[#scene.objects+1]={type="cube",name="CITY TRAFFIC ROOF "..i,
  position={x=-180,y=1.10,z=130-(i-1)*29},rotation={x=0,y=0,z=0},scale={x=0.78,y=0.22,z=0.98},
  color={x=0.035,y=0.065,z=0.09},roughness=0.18,metallic=0.30,collision=false}
end
