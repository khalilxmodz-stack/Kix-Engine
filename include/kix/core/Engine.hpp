#pragma once
#include "kix/core/Scene.hpp"
#include <cstddef>
#include <memory>
#include <string>
#include <vector>
namespace kix {
class Engine {
public:
    Scene& createScene(const std::string& name);
    bool setActiveScene(const std::string& name) noexcept;
    Scene* activeScene() noexcept{return activeScene_;}
    const Scene* activeScene() const noexcept{return activeScene_;}
    std::size_t sceneCount() const noexcept{return scenes_.size();}
    void update(float deltaSeconds);
private:
    std::vector<std::unique_ptr<Scene>> scenes_;
    Scene* activeScene_{nullptr};
};
} // namespace kix
