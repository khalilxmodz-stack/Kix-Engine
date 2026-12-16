#include "kix/core/Node.hpp"
#include <cmath>
#include <stdexcept>
#include <utility>
namespace kix {
Node::Node(std::string name):name_(std::move(name)){
    if(name_.empty()) throw std::invalid_argument("Node name must not be empty");
}
void Node::setName(std::string name){
    if(name.empty()) throw std::invalid_argument("Node name must not be empty");
    name_=std::move(name);
}
Node& Node::addChild(std::unique_ptr<Node> child){
    if(!child) throw std::invalid_argument("Cannot add a null child node");
    if(child->parent_) throw std::logic_error("Node already belongs to a parent");
    for(const Node* a=this;a!=nullptr;a=a->parent_)
        if(a==child.get()) throw std::logic_error("Adding this child would create a scene graph cycle");
    child->parent_=this;children_.push_back(std::move(child));return *children_.back();
}
std::unique_ptr<Node> Node::removeChild(Node& child){
    for(auto it=children_.begin();it!=children_.end();++it) if(it->get()==&child){
        auto removed=std::move(*it);children_.erase(it);removed->parent_=nullptr;return removed;
    }
    return {};
}
Node* Node::findChild(const std::string& n) noexcept{
    for(const auto& c:children_){if(c->name()==n)return c.get();if(auto* r=c->findChild(n))return r;}
    return nullptr;
}
const Node* Node::findChild(const std::string& n) const noexcept{
    for(const auto& c:children_){if(c->name()==n)return c.get();if(const auto* r=c->findChild(n))return r;}
    return nullptr;
}
Matrix4 Node::worldMatrix() const noexcept{
    const Matrix4 local=transform_.localMatrix();return parent_?parent_->worldMatrix()*local:local;
}
void Node::update(float dt){
    if(!enabled_)return;
    if(!std::isfinite(dt)||dt<0.0f)throw std::invalid_argument("Delta time must be finite and non-negative");
    onUpdate(dt);for(const auto& child:children_)child->update(dt);
}
void Node::onUpdate(float){}
} // namespace kix
