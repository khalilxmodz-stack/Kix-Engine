#pragma once
#include "kix/math/Camera3D.hpp"
#include "kix/render/Mesh.hpp"
#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>
namespace kix {
using SceneObjectId = std::uint32_t;
inline constexpr SceneObjectId invalidSceneObjectId = 0;
enum class RigidBodyType : std::uint8_t { Static = 0, Dynamic = 1, Kinematic = 2 };
enum class CollisionShape : std::uint8_t { Box = 0, Sphere = 1, Capsule = 2, Plane = 3, TriangleMesh = 4 };

struct CollisionBvhNode {
    Vector3 minimum{},maximum{};
    std::uint32_t left{0},right{0},firstTriangle{0},triangleCount{0};
};
struct CollisionMeshData {
    std::vector<Vector3> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<std::uint32_t> triangleOrder;
    std::vector<CollisionBvhNode> bvh;
};

struct RigidBody {
    CollisionShape shape{CollisionShape::Box};
    float colliderRadius{0.5f};
    float colliderHeight{1.8f};
    RigidBodyType type{RigidBodyType::Dynamic};
    float mass{1.0f};
    float friction{0.65f};
    float restitution{0.04f};
    float linearDamping{0.03f};
    float gravityScale{1.0f};
    float angularDamping{0.08f};
    Vector3 angularVelocity{};
    bool useGravity{true};
    bool continuousCollision{true};
    float ccdMotionThreshold{0.20f};
};

struct SceneObjectSpec {
    SceneObjectId id{invalidSceneObjectId};
    SceneObjectId parentId{invalidSceneObjectId};
    PrimitiveType type{PrimitiveType::Cube};
    std::string name{"Cube"};
    Vector3 position{},rotationDegrees{},scale{1.0f,1.0f,1.0f};
    Material material{};
    Vector3 movePerSecond{},rotatePerSecondDegrees{};
    bool spin{false},collisionEnabled{false},vehicleEnabled{false},npcEnabled{false};
    std::string textureName;
    std::string modelPath;
    // Optional collision proxy half-extents; zero keeps the visual-scale default.
    Vector3 colliderHalfExtents{};
    RigidBody rigidBody{};
    // Runtime-only concave static geometry; deliberately omitted from Lua scene saves.
    std::shared_ptr<const CollisionMeshData> collisionMesh;
};
struct SceneDocument {
    std::string name{"Main"};
    Camera3D camera{};
    std::vector<SceneObjectSpec> objects;
    bool skyboxEnabled{true};
    SceneObjectId nextObjectId{1};
    SceneObjectSpec* findObject(SceneObjectId id) noexcept {
        if(id==invalidSceneObjectId) return nullptr;
        for(auto& object:objects) if(object.id==id) return &object;
        return nullptr;
    }
    const SceneObjectSpec* findObject(SceneObjectId id) const noexcept {
        if(id==invalidSceneObjectId) return nullptr;
        for(const auto& object:objects) if(object.id==id) return &object;
        return nullptr;
    }
    SceneObjectId allocateObjectId() noexcept {
        if(nextObjectId==invalidSceneObjectId) nextObjectId=1;
        const SceneObjectId first=nextObjectId;
        SceneObjectId candidate=first;
        do {
            if(!findObject(candidate)) {
                nextObjectId=candidate==std::numeric_limits<SceneObjectId>::max()
                    ? 1U : static_cast<SceneObjectId>(candidate+1U);
                return candidate;
            }
            candidate=candidate==std::numeric_limits<SceneObjectId>::max()
                ? 1U : static_cast<SceneObjectId>(candidate+1U);
        } while(candidate!=first);
        return invalidSceneObjectId;
    }
    bool addObject(SceneObjectSpec object) {
        if(object.id==invalidSceneObjectId) object.id=allocateObjectId();
        if(object.id==invalidSceneObjectId || findObject(object.id)) return false;
        if(object.id>=nextObjectId) {
            nextObjectId=object.id==std::numeric_limits<SceneObjectId>::max()
                ? 1U : static_cast<SceneObjectId>(object.id+1U);
        }
        objects.push_back(std::move(object));
        return true;
    }
    bool hasValidHierarchy() const noexcept {
        for(std::size_t i=0;i<objects.size();++i) {
            const auto& object=objects[i];
            if(object.id==invalidSceneObjectId) return false;
            for(std::size_t j=0;j<i;++j) if(objects[j].id==object.id) return false;
            SceneObjectId parent=object.parentId;
            std::size_t depth=0;
            while(parent!=invalidSceneObjectId) {
                if(parent==object.id || ++depth>objects.size()) return false;
                const auto* parentObject=findObject(parent);
                if(!parentObject) return false;
                parent=parentObject->parentId;
            }
        }
        return true;
    }
};
} // namespace kix
