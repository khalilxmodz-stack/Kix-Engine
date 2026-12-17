#pragma once

#include "kix/core/SceneDocument.hpp"
#include <vector>

namespace kix {

class PhysicsWorld {
public:
    // A fixed-step, semi-implicit rigid-body solver with AABB contacts and friction impulses.
    static void step(SceneDocument& scene, std::vector<Vector3>& velocities,
                     float deltaSeconds, float groundY = -1.0f) noexcept;
};

struct CharacterControllerConfig {
    float radius{0.38f};
    float height{1.8f};
    float moveSpeed{5.2f};
    float jumpSpeed{6.0f};
    float gravity{18.0f};
    float stepHeight{0.32f};
};

class CharacterController {
public:
    explicit CharacterController(CharacterControllerConfig config = {}) noexcept;

    // Direction is a world-space horizontal input vector; it is normalized and speed-capped.
    bool move(SceneDocument& scene, SceneObjectId objectId, const Vector3& direction,
              float deltaSeconds, float groundY = -1.0f) noexcept;
    void jump() noexcept { jumpRequested_ = true; }
    void reset() noexcept;
    bool grounded() const noexcept { return grounded_; }
    const Vector3& velocity() const noexcept { return velocity_; }

private:
    CharacterControllerConfig config_;
    Vector3 velocity_{};
    bool grounded_{false};
    bool jumpRequested_{false};
};

} // namespace kix
