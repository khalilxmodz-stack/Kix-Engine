#include <kix/Kix.hpp>
#include <iostream>
#include <memory>
int main(){
    kix::Engine engine;kix::Scene& scene=engine.createScene("Main");
    auto box=std::make_unique<kix::Node>("Box");
    box->transform().setPosition({2.0f,1.0f,-3.0f});
    box->transform().setScale({1.0f,2.0f,1.0f});
    scene.root().addChild(std::move(box));engine.update(1.0f/60.0f);
    const auto* found=scene.root().findChild("Box");
    if(!found){std::cerr<<"Failed to create Box node.\n";return 1;}
    const auto p=found->worldMatrix().transformPoint({});
    std::cout<<"Kix Engine core is running.\nBox world position: "
             <<p.x<<", "<<p.y<<", "<<p.z<<'\n';
    return 0;
}
