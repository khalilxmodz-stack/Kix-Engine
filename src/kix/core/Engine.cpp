#include "kix/core/Engine.hpp"
#include <cmath>
#include <memory>
#include <stdexcept>
namespace kix {
SceneDocument& Engine::createScene(const std::string& name) {
    if(name.empty()) throw std::invalid_argument("Scene name must not be empty");
    for(const auto& scene:scenes_) {
        if(scene->name==name) throw std::logic_error("Scene name already exists");
    }
    auto scene=std::make_unique<SceneDocument>();
    scene->name=name;
    SceneDocument& result=*scene;
    scenes_.push_back(std::move(scene));
    if(!activeScene_) activeScene_=&result;
    return result;
}
bool Engine::setActiveScene(const std::string& name) noexcept {
    for(const auto& scene:scenes_) {
        if(scene->name==name) {
            activeScene_=scene.get();
            return true;
        }
    }
    return false;
}
void Engine::update(float deltaSeconds) {
    if(!std::isfinite(deltaSeconds)||deltaSeconds<0.0f)
        throw std::invalid_argument("Delta time must be finite and non-negative");
}
} // namespace kix
