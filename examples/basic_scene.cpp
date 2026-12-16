#include <kix/Kix.hpp>
#include <iostream>

int main() {
    const std::string script=
        "scene \"Quick Start\"\n"
        "camera_position 0 3 9\n"
        "camera_target 0 0 0\n"
        "cube \"My First Cube\"\n"
        "position -2 0 0\n"
        "rotation 20 35 0\n"
        "color 0.2 0.7 1.0\n"
        "spin true\n"
        "end\n"
        "sphere \"Moving Sphere\"\n"
        "position 1 0 0\n"
        "color 1.0 0.4 0.2\n"
        "move 0 0.5 0\n"
        "material 0.25 0.1\n"
        "end\n";
    kix::SceneDocument document;
    std::string error;
    if(!kix::KixScript::parse(script,document,&error)) {
        std::cerr<<"KixScript error: "<<error<<'\n';
        return 1;
    }

    kix::Engine engine;
    kix::Scene& scene=engine.createScene(document.name);
    for(const auto& object:document.objects) {
        auto node=std::make_unique<kix::Node>(object.name);
        node->transform().setPosition(object.position);
        node->transform().setEulerRadians(object.rotationDegrees*(3.1415926535f/180.0f));
        node->transform().setScale(object.scale);
        scene.root().addChild(std::move(node));
    }
    engine.update(1.0f/60.0f);
    const kix::Mesh sphere=kix::MeshFactory::sphere();
    std::cout<<"KixScript loaded scene: "<<document.name<<'\n'
             <<"Objects in scene: "<<document.objects.size()<<'\n'
             <<"Sphere mesh: "<<sphere.vertices.size()<<" vertices, "
             <<sphere.indices.size()<<" indices\n"
             <<"Use the Android editor toolbar to add and move shapes.\n";
    return 0;
}
