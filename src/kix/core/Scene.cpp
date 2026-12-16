#include "kix/core/Scene.hpp"
#include <stdexcept>
#include <utility>
namespace kix {
Scene::Scene(std::string name):name_(std::move(name)),root_("Root"){
    if(name_.empty())throw std::invalid_argument("Scene name must not be empty");
}
void Scene::update(float dt){root_.update(dt);}
} // namespace kix
