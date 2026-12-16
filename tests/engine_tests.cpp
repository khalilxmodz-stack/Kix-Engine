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
    int updates=0;
    first.root().addChild(std::make_unique<CountingNode>(updates));
    engine.update(1.0f/60.0f); CHECK(updates==1);
    CHECK(engine.setActiveScene("Second"));
    engine.update(1.0f/60.0f); CHECK(updates==1);
    CHECK(!engine.setActiveScene("Missing"));
}
void testKixScript() {
    const std::string source=
        "# easy scene file\n"
        "scene \"Demo World\"\n"
        "cube \"Player Cube\"\n"
        "position 1 2 -3\n"
        "rotation 10 20 30\n"
        "scale 2 2 2\n"
        "color 0.2 0.6 1.0\n"
        "spin true\n"
        "end\n"
        "cube Floor\n"
        "position 0 -2 0\n"
        "end\n";
    kix::SceneDocument scene;
    std::string error;
    CHECK(kix::KixScript::parse(source,scene,&error));
    CHECK(scene.name=="Demo World"); CHECK(scene.objects.size()==2U); CHECK(scene.cubes.size()==2U);
    CHECK(scene.objects[0].name=="Player Cube"); CHECK(near(scene.objects[0].position.y,2));
    CHECK(scene.objects[0].spin); CHECK(scene.objects[1].name=="Floor");
    const auto count=scene.objects.size();
    CHECK(!kix::KixScript::parse("scene Bad\ncube Broken\nscale 0 1 1\nend\n",scene,&error));
    CHECK(!error.empty()); CHECK(scene.objects.size()==count);
    CHECK(!kix::KixScript::parse("scene Bad\ncube X\nunknown 1\nend\n",scene,&error));
}
void testAdvancedKixScript() {
    const std::string source=
        "scene \"Shapes\"\n"
        "camera_position 0 4 10\n"
        "camera_target 0 0 0\n"
        "keymap 0 KEY_A 0.65 0.72\n"
        "input_script\n"
        "jump_force = 0.25\n"
        "if key.map(KEY_A):\n"
        "    y -= jump_force\n"
        "end_input_script\n"
        "sphere \"Animated Ball\"\n"
        "position 1 2 3\n"
        "move 0 0.5 0\n"
        "rotate_speed 0 90 0\n"
        "material 0.2 0.8\n"
        "color 0.4 0.5 0.6\n"
        "collision true\n"
        "end\n"
        "plane Ground\nscale 5 1 5\nend\n"
        "cylinder Pillar\nend\n";
    kix::SceneDocument scene;
    std::string error;
    CHECK(kix::KixScript::parse(source,scene,&error));
    CHECK(scene.objects.size()==3U);
    CHECK(scene.objects[0].type==kix::PrimitiveType::Sphere);
    CHECK(scene.objects[1].type==kix::PrimitiveType::Plane);
    CHECK(scene.objects[2].type==kix::PrimitiveType::Cylinder);
    CHECK(near(scene.objects[0].movePerSecond.y,0.5f));
    CHECK(near(scene.objects[0].rotatePerSecondDegrees.y,90.0f));
    CHECK(near(scene.objects[0].material.roughness,0.2f));
    CHECK(near(scene.objects[0].material.metallic,0.8f));
    CHECK(scene.objects[0].collisionEnabled);
    CHECK(scene.keyMap[0].keyName=="KEY_A");
    CHECK(near(scene.keyMap[0].x,0.65f));
    CHECK(scene.inputScript.find("if key.map(KEY_A):")!=std::string::npos);
    std::array<bool,16> keysDown{};
    keysDown[0]=true;
    std::unordered_map<std::string,float> scriptVariables;
    kix::KixScript::runInputScript(scene,0,keysDown,scriptVariables);
    CHECK(near(scene.objects[0].position.y,1.75f));
    CHECK(near(scene.camera.position().z,10.0f));
    const std::string saved=kix::KixScript::serialize(scene);
    kix::SceneDocument restored;
    CHECK(kix::KixScript::parse(saved,restored,&error));
    CHECK(restored.objects.size()==scene.objects.size());
    CHECK(restored.objects[0].name=="Animated Ball");
    CHECK(near(restored.objects[0].scale.x,scene.objects[0].scale.x));
    CHECK(near(restored.objects[0].rotationDegrees.z,scene.objects[0].rotationDegrees.z));
    CHECK(near(restored.objects[0].material.baseColor.y,scene.objects[0].material.baseColor.y));
    CHECK(near(restored.objects[0].material.metallic,scene.objects[0].material.metallic));
    CHECK(restored.objects[0].collisionEnabled);
    CHECK(restored.keyMap[0].keyName=="KEY_A");
    CHECK(near(restored.keyMap[0].x,0.65f));
    CHECK(restored.inputScript.find("jump_force = 0.25")!=std::string::npos);
    CHECK(near(restored.objects[0].movePerSecond.y,0.5f));
    CHECK(near(restored.camera.position().y,4.0f));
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
    testKixScript(); testAdvancedKixScript(); testGravityPhysics(); testActiveCollision(); testInvalidArguments();
    if(failures) { std::cerr<<failures<<" test(s) failed.\n"; return 1; }
    std::cout<<"All Kix Engine tests passed.\n";
    return 0;
}
