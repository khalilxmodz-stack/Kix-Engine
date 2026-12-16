#include <kix/Kix.hpp>
#include <iostream>
#include <memory>
int main(){
    const std::string script=
        "scene \"Quick Start\"\n"
        "cube \"My First Cube\"\n"
        "position 0 1 0\n"
        "rotation 20 35 0\n"
        "color 0.2 0.7 1.0\n"
        "spin true\n"
        "end\n";
    kix::SceneDocument document;std::string error;
    if(!kix::KixScript::parse(script,document,&error)){
        std::cerr<<"KixScript error: "<<error<<'\n';return 1;
    }
    kix::Engine engine;kix::Scene& scene=engine.createScene(document.name);
    for(const auto& cube:document.cubes){
        auto node=std::make_unique<kix::Node>(cube.name);
        node->transform().setPosition(cube.position);
        node->transform().setEulerRadians(cube.rotationDegrees*(3.1415926535f/180.0f));
        node->transform().setScale(cube.scale);
        scene.root().addChild(std::move(node));
    }
    engine.update(1.0f/60.0f);
    std::cout<<"KixScript loaded scene: "<<document.name<<'\n'
             <<"Cubes in scene: "<<document.cubes.size()<<'\n'
             <<"Android uses OpenGL ES 3.0 to draw the cubes.\n";
    return 0;
}
