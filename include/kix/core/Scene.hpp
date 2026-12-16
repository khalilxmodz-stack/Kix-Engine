#pragma once
#include "kix/core/Node.hpp"
#include <string>
namespace kix {
class Scene {
public:
    explicit Scene(std::string name);
    const std::string& name() const noexcept{return name_;}
    Node& root() noexcept{return root_;}
    const Node& root() const noexcept{return root_;}
    void update(float deltaSeconds);
private:
    std::string name_; Node root_{"Root"};
};
} // namespace kix
