#include <kix/Kix.hpp>
#include <kix/physics/PhysicsWorld.hpp>
#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
int failures=0;
void check(bool ok,const char* expr,int line) {
    if(!ok) { ++failures; std::cerr<<"FAIL at line "<<line<<": "<<expr<<'\n'; }
}
#define CHECK(x) check((x),#x,__LINE__)
bool near(float a,float b,float e=1.0e-4f) { return std::abs(a-b)<=e; }

class CountingNode final:public kix::Node {
public:
    explicit CountingNode(int& n):Node("Counter"),count(n){}
protected:
    void onUpdate(float) override { ++count; }
private:
    int& count;
};

void testMath() {
    const auto forward=kix::Vector3::cross({1,0,0},{0,1,0});
    CHECK(near(forward.z,1.0f));
    const auto q=kix::Quaternion::fromAxisAngle({0,0,1},1.57079632679f);
    const auto rotated=q.rotate({1,0,0});
    CHECK(near(rotated.x,0)); CHECK(near(rotated.y,1));
    kix::Transform t;
    t.setPosition({1,2,3}); t.setRotation(q); t.setScale({2,2,2});
    const auto point=t.localMatrix().transformPoint({1,0,0});
    CHECK(near(point.x,1)); CHECK(near(point.y,4)); CHECK(near(point.z,3));
    CHECK(t.localMatrix().data()!=nullptr);
}
void testCamera() {
    kix::Camera3D camera;
    const auto origin=camera.viewMatrix().transformPoint({});
    CHECK(near(origin.x,0.0f));
    CHECK(near(origin.y,0.0f));
    CHECK(origin.z<0.0f);
    const float before=(camera.position()-camera.target()).length();
    camera.orbit(0.5f,0.2f);
    CHECK(near((camera.position()-camera.target()).length(),before));
    camera.zoom(-0.2f);
    CHECK((camera.position()-camera.target()).length()<before);
    const auto moved=camera.position();
    camera.pan(1.0f,0.0f);
    CHECK((camera.position()-moved).length()>0.9f);
}
void testMeshes() {
    const auto cube=kix::MeshFactory::cube();
    const auto sphere=kix::MeshFactory::sphere(16,8);
    const auto plane=kix::MeshFactory::plane();
    const auto cylinder=kix::MeshFactory::cylinder(16);
    CHECK(cube.valid()); CHECK(cube.vertices.size()==24U); CHECK(cube.indices.size()==36U);
    CHECK(sphere.valid()); CHECK(sphere.vertices.size()==153U); CHECK(sphere.indices.size()==768U);
    CHECK(plane.valid()); CHECK(plane.vertices.size()==4U); CHECK(plane.indices.size()==6U);
    CHECK(cylinder.valid()); CHECK(cylinder.indices.size()==16U*12U);
    for(const auto& vertex:sphere.vertices)
        CHECK(near(vertex.normal.length(),1.0f,1.0e-3f));
}
void testGraph() {
    kix::Node root("Root");
    auto parent=std::make_unique<kix::Node>("Parent");
    parent->transform().setPosition({1,0,0});
    auto& p=root.addChild(std::move(parent));
    auto child=std::make_unique<kix::Node>("Child");
    child->transform().setPosition({0,2,0});
    auto& c=p.addChild(std::move(child));
    CHECK(c.parent()==&p); CHECK(root.findChild("Child")==&c); CHECK(root.childCount()==1U);
    const auto world=c.worldMatrix().transformPoint({});
    CHECK(near(world.x,1)); CHECK(near(world.y,2));
    auto detached=p.removeChild(c);
    CHECK(detached!=nullptr); CHECK(detached->parent()==nullptr); CHECK(p.childCount()==0U);
}
void testEngine() {
    kix::Engine engine;
    auto& first=engine.createScene("First");
    engine.createScene("Second");
    CHECK(engine.sceneCount()==2U); CHECK(engine.activeScene()==&first);
    kix::SceneObjectSpec object;
    object.name="Stable Object";
    CHECK(first.addObject(object));
    CHECK(first.objects.size()==1U);
    const auto stableId=first.objects.front().id;
    CHECK(stableId!=kix::invalidSceneObjectId);
    CHECK(first.findObject(stableId)!=nullptr);
    engine.update(1.0f/60.0f);
    CHECK(engine.setActiveScene("Second"));
    engine.update(1.0f/60.0f);
    CHECK(!engine.setActiveScene("Missing"));
    kix::SceneDocument hierarchy;
    kix::SceneObjectSpec parent;
    parent.id=90;
    CHECK(hierarchy.addObject(parent));
    kix::SceneObjectSpec child;
    child.parentId=90;
    CHECK(hierarchy.addObject(child));
    CHECK(hierarchy.objects[1].id!=90);
    CHECK(hierarchy.hasValidHierarchy());
    kix::SceneDocument cyclic;
    kix::SceneObjectSpec a,b;
    a.id=1; a.parentId=2;
    b.id=2; b.parentId=1;
    CHECK(cyclic.addObject(a)); CHECK(cyclic.addObject(b));
    CHECK(!cyclic.hasValidHierarchy());
}
void testLegacyImport() {
    const std::string source=
        "# KixScript 0.7\nscene \"Legacy World\"\ncamera_position 0 4 10\n"
        "camera_target 0 0 0\ncube \"Old Player\"\nposition 1 2 3\n"
        "scale 1.5 1.5 1.5\ncolor 0.2 0.4 0.8\nmaterial 0.2 0.5\n"
        "collision true\nend\ninput_script\nold = true\nend_input_script\n";
    kix::SceneDocument scene;
    std::string error;
    CHECK(kix::LegacySceneImporter::import07Scene(source,scene,&error));
    CHECK(scene.name=="Legacy World");
    CHECK(scene.objects.size()==1U);
    CHECK(scene.objects[0].name=="Old Player");
    CHECK(near(scene.objects[0].position.y,2.0f));
    CHECK(scene.objects[0].collisionEnabled);
    CHECK(scene.objects[0].id!=kix::invalidSceneObjectId);
    CHECK(near(scene.camera.position().y,4.0f));
    CHECK(!kix::LegacySceneImporter::import07Scene("scene Bad\ncube X\nposition 1 2\nend\n",scene,&error));
}
void testLuaRuntime() {
    const std::string sceneSource=R"lua(
scene = {
  name = "Lua Test",
  skybox = false,
  camera = {position={x=0,y=4,z=10},target={x=0,y=0,z=0}},
  keymap = {{key="KEY_W",x=0.6,y=0.7}},
  objects = {
    {id=41,type="sphere",name="Lua Player",position={x=0,y=2,z=0},
     rotation={x=1,y=2,z=3},scale={x=1.5,y=1.5,z=1.5},
     color={x=0.2,y=0.5,z=0.8},roughness=0.25,metallic=0.7,
     collision=true,texture="checker"},
    {id=42,parent=41,type="plane",name="Floor",position={x=0,y=-1,z=0}}
  }
}
)lua";
    const std::string gameScript=R"lua(
local speed=2.0
function update(dt)
    if Joystick.left.active then
        Kix.move_selected(Joystick.left.x*speed*dt,0,-Joystick.left.y*speed*dt)
    end
    if Input.is_down("KEY_W") then
        Kix.set_selected_texture("stone")
    end
end
)lua";
    kix::LuaRuntime lua;
    kix::SceneDocument scene;
    std::string error;
    CHECK(lua.loadScene(sceneSource,scene,&error));
    CHECK(scene.name=="Lua Test");
    CHECK(!scene.skyboxEnabled);
    CHECK(scene.objects.size()==2U);
    CHECK(scene.objects[0].type==kix::PrimitiveType::Sphere);
    CHECK(scene.objects[0].name=="Lua Player");
    CHECK(scene.objects[0].id==41U);
    CHECK(scene.objects[1].parentId==41U);
    CHECK(scene.hasValidHierarchy());
    CHECK(near(scene.objects[0].rotationDegrees.z,3.0f));
    CHECK(near(scene.objects[0].material.roughness,0.25f));
    CHECK(near(scene.objects[0].material.metallic,0.7f));
    CHECK(scene.objects[0].collisionEnabled);
    CHECK(scene.objects[0].textureName=="checker");
    CHECK(lua.loadScript(gameScript,&error));
    std::array<bool,16> keys{};
    CHECK(lua.update(0.5f,scene,0,1.0f,0.0f,true,keys,&error));
    CHECK(near(scene.objects[0].position.x,0.2f));
    keys[0]=true;
    CHECK(lua.update(0.1f,scene,0,0.0f,0.0f,false,keys,&error));
    CHECK(scene.objects[0].textureName=="stone");
    const std::string saved=kix::LuaRuntime::serializeScene(scene);
    kix::LuaRuntime restoredLua;
    kix::SceneDocument restored;
    CHECK(restoredLua.loadScene(saved,restored,&error));
    CHECK(restored.objects.size()==2U);
    CHECK(restored.objects[0].name=="Lua Player");
    CHECK(restored.objects[0].id==scene.objects[0].id);
    CHECK(restored.objects[1].parentId==scene.objects[1].parentId);
    CHECK(restored.objects[0].textureName=="stone");
    CHECK(near(restored.objects[0].position.x,0.2f));
    CHECK(!restored.skyboxEnabled);
    CHECK(!lua.loadScript("function update(\n",&error));
    CHECK(!error.empty());
    kix::LuaRuntime invalidLua;
    kix::SceneDocument invalidScene;
    CHECK(!invalidLua.loadScene("scene={objects={{position={x=0/0,y=0,z=0}}}}",invalidScene,&error));
    CHECK(error.find("position")!=std::string::npos);
}
void testGravityPhysics() {
    kix::SceneDocument scene;
    kix::SceneObjectSpec falling;
    falling.name="Falling Cube";falling.position={0.0f,4.0f,0.0f};
    scene.objects.push_back(falling);
    kix::SceneObjectSpec plane;
    plane.type=kix::PrimitiveType::Plane;plane.position={0.0f,-1.0f,0.0f};
    scene.objects.push_back(plane);
    std::vector<kix::Vector3> velocities;
    kix::PhysicsWorld::step(scene,velocities,0.5f,-1.0f);
    CHECK(velocities.size()==2U);CHECK(scene.objects[0].position.y<4.0f);
    for(int i=0;i<240;++i)kix::PhysicsWorld::step(scene,velocities,1.0f/60.0f,-1.0f);
    CHECK(near(scene.objects[0].position.y,0.0f,1.0e-3f));
    CHECK(near(velocities[0].y,0.0f,1.0e-3f));
    CHECK(near(scene.objects[1].position.y,-1.0f));
}

void testActiveCollision() {
    kix::SceneDocument scene;
    kix::SceneObjectSpec left,right;
    left.position={0.0f,4.0f,0.0f};
    right.position={0.6f,4.0f,0.0f};
    left.scale={0.5f,0.5f,0.5f};
    right.scale={0.5f,0.5f,0.5f};
    left.collisionEnabled=true;
    right.collisionEnabled=true;
    scene.objects={left,right};
    std::vector<kix::Vector3> velocities;
    kix::PhysicsWorld::step(scene,velocities,1.0f/60.0f,-100.0f);
    CHECK(scene.objects[1].position.x-scene.objects[0].position.x>=0.999f);
}

void testInvalidArguments() {
    bool threw=false;
    try { (void)kix::Quaternion::fromAxisAngle({},1.0f); }
    catch(const std::invalid_argument&) { threw=true; }
    CHECK(threw);
    threw=false;
    try { (void)kix::Matrix4::perspective(1.0f,0.0f,0.1f,100.0f); }
    catch(const std::invalid_argument&) { threw=true; }
    CHECK(threw);
}
}
int main() {
    testMath(); testCamera(); testMeshes(); testGraph(); testEngine();
    testLegacyImport(); testLuaRuntime(); testGravityPhysics(); testActiveCollision(); testInvalidArguments();
    if(failures) { std::cerr<<failures<<" test(s) failed.\n"; return 1; }
    std::cout<<"All Kix Engine tests passed.\n";
    return 0;
}
