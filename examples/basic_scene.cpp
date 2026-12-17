#include <kix/Kix.hpp>
#include <iostream>
int main() {
    const std::string sceneSource=R"lua(
scene = {
  name = "Lua Quick Start",
  skybox = true,
  camera = {position={x=0,y=3,z=9},target={x=0,y=0,z=0}},
  objects = {
    {type="cube",name="Player",position={x=0,y=1,z=0},
     rotation={x=0,y=25,z=0},scale={x=1.5,y=1.5,z=1.5},
     color={x=0.2,y=0.7,z=1.0},roughness=0.4,metallic=0.1}
  }
}
)lua";
    const std::string gameScript=R"lua(
local speed=4.0
function update(dt)
    local stick=Joystick.left
    if stick.active then
        Kix.move_selected(stick.x*speed*dt,0,stick.y*speed*dt)
    end
end
)lua";
    kix::LuaRuntime lua;
    kix::SceneDocument document;
    std::string error;
    if(!lua.loadScene(sceneSource,document,&error)||!lua.loadScript(gameScript,&error)) {
        std::cerr<<"Lua startup failed: "<<error<<'\n';
        return 1;
    }
    lua.update(1.0f/60.0f,document,0,0.5f,-0.25f,true,0.0f,0.0f,&error);
    std::cout<<"Lua scene loaded: "<<document.name<<", objects="<<document.objects.size()<<'\n';
    std::cout<<"Lua save size: "<<kix::LuaRuntime::serializeScene(document).size()<<" bytes\n";
    return 0;
}
