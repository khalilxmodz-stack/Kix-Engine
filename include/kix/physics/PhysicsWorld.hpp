#pragma once
#include "kix/core/SceneDocument.hpp"
#include <vector>
namespace kix { class PhysicsWorld { public: static void step(SceneDocument& scene,std::vector<Vector3>& velocities,float deltaSeconds,float groundY=-1.0f) noexcept; }; }
