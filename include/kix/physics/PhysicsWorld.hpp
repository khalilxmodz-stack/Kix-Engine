#pragma once
#include "kix/core/SceneDocument.hpp"
#include <array>
#include <vector>
#include <memory>
namespace kix {
struct RaycastHit {
    Vector3 point{},normal{0.0f,1.0f,0.0f};
    float distance{0.0f};
    SceneObjectId objectId{invalidSceneObjectId};
};
class PhysicsWorld {
public:
    // Build a static concave mesh collider and its acceleration BVH.
    static std::shared_ptr<const CollisionMeshData> buildTriangleMesh(const Mesh& mesh);
    // Raycast only against static scene geometry and the optional fallback ground plane.
    static bool raycastStatic(const SceneDocument& scene,const Vector3& origin,const Vector3& direction,
                              float maxDistance,RaycastHit& hit,float groundY=-1.0f) noexcept;
    // 3D rigid bodies: oriented boxes, spheres, capsules, planes and static triangle meshes.
    static void step(SceneDocument& scene,std::vector<Vector3>& velocities,
                     float deltaSeconds,float groundY=-1.0f) noexcept;
};
struct CharacterControllerConfig {
    float radius{0.38f},height{1.8f},moveSpeed{5.2f},jumpSpeed{6.0f},gravity{18.0f};
    float stepHeight{0.32f},maxSlopeDegrees{48.0f},groundSnapDistance{0.18f};
};
class CharacterController {
public:
    explicit CharacterController(CharacterControllerConfig config={}) noexcept;
    bool move(SceneDocument& scene,SceneObjectId objectId,const Vector3& direction,
              float deltaSeconds,float groundY=-1.0f) noexcept;
    void jump() noexcept { jumpRequested_=true; }
    void reset() noexcept;
    bool grounded() const noexcept { return grounded_; }
    const Vector3& velocity() const noexcept { return velocity_; }
private:
    CharacterControllerConfig config_;
    Vector3 velocity_{};
    bool grounded_{false},jumpRequested_{false};
};
struct VehicleConfig {
    float mass{1380},wheelRadius{0.34f},suspensionRestLength{0.34f},suspensionTravel{0.22f};
    float springStrength{39000},damperStrength{5600},antiRollStrength{12500};
    float tireFriction{1.10f},corneringStiffness{6.0f},engineForce{8200},brakeForce{13200};
    float handbrakeGrip{0.28f},maxSteerRadians{0.46f},steeringResponse{7.2f};
    float uprightStrength{9.5f},uprightDamping{4.2f},maxBodyTiltDegrees{28.0f};
    float maxSpeed{38.0f},aerodynamicDrag{0.42f},rollingResistance{70.0f};
    float downforceCoefficient{0.85f};
    float raycastStartOffset{0.08f};
    // First axle is the front (-Z); rear axle is driven (+Z).
    std::array<Vector3,4> wheelOffsets{{
        {-0.86f,-0.18f,-1.18f},{0.86f,-0.18f,-1.18f},
        {-0.86f,-0.18f,1.18f},{0.86f,-0.18f,1.18f}}};
};
struct VehicleInput { float throttle{0},brake{0},steering{0},handbrake{0}; };
struct VehicleState {
    Vector3 linearVelocity{},angularVelocity{};
    std::array<float,4> suspensionLength{{0,0,0,0}},suspensionVelocity{{0,0,0,0}};
    float steeringAngle{0};
    bool suspensionInitialized{false};
};
class VehicleDynamics {
public:
    explicit VehicleDynamics(VehicleConfig config={}) noexcept;
    bool step(SceneDocument& scene,SceneObjectId chassisId,const VehicleInput& input,
              VehicleState& state,float deltaSeconds,float groundY=-1.0f) const noexcept;
private:
    VehicleConfig config_;
};
}