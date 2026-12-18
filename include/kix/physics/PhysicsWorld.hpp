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
                              float maxDistance,RaycastHit& hit,float groundY=-1.0f,
                              float minimumNormalY=-1.0f) noexcept;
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
    float mass{1500},wheelRadius{0.40f},suspensionRestLength{0.36f},suspensionTravel{0.30f};
    float springStrength{48000},damperStrength{8200},antiRollStrength{16000},bumpStopStrength{175000};
    float tireFriction{1.24f},corneringStiffness{7.4f},engineForce{12500},brakeForce{19500};
    float handbrakeGrip{0.24f},maxSteerRadians{0.50f},steeringResponse{8.5f};
    float uprightStrength{8.8f},uprightDamping{4.8f},maxBodyTiltDegrees{28.0f};
    float maxSpeed{42.0f},aerodynamicDrag{0.36f},rollingResistance{58.0f};
    float downforceCoefficient{1.05f};
    float raycastStartOffset{0.10f};
    std::array<float,6> forwardGearRatios{{3.45f,2.35f,1.68f,1.29f,1.00f,0.78f}};
    float finalDriveRatio{3.72f},idleRpm{850.0f},redlineRpm{6200.0f};
    float upshiftRpm{5400.0f},downshiftRpm{1650.0f},shiftDuration{0.22f};
    std::array<Vector3,4> wheelOffsets{{
        {-0.86f,-0.18f,-1.18f},{0.86f,-0.18f,-1.18f},
        {-0.86f,-0.18f,1.18f},{0.86f,-0.18f,1.18f}}};
};
struct VehicleInput { float throttle{0},brake{0},steering{0},handbrake{0}; };
struct VehicleState {
    Vector3 linearVelocity{},angularVelocity{};
    std::array<float,4> suspensionLength{{0,0,0,0}},suspensionVelocity{{0,0,0,0}};
    float steeringAngle{0};
    int gear{1};
    float engineRpm{850.0f},shiftTimer{0.0f};
    float wheelRadius{0.40f},suspensionRestLength{0.36f},wheelScale{1.0f};
    std::array<float,4> wheelSpinRadians{{0,0,0,0}},wheelAngularSpeed{{0,0,0,0}};
    std::array<bool,4> wheelGrounded{{false,false,false,false}};
    float tireSlip{0.0f};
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