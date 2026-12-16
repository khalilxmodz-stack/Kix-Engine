#include "kix/core/Engine.hpp"
#include <cmath>
#include <memory>
#include <stdexcept>
namespace kix {
Scene& Engine::createScene(const std::string& name){
    if(name.empty())throw std::invalid_argument("Scene name must not be empty");
    for(const auto& scene:scenes_)if(scene->name()==name)
        throw std::logic_error("Scene name already exists");
    auto scene=std::make_unique<Scene>(name);Scene& ref=*scene;
    scenes_.push_back(std::move(scene));if(!activeScene_)activeScene_=&ref;return ref;
}
bool Engine::setActiveScene(const std::string& name) noexcept{
    for(const auto& scene:scenes_)if(scene->name()==name){activeScene_=scene.get();return true;}
    return false;
}
void Engine::update(float dt){
    if(!std::isfinite(dt)||dt<0.0f)throw std::invalid_argument("Delta time must be finite and non-negative");
    if(activeScene_)activeScene_->update(dt);
}
} // namespace kix
