#pragma once
#include "kix/core/Transform.hpp"
#include <cstddef>
#include <memory>
#include <string>
#include <vector>
namespace kix {
class Node {
public:
    explicit Node(std::string name="Node");
    virtual ~Node()=default;
    Node(const Node&)=delete; Node& operator=(const Node&)=delete;
    Node(Node&&)=delete; Node& operator=(Node&&)=delete;
    const std::string& name() const noexcept{return name_;}
    void setName(std::string name);
    Transform& transform() noexcept{return transform_;}
    const Transform& transform() const noexcept{return transform_;}
    Node* parent() noexcept{return parent_;}
    const Node* parent() const noexcept{return parent_;}
    bool enabled() const noexcept{return enabled_;}
    void setEnabled(bool value) noexcept{enabled_=value;}
    Node& addChild(std::unique_ptr<Node> child);
    std::unique_ptr<Node> removeChild(Node& child);
    Node* findChild(const std::string& name) noexcept;
    const Node* findChild(const std::string& name) const noexcept;
    std::size_t childCount() const noexcept{return children_.size();}
    Node* childAt(std::size_t i) noexcept{return i<children_.size()?children_[i].get():nullptr;}
    const Node* childAt(std::size_t i) const noexcept{return i<children_.size()?children_[i].get():nullptr;}
    Matrix4 worldMatrix() const noexcept;
    void update(float deltaSeconds);
protected:
    virtual void onUpdate(float deltaSeconds);
private:
    std::string name_; Transform transform_; Node* parent_{nullptr}; bool enabled_{true};
    std::vector<std::unique_ptr<Node>> children_;
};
} // namespace kix
