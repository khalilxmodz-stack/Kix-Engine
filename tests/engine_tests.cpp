#include <kix/Kix.hpp>
#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>
namespace {
int failures=0;
void check(bool ok,const char* expr,int line){
    if(!ok){++failures;std::cerr<<"FAIL at line "<<line<<": "<<expr<<'\n';}
}
#define CHECK(x) check((x),#x,__LINE__)
bool near(float a,float b,float e=1.0e-4f){return std::abs(a-b)<=e;}
class CountingNode final:public kix::Node{
public:explicit CountingNode(int& n):Node("Counter"),count(n){}
protected:void onUpdate(float) override{++count;}
private:int& count;
};
void testMath(){
    const auto forward=kix::Vector3::cross({1,0,0},{0,1,0});
    CHECK(near(forward.z,1.0f));
    const auto q=kix::Quaternion::fromAxisAngle({0,0,1},1.57079632679f);
    const auto rotated=q.rotate({1,0,0});
    CHECK(near(rotated.x,0));CHECK(near(rotated.y,1));
    kix::Transform t;t.setPosition({1,2,3});t.setRotation(q);t.setScale({2,2,2});
    const auto point=t.localMatrix().transformPoint({1,0,0});
    CHECK(near(point.x,1));CHECK(near(point.y,4));CHECK(near(point.z,3));
    CHECK(t.localMatrix().data()!=nullptr);
}
void testGraph(){
    kix::Node root("Root");
    auto parent=std::make_unique<kix::Node>("Parent");parent->transform().setPosition({1,0,0});
    auto& p=root.addChild(std::move(parent));
    auto child=std::make_unique<kix::Node>("Child");child->transform().setPosition({0,2,0});
    auto& c=p.addChild(std::move(child));
    CHECK(c.parent()==&p);CHECK(root.findChild("Child")==&c);CHECK(root.childCount()==1U);
    const auto world=c.worldMatrix().transformPoint({});
    CHECK(near(world.x,1));CHECK(near(world.y,2));
    auto detached=p.removeChild(c);
    CHECK(detached!=nullptr);CHECK(detached->parent()==nullptr);CHECK(p.childCount()==0U);
}
void testEngine(){
    kix::Engine engine;auto& first=engine.createScene("First");engine.createScene("Second");
    CHECK(engine.sceneCount()==2U);CHECK(engine.activeScene()==&first);
    int updates=0;first.root().addChild(std::make_unique<CountingNode>(updates));
    engine.update(1.0f/60.0f);CHECK(updates==1);
    CHECK(engine.setActiveScene("Second"));engine.update(1.0f/60.0f);CHECK(updates==1);
    CHECK(!engine.setActiveScene("Missing"));
}
void testKixScript(){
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
    kix::SceneDocument scene;std::string error;
    CHECK(kix::KixScript::parse(source,scene,&error));
    CHECK(scene.name=="Demo World");CHECK(scene.cubes.size()==2U);
    CHECK(scene.cubes[0].name=="Player Cube");CHECK(near(scene.cubes[0].position.y,2));
    CHECK(scene.cubes[0].spin);CHECK(scene.cubes[1].name=="Floor");
    const auto count=scene.cubes.size();
    CHECK(!kix::KixScript::parse("scene Bad\ncube Broken\nscale 0 1 1\nend\n",scene,&error));
    CHECK(!error.empty());CHECK(scene.cubes.size()==count);
    CHECK(!kix::KixScript::parse("scene Bad\ncube X\nunknown 1\nend\n",scene,&error));
}
void testInvalidArguments(){
    bool threw=false;
    try{(void)kix::Quaternion::fromAxisAngle({},1.0f);}catch(const std::invalid_argument&){threw=true;}
    CHECK(threw);threw=false;
    try{(void)kix::Matrix4::perspective(1.0f,0.0f,0.1f,100.0f);}catch(const std::invalid_argument&){threw=true;}
    CHECK(threw);
}
}
int main(){
    testMath();testGraph();testEngine();testKixScript();testInvalidArguments();
    if(failures){std::cerr<<failures<<" test(s) failed.\n";return 1;}
    std::cout<<"All Kix Engine tests passed.\n";return 0;
}
