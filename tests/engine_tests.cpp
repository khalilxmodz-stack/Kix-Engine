#include <kix/Kix.hpp>
#include <kix/physics/PhysicsWorld.hpp>
#include <kix/assets/ModelImporter.hpp>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <cstdint>
#include <array>
#include <cmath>
#include <limits>
#include <algorithm>
#include <functional>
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
  objects = {
    {id=41,type="sphere",name="Lua Player",position={x=0,y=2,z=0},
     rotation={x=1,y=2,z=3},scale={x=1.5,y=1.5,z=1.5},
     color={x=0.2,y=0.5,z=0.8},roughness=0.25,metallic=0.7,
     collision=true,vehicle=true,npc=true,texture="checker",model="models/car.glb",
     body={type="dynamic",shape="sphere",radius=0.55,height=1.2,mass=850,friction=0.8,restitution=0.2,
           linear_damping=0.1,angular_damping=0.2,angular_velocity={x=0.1,y=0,z=0},
           gravity_scale=1.0,use_gravity=true,collider_half_extents={x=0.7,y=0.8,z=0.9}}},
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
    if VehicleControls.brake > 0 then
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
    CHECK(scene.objects[0].modelPath=="models/car.glb");
    CHECK(scene.objects[0].vehicleEnabled);
    CHECK(scene.objects[0].npcEnabled);
    CHECK(near(scene.objects[0].colliderHalfExtents.x,0.7f));
    CHECK(near(scene.objects[0].rigidBody.mass,850.0f));
    CHECK(near(scene.objects[0].rigidBody.friction,0.8f));
    CHECK(near(scene.objects[0].rigidBody.restitution,0.2f));
    CHECK(scene.objects[0].rigidBody.shape==kix::CollisionShape::Sphere);
    CHECK(near(scene.objects[0].rigidBody.colliderRadius,0.55f));
    CHECK(near(scene.objects[0].rigidBody.angularDamping,0.2f));
    CHECK(lua.loadScript(gameScript,&error));
    CHECK(lua.update(0.5f,scene,0,1.0f,0.0f,true,0.0f,0.0f,&error));
    CHECK(near(scene.objects[0].position.x,0.2f));
    CHECK(lua.update(0.1f,scene,0,0.0f,0.0f,false,0.0f,1.0f,&error));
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
    CHECK(restored.objects[0].modelPath=="models/car.glb");
    CHECK(restored.objects[0].vehicleEnabled);
    CHECK(restored.objects[0].npcEnabled);
    CHECK(near(restored.objects[0].colliderHalfExtents.z,0.9f));
    CHECK(near(restored.objects[0].rigidBody.mass,850.0f));
    CHECK(near(restored.objects[0].rigidBody.friction,0.8f));
    CHECK(near(restored.objects[0].rigidBody.restitution,0.2f));
    CHECK(restored.objects[0].rigidBody.shape==kix::CollisionShape::Sphere);
    CHECK(near(restored.objects[0].rigidBody.colliderRadius,0.55f));
    CHECK(near(restored.objects[0].rigidBody.angularDamping,0.2f));
    CHECK(near(restored.objects[0].position.x,0.2f));
    CHECK(!restored.skyboxEnabled);
    CHECK(saved.find("keymap")==std::string::npos);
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


std::vector<std::uint8_t> decodeTestBase64(const std::string& input) {
    const std::string alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::vector<std::uint8_t> result;
    unsigned int accumulator=0;
    int bits=0;
    for(char c:input) {
        if(c=='=')break;
        const auto position=alphabet.find(c);
        if(position==std::string::npos)continue;
        accumulator=(accumulator<<6U)|static_cast<unsigned int>(position);
        bits+=6;
        if(bits>=8) {
            bits-=8;
            result.push_back(static_cast<std::uint8_t>((accumulator>>bits)&0xffU));
        }
    }
    return result;
}

void testModelImporters() {
    const auto directory=std::filesystem::temp_directory_path()/"kix_engine_import_tests";
    std::filesystem::create_directories(directory);
    std::string error;

    const auto objPath=directory/"triangle.obj";
    {
        std::ofstream obj(objPath);
        obj << "o Triangle\n"
               "v 0 0 0\nv 1 0 0\nv 0 1 0\n"
               "vt 0 0\nvt 1 0\nvt 0 1\n"
               "vn 0 0 1\n"
               "f 1/1/1 2/2/1 3/3/1\n";
    }
    kix::ImportedModel objModel;
    CHECK(kix::ModelImporter::load(objPath.string(),objModel,&error));
    CHECK(objModel.primitives.size()==1U);
    CHECK(objModel.primitives[0].mesh.vertices.size()==3U);
    CHECK(objModel.primitives[0].mesh.indices.size()==3U);
    CHECK(near(objModel.primitives[0].mesh.vertices[2].v,1.0f));

    const auto binPath=directory/"triangle.bin";
    {
        const float positions[]={0,0,0, 1,0,0, 0,1,0};
        const std::uint16_t indices[]={0,1,2};
        std::ofstream binary(binPath,std::ios::binary);
        binary.write(reinterpret_cast<const char*>(positions),sizeof(positions));
        binary.write(reinterpret_cast<const char*>(indices),sizeof(indices));
    }
    const auto gltfPath=directory/"triangle.gltf";
    {
        std::ofstream gltf(gltfPath);
        gltf << R"json({
          "asset":{"version":"2.0","generator":"Kix importer test"},
          "buffers":[{"uri":"triangle.bin","byteLength":42}],
          "bufferViews":[
            {"buffer":0,"byteOffset":0,"byteLength":36,"target":34962},
            {"buffer":0,"byteOffset":36,"byteLength":6,"target":34963}
          ],
          "accessors":[
            {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3",
             "min":[0,0,0],"max":[1,1,0]},
            {"bufferView":1,"componentType":5123,"count":3,"type":"SCALAR"}
          ],
          "meshes":[{"primitives":[{"attributes":{"POSITION":0},"indices":1,"mode":4}]}],
          "nodes":[{"mesh":0}],
          "scenes":[{"nodes":[0]}],
          "scene":0
        })json";
    }
    kix::ImportedModel gltfModel;
    CHECK(kix::ModelImporter::load(gltfPath.string(),gltfModel,&error));
    CHECK(gltfModel.primitives.size()==1U);
    CHECK(gltfModel.primitives[0].mesh.vertices.size()==3U);
    CHECK(gltfModel.primitives[0].mesh.indices.size()==3U);

    const auto pngPath=directory/"pixel.png";
    const auto png=decodeTestBase64("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII=");
    {
        std::ofstream image(pngPath,std::ios::binary);
        image.write(reinterpret_cast<const char*>(png.data()),static_cast<std::streamsize>(png.size()));
    }
    kix::ImportedImage decoded;
    CHECK(kix::ModelImporter::loadImage(pngPath.string(),decoded,&error));
    CHECK(decoded.width==1&&decoded.height==1);
    CHECK(decoded.rgba.size()==4U);

    // Verify the newly bundled Offroad Car is imported with its diffuse textures and
    // normalized dimensions, including the required KHR specular/glossiness material extension.
    const std::filesystem::path newCarPath("../bomb/new_car/scene.gltf");
    CHECK(std::filesystem::is_regular_file(newCarPath));
    if(std::filesystem::is_regular_file(newCarPath)) {
        kix::ImportedModel newCar;
        const bool newCarLoaded=kix::ModelImporter::load(newCarPath.string(),newCar,&error);
        CHECK(newCarLoaded);
        if(newCarLoaded) {
            CHECK(!newCar.primitives.empty());
            CHECK(newCar.primitives.size()<=64U);
            CHECK(newCar.materials.size()==48U);
            CHECK(newCar.images.size()==34U);
            std::array<std::size_t,4> wheelPrimitiveCounts{};
            std::size_t steeringWheelPrimitives=0U;
            for(const auto& primitive:newCar.primitives)if(primitive.vehicleWheelIndex>=0) {
                CHECK(primitive.vehicleWheelIndex<4);
                if(primitive.vehicleWheelIndex>=0&&primitive.vehicleWheelIndex<4)
                    ++wheelPrimitiveCounts[static_cast<std::size_t>(primitive.vehicleWheelIndex)];
                if(primitive.vehicleSteeringWheel)++steeringWheelPrimitives;
            }
            for(const auto count:wheelPrimitiveCounts)CHECK(count==3U);
            CHECK(steeringWheelPrimitives==6U);
            const auto texturedMaterials=static_cast<std::size_t>(std::count_if(
                newCar.materials.begin(),newCar.materials.end(),[](const kix::ImportedMaterial& m) {
                    return m.baseColorImage>=0;
                }));
            const auto decodedImages=static_cast<std::size_t>(std::count_if(
                newCar.images.begin(),newCar.images.end(),[](const kix::ImportedImage& image) {
                    return image.width>0&&image.height>0&&!image.rgba.empty();
                }));
            CHECK(texturedMaterials>=30U);
            CHECK(decodedImages>=25U);
            std::vector<kix::Matrix4> importedNodeWorld(newCar.nodes.size(),kix::Matrix4::identity());
            std::vector<unsigned char> nodeState(newCar.nodes.size(),0U);
            std::function<void(std::size_t)> buildImportedWorld=[&](std::size_t index) {
                if(index>=newCar.nodes.size()||nodeState[index]==2U)return;
                if(nodeState[index]==1U)return;
                nodeState[index]=1U;
                const int parent=newCar.nodes[index].parentIndex;
                if(parent>=0&&static_cast<std::size_t>(parent)<newCar.nodes.size()) {
                    buildImportedWorld(static_cast<std::size_t>(parent));
                    importedNodeWorld[index]=importedNodeWorld[static_cast<std::size_t>(parent)]*
                                              newCar.nodes[index].matrix;
                } else importedNodeWorld[index]=newCar.nodes[index].matrix;
                nodeState[index]=2U;
            };
            for(std::size_t i=0;i<newCar.nodes.size();++i)buildImportedWorld(i);
            kix::Vector3 low{std::numeric_limits<float>::max(),std::numeric_limits<float>::max(),
                             std::numeric_limits<float>::max()};
            kix::Vector3 high{-std::numeric_limits<float>::max(),-std::numeric_limits<float>::max(),
                              -std::numeric_limits<float>::max()};
            for(const auto& primitive:newCar.primitives) {
                const kix::Matrix4 node=primitive.nodeIndex>=0&&
                    static_cast<std::size_t>(primitive.nodeIndex)<importedNodeWorld.size()
                    ?importedNodeWorld[static_cast<std::size_t>(primitive.nodeIndex)]
                    :kix::Matrix4::identity();
                for(const auto& vertex:primitive.mesh.vertices) {
                    const kix::Vector3 p=newCar.modelTransform.transformPoint(node.transformPoint(vertex.position));
                    low.x=std::min(low.x,p.x);low.y=std::min(low.y,p.y);low.z=std::min(low.z,p.z);
                    high.x=std::max(high.x,p.x);high.y=std::max(high.y,p.y);high.z=std::max(high.z,p.z);
                }
            }
            CHECK(high.x-low.x>1.6f);
            CHECK(high.y-low.y>1.5f);
            CHECK(high.z-low.z>2.8f);
            CHECK(std::abs(low.x+high.x)<0.02f);
            CHECK(std::abs(low.z+high.z)<0.02f);
        }
    }

    // Verify the bundled BMW no longer expands into thousands of GPU-sized submeshes.
    const std::filesystem::path bundledCar("../bomb/2023_bmw_m3_touring/scene.gltf");
    if(std::filesystem::is_regular_file(bundledCar)) {
        kix::ImportedModel car;
        const bool carLoaded=kix::ModelImporter::load(bundledCar.string(),car,&error);
        CHECK(carLoaded);
        if(carLoaded) {
            CHECK(car.primitives.size()<=64U);
            CHECK(car.primitives.size()<1287U);
            CHECK(car.images.size()==32U);
            CHECK(car.materials.size()>=10U);
        }
    }
    std::filesystem::remove_all(directory);
}

void testRigidBodyResponse() {
    kix::SceneDocument scene;
    kix::SceneObjectSpec wall,box;
    wall.name="Static Wall";
    wall.position={0.0f,0.0f,0.0f};
    wall.scale={0.5f,0.5f,0.5f};
    wall.collisionEnabled=true;
    wall.rigidBody.type=kix::RigidBodyType::Static;
    box.name="Bouncing Box";
    box.position={0.8f,0.0f,0.0f};
    box.scale={0.5f,0.5f,0.5f};
    box.collisionEnabled=true;
    box.rigidBody.restitution=0.8f;
    CHECK(scene.addObject(wall));
    CHECK(scene.addObject(box));
    std::vector<kix::Vector3> velocities(2);
    velocities[1].x=-4.0f;
    kix::PhysicsWorld::step(scene,velocities,1.0f/60.0f,-100.0f);
    CHECK(scene.objects[1].position.x-scene.objects[0].position.x>=0.999f);
    CHECK(velocities[1].x>0.0f);
}

void testCharacterController() {
    kix::SceneDocument scene;
    kix::SceneObjectSpec character,obstacle;
    character.name="Player";
    character.position={0.0f,-0.1f,0.0f};
    character.rigidBody.type=kix::RigidBodyType::Kinematic;
    CHECK(scene.addObject(character));
    obstacle.name="Wall";
    obstacle.position={1.0f,-0.1f,0.0f};
    obstacle.scale={0.5f,0.5f,0.5f};
    obstacle.collisionEnabled=true;
    obstacle.rigidBody.type=kix::RigidBodyType::Static;
    CHECK(scene.addObject(obstacle));
    kix::CharacterController controller;
    for(int i=0;i<5;++i)
        CHECK(controller.move(scene,scene.objects[0].id,{1.0f,0.0f,0.0f},0.1f,-1.0f));
    CHECK(scene.objects[0].position.x<=0.13f);
    CHECK(controller.grounded());
}


void testThreeDimensionalCollisionShapes() {
    kix::SceneDocument scene;
    kix::SceneObjectSpec sphere,box;
    sphere.name="Sphere";sphere.rigidBody.shape=kix::CollisionShape::Sphere;
    sphere.rigidBody.colliderRadius=0.6f;sphere.position={0.8f,3.0f,0.0f};
    sphere.collisionEnabled=true;
    box.name="Rotated Box";box.position={0.0f,3.0f,0.0f};box.scale={1.0f,0.5f,0.5f};
    box.rotationDegrees.y=35.0f;box.collisionEnabled=true;
    box.rigidBody.type=kix::RigidBodyType::Static;
    CHECK(scene.addObject(sphere));CHECK(scene.addObject(box));
    std::vector<kix::Vector3> velocities(2);
    kix::PhysicsWorld::step(scene,velocities,1.0f/60.0f,-100.0f);
    CHECK((scene.objects[0].position-scene.objects[1].position).length()>0.6f);

    kix::SceneDocument angular;
    kix::SceneObjectSpec moving,wall;
    moving.position={0.0f,2.0f,0.0f};moving.collisionEnabled=true;
    wall.position={1.0f,2.5f,0.0f};wall.scale={0.5f,2.0f,2.0f};
    wall.rigidBody.type=kix::RigidBodyType::Static;wall.collisionEnabled=true;
    CHECK(angular.addObject(moving));CHECK(angular.addObject(wall));
    std::vector<kix::Vector3> v(2);v[0]={5.0f,0.0f,0.0f};
    kix::PhysicsWorld::step(angular,v,1.0f/60.0f,-100.0f);
    CHECK(angular.objects[0].rigidBody.angularVelocity.length()>0.001f);
}

void testFourWheelVehicleDynamics() {
    kix::SceneDocument scene;kix::SceneObjectSpec chassis;
    chassis.name="Vehicle";chassis.position={-0.15f,-0.24f,0.0f};chassis.collisionEnabled=true;
    chassis.scale={0.9f,0.35f,1.8f};chassis.rigidBody.type=kix::RigidBodyType::Dynamic;
    CHECK(scene.addObject(chassis));
    kix::VehicleDynamics vehicle;kix::VehicleState state;kix::VehicleInput input;input.throttle=1.0f;
    for(int i=0;i<180;++i)CHECK(vehicle.step(scene,scene.objects[0].id,input,state,1.0f/60.0f,-1.0f));
    CHECK(state.suspensionInitialized);
    CHECK(state.linearVelocity.z<0.0f);
    CHECK(state.gear>=1&&state.gear<=6);
    CHECK(state.engineRpm>=850.0f&&state.engineRpm<=6200.0f);
    CHECK(state.wheelRadius>0.0f&&state.suspensionRestLength>0.0f);
    CHECK(scene.objects[0].vehicleEnabled);
    input.throttle=0.0f;input.brake=1.0f;
    const float beforeForwardSpeed=std::abs(state.linearVelocity.z);
    for(int i=0;i<60;++i)CHECK(vehicle.step(scene,scene.objects[0].id,input,state,1.0f/60.0f,-1.0f));
    // Braking is tested on forward speed; suspension bounce must not inflate this reading.
    CHECK(std::abs(state.linearVelocity.z)<beforeForwardSpeed);

    // Repeated steering at speed must not roll or pitch the chassis past its limit.
    input.brake=0.0f;
    input.throttle=0.65f;
    for(int i=0;i<600;++i) {
        input.steering=(i%120<60)?1.0f:-1.0f;
        CHECK(vehicle.step(scene,scene.objects[0].id,input,state,1.0f/60.0f,-1.0f));
        CHECK(std::abs(scene.objects[0].rotationDegrees.x)<=28.1f);
        CHECK(std::abs(scene.objects[0].rotationDegrees.z)<=28.1f);
    }

    // A heavy truck parked on a flat road must settle instead of bouncing
    // indefinitely because the shock absorber pumps energy into the chassis.
    kix::SceneDocument parkedScene;
    kix::SceneObjectSpec flatRoad;
    flatRoad.name="Flat Suspension Test Road";
    flatRoad.position={0.0f,-0.08f,0.0f};
    flatRoad.scale={12.0f,0.16f,40.0f};
    flatRoad.collisionEnabled=true;
    flatRoad.rigidBody.type=kix::RigidBodyType::Static;
    flatRoad.rigidBody.shape=kix::CollisionShape::Box;
    flatRoad.rigidBody.friction=1.0f;
    CHECK(parkedScene.addObject(flatRoad));
    kix::SceneObjectSpec heavyTruck;
    heavyTruck.name="Parked Heavy Truck";
    heavyTruck.position={0.0f,1.58f,0.0f};
    heavyTruck.colliderHalfExtents={1.28f,0.60f,2.12f};
    heavyTruck.rigidBody.type=kix::RigidBodyType::Dynamic;
    heavyTruck.rigidBody.shape=kix::CollisionShape::Box;
    heavyTruck.rigidBody.mass=2400.0f;
    heavyTruck.rigidBody.useGravity=true;
    heavyTruck.rigidBody.continuousCollision=false;
    heavyTruck.vehicleEnabled=true;
    heavyTruck.collisionEnabled=true;
    CHECK(parkedScene.addObject(heavyTruck));
    kix::VehicleConfig stableConfig;
    stableConfig.mass=2400.0f;
    stableConfig.wheelRadius=0.72f;
    stableConfig.suspensionRestLength=0.48f;
    stableConfig.suspensionTravel=0.42f;
    stableConfig.springStrength=24500.0f;
    stableConfig.damperStrength=6800.0f;
    stableConfig.antiRollStrength=7600.0f;
    stableConfig.bumpStopStrength=82000.0f;
    stableConfig.maxBodyTiltDegrees=38.0f;
    stableConfig.wheelOffsets={{
        {-1.30f,-0.50f,-1.64f},{1.30f,-0.50f,-1.64f},
        {-1.30f,-0.50f,1.64f},{1.30f,-0.50f,1.64f}}};
    kix::VehicleDynamics stableVehicle(stableConfig);
    kix::VehicleState parkedState;
    kix::VehicleInput noInput;
    float highestParkedY=parkedScene.objects[1].position.y;
    for(int i=0;i<600;++i) {
        CHECK(stableVehicle.step(parkedScene,parkedScene.objects[1].id,noInput,
                                 parkedState,1.0f/60.0f,-1.0f));
        highestParkedY=std::max(highestParkedY,parkedScene.objects[1].position.y);
    }
    CHECK(parkedState.suspensionInitialized);
    CHECK(parkedScene.objects[1].position.y<1.95f);
    CHECK(highestParkedY<2.05f);
    CHECK(std::abs(parkedState.linearVelocity.y)<0.75f);
}


void testStaticTriangleRaycast() {
    kix::SceneDocument scene;
    kix::SceneObjectSpec road;
    road.name="Sloped Road";road.collisionEnabled=true;
    road.rigidBody.type=kix::RigidBodyType::Static;
    road.rigidBody.shape=kix::CollisionShape::TriangleMesh;
    CHECK(scene.addObject(road));
    kix::Mesh mesh;
    kix::Vertex a,b,c;
    a.position={-3.0f,0.0f,-3.0f};
    b.position={3.0f,1.0f,-3.0f};
    c.position={0.0f,0.5f,3.0f};
    mesh.vertices={a,b,c};mesh.indices={0,1,2};
    scene.objects[0].collisionMesh=kix::PhysicsWorld::buildTriangleMesh(mesh);
    CHECK(scene.objects[0].collisionMesh!=nullptr);
    kix::RaycastHit hit;
    CHECK(kix::PhysicsWorld::raycastStatic(scene,{0.0f,4.0f,0.0f},{0.0f,-1.0f,0.0f},8.0f,hit,-10.0f));
    CHECK(hit.objectId==scene.objects[0].id);
    CHECK(near(hit.point.y,0.5f,1.0e-2f));
    CHECK(hit.normal.y>0.0f);
}


void testDriveSurfaceRaycastFiltering() {
    kix::SceneDocument scene;
    kix::SceneObjectSpec steepPlane;
    steepPlane.name="Steep Non-Drivable Face";
    steepPlane.position={0.0f,1.0f,0.0f};
    steepPlane.rotationDegrees.z=80.0f;
    steepPlane.rigidBody.type=kix::RigidBodyType::Static;
    steepPlane.rigidBody.shape=kix::CollisionShape::Plane;
    steepPlane.collisionEnabled=true;
    CHECK(scene.addObject(steepPlane));
    kix::SceneObjectSpec road;
    road.name="Flat Drivable Road";
    road.position={0.0f,0.0f,0.0f};
    road.rigidBody.type=kix::RigidBodyType::Static;
    road.rigidBody.shape=kix::CollisionShape::Plane;
    road.collisionEnabled=true;
    CHECK(scene.addObject(road));

    kix::RaycastHit unrestricted,drivable;
    CHECK(kix::PhysicsWorld::raycastStatic(scene,{0.0f,2.0f,0.0f},{0.0f,-1.0f,0.0f},
                                           20.0f,unrestricted,-10.0f));
    CHECK(unrestricted.objectId==scene.objects[0].id);
    CHECK(kix::PhysicsWorld::raycastStatic(scene,{0.0f,2.0f,0.0f},{0.0f,-1.0f,0.0f},
                                           20.0f,drivable,-10.0f,0.55f));
    CHECK(drivable.objectId==scene.objects[1].id);
    CHECK(drivable.normal.y>0.99f);
}

void testCharacterStepAndSlopeConfiguration() {
    kix::SceneDocument scene;kix::SceneObjectSpec player,step;
    player.position={0.0f,-0.1f,0.0f};player.rigidBody.type=kix::RigidBodyType::Kinematic;
    CHECK(scene.addObject(player));
    step.name="Low Step";step.position={0.45f,-0.86f,0.0f};step.scale={0.35f,0.14f,1.0f};
    step.rigidBody.type=kix::RigidBodyType::Static;step.collisionEnabled=true;
    CHECK(scene.addObject(step));
    kix::CharacterController controller;
    for(int i=0;i<30;++i)CHECK(controller.move(scene,scene.objects[0].id,{1.0f,0.0f,0.0f},1.0f/60.0f,-1.0f));
    CHECK(scene.objects[0].position.x>0.4f);
    CHECK(controller.grounded());
}

void testGlbSkinImporterEndToEnd() {
    const auto directory=std::filesystem::temp_directory_path();
    const auto gltfPath=directory/"kix_skin_animation_test.gltf";
    const auto binPath=directory/"kix_skin_animation_test.bin";
    std::vector<std::uint8_t> binary;
    const auto append=[&](const void* data,std::size_t size) {
        const std::size_t offset=binary.size();
        const auto* bytes=static_cast<const std::uint8_t*>(data);
        binary.insert(binary.end(),bytes,bytes+size);
        return offset;
    };
    const auto align4=[&]() { while((binary.size()&3U)!=0U)binary.push_back(0U); };
    const float positions[9]={-0.5f,0.0f,0.0f, 0.5f,0.0f,0.0f, 0.0f,1.0f,0.0f};
    const std::uint16_t indices[3]={0,1,2};
    const std::uint16_t joints[12]={0,0,0,0, 0,0,0,0, 0,0,0,0};
    const float weights[12]={1,0,0,0, 1,0,0,0, 1,0,0,0};
    const float inverseBind[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    const float times[2]={0,1};
    const float translations[6]={0,0,0, 0,1,0};
    const std::size_t positionOffset=append(positions,sizeof(positions));align4();
    const std::size_t indexOffset=append(indices,sizeof(indices));align4();
    const std::size_t jointOffset=append(joints,sizeof(joints));align4();
    const std::size_t weightOffset=append(weights,sizeof(weights));align4();
    const std::size_t inverseOffset=append(inverseBind,sizeof(inverseBind));align4();
    const std::size_t timeOffset=append(times,sizeof(times));align4();
    const std::size_t translationOffset=append(translations,sizeof(translations));
    {
        std::ofstream out(binPath,std::ios::binary|std::ios::trunc);
        out.write(reinterpret_cast<const char*>(binary.data()),static_cast<std::streamsize>(binary.size()));
        CHECK(out.good());
    }
    const std::string json=
        "{\"asset\":{\"version\":\"2.0\"},"
        "\"buffers\":[{\"uri\":\"kix_skin_animation_test.bin\",\"byteLength\":"+std::to_string(binary.size())+"}],"
        "\"bufferViews\":["
        "{\"buffer\":0,\"byteOffset\":"+std::to_string(positionOffset)+",\"byteLength\":36,\"target\":34962},"
        "{\"buffer\":0,\"byteOffset\":"+std::to_string(indexOffset)+",\"byteLength\":6,\"target\":34963},"
        "{\"buffer\":0,\"byteOffset\":"+std::to_string(jointOffset)+",\"byteLength\":24,\"target\":34962},"
        "{\"buffer\":0,\"byteOffset\":"+std::to_string(weightOffset)+",\"byteLength\":48,\"target\":34962},"
        "{\"buffer\":0,\"byteOffset\":"+std::to_string(inverseOffset)+",\"byteLength\":64},"
        "{\"buffer\":0,\"byteOffset\":"+std::to_string(timeOffset)+",\"byteLength\":8},"
        "{\"buffer\":0,\"byteOffset\":"+std::to_string(translationOffset)+",\"byteLength\":24}],"
        "\"accessors\":["
        "{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
        "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"},"
        "{\"bufferView\":2,\"componentType\":5123,\"count\":3,\"type\":\"VEC4\"},"
        "{\"bufferView\":3,\"componentType\":5126,\"count\":3,\"type\":\"VEC4\"},"
        "{\"bufferView\":4,\"componentType\":5126,\"count\":1,\"type\":\"MAT4\"},"
        "{\"bufferView\":5,\"componentType\":5126,\"count\":2,\"type\":\"SCALAR\"},"
        "{\"bufferView\":6,\"componentType\":5126,\"count\":2,\"type\":\"VEC3\"}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"JOINTS_0\":2,\"WEIGHTS_0\":3},\"indices\":1}]}],"
        "\"nodes\":[{\"name\":\"RootJoint\"},{\"name\":\"SkinnedMesh\",\"mesh\":0,\"skin\":0}],"
        "\"skins\":[{\"name\":\"TestSkin\",\"joints\":[0],\"inverseBindMatrices\":4}],"
        "\"animations\":[{\"name\":\"Lift\",\"samplers\":[{\"input\":5,\"output\":6,\"interpolation\":\"LINEAR\"}],"
        "\"channels\":[{\"sampler\":0,\"target\":{\"node\":0,\"path\":\"translation\"}}]}],"
        "\"scenes\":[{\"nodes\":[0,1]}],\"scene\":0}";
    {
        std::ofstream out(gltfPath,std::ios::binary|std::ios::trunc);
        out<<json;
        CHECK(out.good());
    }
    kix::ImportedModel model;
    std::string error;
    const bool loaded=kix::ModelImporter::loadGLTF(gltfPath.string(),model,&error);
    CHECK(loaded);
    if(!loaded)std::cerr<<"Skin importer error: "<<error<<'\n';
    CHECK(model.nodes.size()==2U);
    CHECK(model.skins.size()==1U);
    CHECK(model.animations.size()==1U);
    CHECK(model.primitives.size()==1U);
    if(!model.primitives.empty()) {
        CHECK(model.primitives[0].nodeIndex==1);
        CHECK(model.primitives[0].skinIndex==0);
        CHECK(near(model.primitives[0].mesh.vertices[0].weights[0],1.0f));
        CHECK(near(model.primitives[0].mesh.vertices[0].joints[0],0.0f));
    }
    std::vector<kix::Matrix4> pose;
    CHECK(kix::evaluateAnimationPose(model,0U,0.5f,false,pose));
    if(!pose.empty())CHECK(near(pose[0].transformPoint({}).y,0.5f,1.0e-3f));
    std::filesystem::remove(gltfPath);
    std::filesystem::remove(binPath);
}

void testSkeletalAnimationPose() {
    kix::ImportedModel model;
    kix::ImportedNode root;root.name="Root";root.translation={0,0,0};
    kix::ImportedNode child;child.name="Arm";child.parentIndex=0;child.translation={0,1,0};
    model.nodes={root,child};
    kix::ImportedAnimation clip;clip.name="Walk";clip.duration=1.0f;
    kix::ImportedAnimationChannel translation;
    translation.nodeIndex=0;translation.target=kix::AnimationTarget::Translation;
    translation.interpolation=kix::AnimationInterpolation::CubicSpline;
    translation.components=3;translation.times={0.0f,1.0f};
    translation.values={0,0,0, 0,0,0, 2,0,0,  0,0,0, 2,0,0, 0,0,0};
    clip.channels.push_back(translation);
    kix::ImportedAnimationChannel rotation;
    rotation.nodeIndex=1;rotation.target=kix::AnimationTarget::Rotation;
    rotation.interpolation=kix::AnimationInterpolation::Linear;rotation.components=4;
    rotation.times={0.0f,1.0f};
    rotation.values={0,0,0,1,  0,0,1,0};
    clip.channels.push_back(rotation);
    model.animations.push_back(clip);
    std::vector<kix::Matrix4> pose;
    CHECK(kix::evaluateAnimationPose(model,0U,0.5f,false,pose));
    CHECK(pose.size()==2U);
    const kix::Vector3 rootPosition=pose[0].transformPoint({});
    CHECK(near(rootPosition.x,1.25f,1.0e-3f));
    const kix::Vector3 childPosition=pose[1].transformPoint({});
    CHECK(near(childPosition.x,1.25f,1.0e-3f));
    CHECK(near(childPosition.y,1.0f,1.0e-3f));
    const kix::Vector3 rotated=pose[1].transformDirection({1,0,0});
    CHECK(std::abs(rotated.x)<1.0e-3f);
    CHECK(std::abs(rotated.y)>0.99f);
    CHECK(kix::evaluateAnimationPose(model,0U,2.5f,true,pose));
    CHECK(near(pose[0].transformPoint({}).x,1.25f,1.0e-3f));

    kix::Matrix4 transform=kix::Matrix4::translation({2,3,4})*
        kix::Matrix4::rotation(kix::Quaternion::fromAxisAngle({0,1,0},0.7f))*
        kix::Matrix4::scaling({2,3,4});
    kix::Matrix4 inverse;
    CHECK(transform.inverse(inverse));
    const kix::Vector3 point{1.5f,-2.0f,0.25f};
    const kix::Vector3 restored=inverse.transformPoint(transform.transformPoint(point));
    CHECK(near(restored.x,point.x,1.0e-3f));
    CHECK(near(restored.y,point.y,1.0e-3f));
    CHECK(near(restored.z,point.z,1.0e-3f));
}

void testTriangleCityCollisionAndCcd() {
    kix::Mesh wallMesh;
    wallMesh.vertices={
        {{0,-2,-2},{1,0,0},0,0},{{0,2,-2},{1,0,0},0,1},
        {{0,2,2},{1,0,0},1,1},{{0,-2,2},{1,0,0},1,0}
    };
    wallMesh.indices={0,1,2,0,2,3};
    const auto bvh=kix::PhysicsWorld::buildTriangleMesh(wallMesh);
    CHECK(static_cast<bool>(bvh));
    CHECK(bvh&&!bvh->bvh.empty());

    kix::SceneDocument scene;
    kix::SceneObjectSpec city;
    city.name="CityWall";city.type=kix::PrimitiveType::Cube;
    city.rigidBody.type=kix::RigidBodyType::Static;
    city.rigidBody.shape=kix::CollisionShape::TriangleMesh;
    city.collisionEnabled=true;city.collisionMesh=bvh;
    CHECK(scene.addObject(city));

    kix::SceneObjectSpec projectile;
    projectile.name="FastSphere";projectile.type=kix::PrimitiveType::Sphere;
    projectile.position={-5,0,0};projectile.scale={1,1,1};
    projectile.rigidBody.type=kix::RigidBodyType::Dynamic;
    projectile.rigidBody.shape=kix::CollisionShape::Sphere;
    projectile.rigidBody.colliderRadius=0.2f;projectile.rigidBody.mass=1.0f;
    projectile.rigidBody.useGravity=false;projectile.rigidBody.linearDamping=0.0f;
    projectile.rigidBody.restitution=0.0f;projectile.rigidBody.friction=0.0f;
    projectile.rigidBody.continuousCollision=true;projectile.rigidBody.ccdMotionThreshold=0.01f;
    projectile.collisionEnabled=true;
    CHECK(scene.addObject(projectile));
    std::vector<kix::Vector3> velocity(scene.objects.size());
    velocity[1]={600.0f,0,0};
    kix::PhysicsWorld::step(scene,velocity,1.0f/60.0f,-100.0f);
    CHECK(scene.objects[1].position.x<-0.19f);
    CHECK(std::abs(velocity[1].x)<1.0f);

    kix::Mesh floorMesh;
    floorMesh.vertices={
        {{-5,0,-5},{0,1,0},0,0},{{5,0,-5},{0,1,0},1,0},
        {{5,0,5},{0,1,0},1,1},{{-5,0,5},{0,1,0},0,1}
    };
    floorMesh.indices={0,2,1,0,3,2};
    kix::SceneDocument floorScene;
    kix::SceneObjectSpec cityFloor;cityFloor.name="Road";
    cityFloor.rigidBody.type=kix::RigidBodyType::Static;
    cityFloor.rigidBody.shape=kix::CollisionShape::TriangleMesh;
    cityFloor.collisionEnabled=true;
    cityFloor.collisionMesh=kix::PhysicsWorld::buildTriangleMesh(floorMesh);
    CHECK(floorScene.addObject(cityFloor));
    kix::SceneObjectSpec falling;falling.name="CarBody";
    falling.position={0,0.25f,0};falling.scale={1,1,1};
    falling.rigidBody.type=kix::RigidBodyType::Dynamic;
    falling.rigidBody.shape=kix::CollisionShape::Sphere;
    falling.rigidBody.colliderRadius=0.3f;falling.rigidBody.useGravity=false;
    falling.collisionEnabled=true;
    CHECK(floorScene.addObject(falling));
    std::vector<kix::Vector3> still(floorScene.objects.size());
    kix::PhysicsWorld::step(floorScene,still,1.0f/60.0f,-100.0f);
    CHECK(floorScene.objects[1].position.y>0.29f);
}


void testSixOffroadMapAssets() {
#ifdef KIX_SOURCE_DIR
    const std::filesystem::path mapDirectory=std::filesystem::path(KIX_SOURCE_DIR)/
        "app"/"src"/"main"/"assets"/"maps";
    const std::array<const char*,6> mapFiles={{"map_01_canyon.lua","map_02_alpine.lua",
        "map_03_desert.lua","map_04_volcano.lua","map_05_forest.lua","map_06_glacier.lua"}};
    kix::LuaRuntime lua;
    for(const char* file:mapFiles) {
        std::ifstream input(mapDirectory/file,std::ios::binary);CHECK(input.good());if(!input.good())continue;
        std::ostringstream source;source<<input.rdbuf();kix::SceneDocument scene;std::string error;
        const bool loaded=lua.loadScene(source.str(),scene,&error);
        CHECK(loaded);
        if(!loaded) { std::cerr<<"Map Lua error ("<<file<<"): "<<error<<"\\n"; continue; }
        const auto vehicleCount=std::count_if(scene.objects.begin(),scene.objects.end(),
            [](const kix::SceneObjectSpec& object){return object.vehicleEnabled;});
        const auto roadCount=std::count_if(scene.objects.begin(),scene.objects.end(),
            [](const kix::SceneObjectSpec& object){return object.collisionEnabled&&object.rigidBody.type==kix::RigidBodyType::Static;});
        CHECK(vehicleCount==1);CHECK(roadCount>=5);CHECK(!scene.name.empty());
    }
#endif
}


void testBundledCityModelAsset() {
#ifdef KIX_SOURCE_DIR
    const std::filesystem::path root=KIX_SOURCE_DIR;
    const std::filesystem::path scenePath=root/"app"/"src"/"main"/"assets"/"scene.lua";
    const std::filesystem::path modelPath=root/"bomb"/"ccity_building_set_1"/"scene.gltf";
    CHECK(std::filesystem::is_regular_file(scenePath));
    CHECK(std::filesystem::is_regular_file(modelPath));
    CHECK(std::filesystem::is_regular_file(modelPath.parent_path()/"scene.bin"));
    std::ifstream input(scenePath,std::ios::binary);
    CHECK(input.good());if(!input.good())return;
    std::ostringstream source;source<<input.rdbuf();
    kix::LuaRuntime lua;kix::SceneDocument scene;std::string error;
    const bool loaded=lua.loadScene(source.str(),scene,&error);
    CHECK(loaded);
    if(!loaded){std::cerr<<"Default city scene Lua error: "<<error<<'\\n';return;}
    CHECK(scene.name=="Kix Metro City Model");
    const auto city=std::find_if(scene.objects.begin(),scene.objects.end(),
        [](const kix::SceneObjectSpec& o){return o.modelPath=="bomb/ccity_building_set_1/scene.gltf";});
    const auto player=std::find_if(scene.objects.begin(),scene.objects.end(),
        [](const kix::SceneObjectSpec& o){return o.vehicleEnabled;});
    CHECK(city!=scene.objects.end());CHECK(player!=scene.objects.end());
    if(city==scene.objects.end()||player==scene.objects.end())return;
    CHECK(city->collisionEnabled);
    CHECK(city->rigidBody.type==kix::RigidBodyType::Static);
    CHECK(city->rigidBody.shape==kix::CollisionShape::TriangleMesh);
    CHECK(near(city->scale.x,0.01f)&&near(city->scale.y,0.01f)&&near(city->scale.z,0.01f));

    kix::ImportedModel model;
    const bool imported=kix::ModelImporter::loadGLTF(modelPath.string(),model,&error);
    CHECK(imported);
    if(!imported){std::cerr<<"City model import error: "<<error<<'\\n';return;}
    CHECK(model.nodes.size()>1000U);
    CHECK(!model.primitives.empty());
    CHECK(model.materials.size()>=10U);
    CHECK(model.images.size()>=8U);

    std::size_t vertices=0,indices=0;
    for(const auto& primitive:model.primitives) {
        vertices+=primitive.mesh.vertices.size();
        indices+=primitive.mesh.indices.size();
    }
    CHECK(vertices>1000U&&vertices<1000000U);
    CHECK(indices>=3000U&&indices/3U<300000U);

    // Mirror the Android static-city collider cooking path, including glTF node transforms.
    std::vector<kix::Matrix4> nodeWorld(model.nodes.size(),kix::Matrix4::identity());
    std::vector<unsigned char> visited(model.nodes.size(),0U);
    std::function<void(std::size_t)> visit=[&](std::size_t index) {
        if(index>=model.nodes.size()||visited[index]==2U)return;
        if(visited[index]==1U)return;
        visited[index]=1U;
        const auto& node=model.nodes[index];
        if(node.parentIndex>=0&&static_cast<std::size_t>(node.parentIndex)<model.nodes.size()) {
            const std::size_t parent=static_cast<std::size_t>(node.parentIndex);
            visit(parent);
            nodeWorld[index]=nodeWorld[parent]*node.matrix;
        } else nodeWorld[index]=node.matrix;
        visited[index]=2U;
    };
    for(std::size_t i=0;i<model.nodes.size();++i)visit(i);
    kix::Mesh combined;
    for(const auto& primitive:model.primitives) {
        if(primitive.skinIndex>=0)continue;
        CHECK(combined.vertices.size()+primitive.mesh.vertices.size()<=1000000U);
        if(combined.vertices.size()+primitive.mesh.vertices.size()>1000000U)break;
        const auto base=static_cast<std::uint32_t>(combined.vertices.size());
        const kix::Matrix4 nodeTransform=primitive.nodeIndex>=0&&
            static_cast<std::size_t>(primitive.nodeIndex)<nodeWorld.size()?
            nodeWorld[static_cast<std::size_t>(primitive.nodeIndex)]:kix::Matrix4::identity();
        for(const auto& sourceVertex:primitive.mesh.vertices) {
            kix::Vertex vertex=sourceVertex;
            vertex.position=nodeTransform.transformPoint(sourceVertex.position);
            combined.vertices.push_back(vertex);
        }
        for(std::uint32_t index:primitive.mesh.indices)combined.indices.push_back(base+index);
    }
    CHECK(combined.valid());
    CHECK(combined.indices.size()/3U>5000U&&combined.indices.size()/3U<300000U);
    const auto cityCollider=kix::PhysicsWorld::buildTriangleMesh(combined);
    CHECK(cityCollider!=nullptr);
    if(cityCollider) {
        CHECK(!cityCollider->bvh.empty());
        CHECK(cityCollider->indices.size()==combined.indices.size());
    }
#endif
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
    testLegacyImport(); testLuaRuntime(); testGravityPhysics(); testActiveCollision();
    testModelImporters(); testRigidBodyResponse(); testCharacterController();
    testThreeDimensionalCollisionShapes(); testFourWheelVehicleDynamics(); testStaticTriangleRaycast(); testDriveSurfaceRaycastFiltering(); testCharacterStepAndSlopeConfiguration();
    testGlbSkinImporterEndToEnd();
    testSkeletalAnimationPose();
    testTriangleCityCollisionAndCcd();
    testSixOffroadMapAssets();
    testBundledCityModelAsset();
    testInvalidArguments();
    if(failures) { std::cerr<<failures<<" test(s) failed.\n"; return 1; }
    std::cout<<"All Kix Engine tests passed.\n";
    return 0;
}
