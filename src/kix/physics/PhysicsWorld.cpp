#include "kix/physics/PhysicsWorld.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace kix {
namespace {

Vector3 halfExtents(const SceneObjectSpec& object) {
    return {
        std::max(0.05f, std::abs(object.scale.x)),
        std::max(0.05f, std::abs(object.scale.y)),
        std::max(0.05f, std::abs(object.scale.z))
    };
}

float inverseMass(const SceneObjectSpec& object) {
    if (object.rigidBody.type != RigidBodyType::Dynamic) return 0.0f;
    return 1.0f / std::max(0.01f, object.rigidBody.mass);
}

bool overlaps(const Vector3& a, const Vector3& ah, const Vector3& b, const Vector3& bh) {
    return std::abs(a.x - b.x) < ah.x + bh.x &&
           std::abs(a.y - b.y) < ah.y + bh.y &&
           std::abs(a.z - b.z) < ah.z + bh.z;
}

struct Contact {
    Vector3 normal{};
    float penetration{0.0f};
};

bool makeAabbContact(const Vector3& a, const Vector3& ah,
                     const Vector3& b, const Vector3& bh, Contact& contact) {
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float dz = b.z - a.z;
    const float ox = ah.x + bh.x - std::abs(dx);
    const float oy = ah.y + bh.y - std::abs(dy);
    const float oz = ah.z + bh.z - std::abs(dz);
    if (ox <= 0.0f || oy <= 0.0f || oz <= 0.0f) return false;
    if (ox <= oy && ox <= oz) {
        contact.normal = {dx >= 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f};
        contact.penetration = ox;
    } else if (oy <= oz) {
        contact.normal = {0.0f, dy >= 0.0f ? 1.0f : -1.0f, 0.0f};
        contact.penetration = oy;
    } else {
        contact.normal = {0.0f, 0.0f, dz >= 0.0f ? 1.0f : -1.0f};
        contact.penetration = oz;
    }
    return true;
}

void resolveContact(SceneObjectSpec& a, SceneObjectSpec& b, Vector3& va, Vector3& vb,
                    const Contact& contact) {
    const float invA = inverseMass(a);
    const float invB = inverseMass(b);
    const float invSum = invA + invB;
    if (invSum <= 0.0f) return;

    constexpr float correctionPercent = 1.0f;
    constexpr float slop = 0.001f;
    const float correction = std::max(contact.penetration - slop, 0.0f) *
                             correctionPercent / invSum;
    a.position -= contact.normal * (correction * invA);
    b.position += contact.normal * (correction * invB);

    const Vector3 relativeVelocity = vb - va;
    const float normalSpeed = Vector3::dot(relativeVelocity, contact.normal);
    if (normalSpeed >= 0.0f) return;

    const float restitution = std::clamp(
        std::min(a.rigidBody.restitution, b.rigidBody.restitution), 0.0f, 1.0f);
    const float normalImpulse = -(1.0f + restitution) * normalSpeed / invSum;
    const Vector3 impulse = contact.normal * normalImpulse;
    va -= impulse * invA;
    vb += impulse * invB;

    Vector3 tangent = (vb - va) - contact.normal * Vector3::dot(vb - va, contact.normal);
    const float tangentLength = tangent.length();
    if (tangentLength <= 1.0e-6f) return;
    tangent = tangent / tangentLength;
    float frictionImpulse = -Vector3::dot(vb - va, tangent) / invSum;
    const float friction = std::sqrt(
        std::clamp(a.rigidBody.friction, 0.0f, 2.0f) *
        std::clamp(b.rigidBody.friction, 0.0f, 2.0f));
    const float maximum = normalImpulse * friction;
    frictionImpulse = std::clamp(frictionImpulse, -maximum, maximum);
    const Vector3 frictionVector = tangent * frictionImpulse;
    va -= frictionVector * invA;
    vb += frictionVector * invB;
}

bool controllerBlocked(const SceneDocument& scene, SceneObjectId movingId,
                       const Vector3& position, const Vector3& half) {
    for (const auto& obstacle : scene.objects) {
        if (obstacle.id == movingId || !obstacle.collisionEnabled ||
            obstacle.rigidBody.type == RigidBodyType::Kinematic ||
            obstacle.type == PrimitiveType::Plane) continue;
        if (overlaps(position, half, obstacle.position, halfExtents(obstacle))) return true;
    }
    return false;
}

} // namespace

void PhysicsWorld::step(SceneDocument& scene, std::vector<Vector3>& velocities,
                        float deltaSeconds, float groundY) noexcept {
    if (scene.objects.empty() || !std::isfinite(deltaSeconds) ||
        !std::isfinite(groundY) || deltaSeconds <= 0.0f) return;
    if (velocities.size() < scene.objects.size()) velocities.resize(scene.objects.size());
    if (velocities.size() > scene.objects.size()) velocities.resize(scene.objects.size());

    // Bound a stalled frame, then simulate it in stable 60 Hz substeps.
    const float frame = std::clamp(deltaSeconds, 0.0f, 0.13333334f);
    constexpr float fixedStep = 1.0f / 60.0f;
    const int steps = std::clamp(static_cast<int>(std::ceil(frame / fixedStep)), 1, 8);
    const float dt = frame / static_cast<float>(steps);

    for (int substep = 0; substep < steps; ++substep) {
        for (std::size_t i = 0; i < scene.objects.size(); ++i) {
            auto& object = scene.objects[i];
            Vector3& velocity = velocities[i];
            if (object.type == PrimitiveType::Plane ||
                object.rigidBody.type == RigidBodyType::Static) {
                velocity = {};
                continue;
            }
            if (object.rigidBody.type == RigidBodyType::Kinematic) {
                object.position += object.movePerSecond * dt;
                continue;
            }
            if (object.rigidBody.useGravity) {
                velocity.y -= 9.81f * std::clamp(object.rigidBody.gravityScale, 0.0f, 4.0f) * dt;
            }
            const float damping = std::exp(-std::clamp(object.rigidBody.linearDamping, 0.0f, 20.0f) * dt);
            velocity = velocity * damping;
            object.position += velocity * dt;

            const Vector3 half = halfExtents(object);
            const float floor = groundY + half.y;
            if (object.position.y < floor) {
                object.position.y = floor;
                if (velocity.y < 0.0f) {
                    const float bounce = std::clamp(object.rigidBody.restitution, 0.0f, 1.0f);
                    velocity.y = -velocity.y * bounce;
                }
                if (std::abs(velocity.y) < 0.35f) velocity.y = 0.0f;
                const float groundFriction = std::clamp(object.rigidBody.friction, 0.0f, 2.0f);
                const float slide = std::max(0.0f, 1.0f - groundFriction * 5.0f * dt);
                velocity.x *= slide;
                velocity.z *= slide;
            }
        }

        // Pairwise AABB narrow phase. Static and dynamic masses are handled by inverse mass.
        for (std::size_t a = 0; a < scene.objects.size(); ++a) {
            auto& first = scene.objects[a];
            if (!first.collisionEnabled || first.type == PrimitiveType::Plane) continue;
            for (std::size_t b = a + 1U; b < scene.objects.size(); ++b) {
                auto& second = scene.objects[b];
                if (!second.collisionEnabled || second.type == PrimitiveType::Plane) continue;
                Contact contact;
                if (!makeAabbContact(first.position, halfExtents(first),
                                     second.position, halfExtents(second), contact)) continue;
                resolveContact(first, second, velocities[a], velocities[b], contact);
            }
        }

        // Keep fast bodies from tunnelling below the ground after contact correction.
        for (std::size_t i = 0; i < scene.objects.size(); ++i) {
            auto& object = scene.objects[i];
            if (object.type == PrimitiveType::Plane ||
                object.rigidBody.type != RigidBodyType::Dynamic) continue;
            const float floor = groundY + halfExtents(object).y;
            if (object.position.y < floor) {
                object.position.y = floor;
                if (velocities[i].y < 0.0f) velocities[i].y = 0.0f;
            }
        }
    }
}

CharacterController::CharacterController(CharacterControllerConfig config) noexcept
    : config_(config) {
    config_.radius = std::clamp(config_.radius, 0.1f, 1.5f);
    config_.height = std::clamp(config_.height, config_.radius * 2.0f, 4.0f);
    config_.moveSpeed = std::clamp(config_.moveSpeed, 0.1f, 30.0f);
    config_.jumpSpeed = std::clamp(config_.jumpSpeed, 0.1f, 20.0f);
    config_.gravity = std::clamp(config_.gravity, 1.0f, 50.0f);
    config_.stepHeight = std::clamp(config_.stepHeight, 0.0f, 1.0f);
}

void CharacterController::reset() noexcept {
    velocity_ = {};
    grounded_ = false;
    jumpRequested_ = false;
}

bool CharacterController::move(SceneDocument& scene, SceneObjectId objectId,
                                const Vector3& direction, float deltaSeconds,
                                float groundY) noexcept {
    SceneObjectSpec* character = scene.findObject(objectId);
    if (!character || !std::isfinite(deltaSeconds) || deltaSeconds <= 0.0f ||
        !std::isfinite(direction.x) || !std::isfinite(direction.z)) return false;

    character->rigidBody.type = RigidBodyType::Kinematic;
    const float frame = std::clamp(deltaSeconds, 0.0f, 0.1f);
    constexpr float fixedStep = 1.0f / 60.0f;
    const int steps = std::clamp(static_cast<int>(std::ceil(frame / fixedStep)), 1, 6);
    const float dt = frame / static_cast<float>(steps);
    Vector3 wish{direction.x, 0.0f, direction.z};
    const float magnitude = wish.length();
    if (magnitude > 1.0f) wish = wish / magnitude;
    velocity_.x = wish.x * config_.moveSpeed;
    velocity_.z = wish.z * config_.moveSpeed;

    const Vector3 half{config_.radius, config_.height * 0.5f, config_.radius};
    for (int i = 0; i < steps; ++i) {
        if (jumpRequested_ && grounded_) {
            velocity_.y = config_.jumpSpeed;
            grounded_ = false;
        }
        jumpRequested_ = false;
        if (!grounded_) velocity_.y -= config_.gravity * dt;
        else if (velocity_.y < 0.0f) velocity_.y = 0.0f;

        const float dx = velocity_.x * dt;
        const float dz = velocity_.z * dt;
        const Vector3 start = character->position;

        if (std::abs(dx) > 0.0f) {
            character->position.x += dx;
            if (controllerBlocked(scene, objectId, character->position, half)) {
                character->position.x -= dx;
                if (grounded_ && config_.stepHeight > 0.0f) {
                    character->position.y += config_.stepHeight;
                    character->position.x += dx;
                    if (controllerBlocked(scene, objectId, character->position, half)) {
                        character->position = start;
                    }
                }
            }
        }
        if (std::abs(dz) > 0.0f) {
            const float before = character->position.z;
            character->position.z += dz;
            if (controllerBlocked(scene, objectId, character->position, half))
                character->position.z = before;
        }
        character->position.y += velocity_.y * dt;
        grounded_ = false;
        const float floor = groundY + half.y;
        if (character->position.y <= floor) {
            character->position.y = floor;
            velocity_.y = 0.0f;
            grounded_ = true;
        }
        if (velocity_.y <= 0.0f && controllerBlocked(scene, objectId, character->position, half)) {
            character->position = start;
            velocity_.y = 0.0f;
            grounded_ = true;
        }
    }
    return true;
}

} // namespace kix
