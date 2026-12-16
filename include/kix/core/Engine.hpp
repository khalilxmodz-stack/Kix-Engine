#pragma once
#include "kix/core/SceneDocument.hpp"
#include <cstddef>
#include <memory>
#include <string>
#include <vector>
namespace kix {
class Engine {
public:
    SceneDocument& createScene(const std::string& name);
    bool setActiveScene(const std::string& name) noexcept;
    SceneDocument* activeScene() noexcept { return activeScene_; }
    const SceneDocument* activeScene() const noexcept { return activeScene_; }
    std::size_t sceneCount() const noexcept { return scenes_.size(); }
    // Runtime stepping is performed by LuaRuntime and PhysicsWorld.
    void update(float deltaSeconds);
private:
    std::vector<std::unique_ptr<SceneDocument>> scenes_;
    SceneDocument* activeScene_{nullptr};
};
} // namespace kix
