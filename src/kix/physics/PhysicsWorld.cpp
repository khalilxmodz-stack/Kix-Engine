#include "kix/physics/PhysicsWorld.hpp"
#include <algorithm>
#include <cmath>
namespace kix {
void PhysicsWorld::step(SceneDocument& scene,std::vector<Vector3>& velocities,
                        float deltaSeconds,float groundY) noexcept {
    if(scene.objects.empty()||!std::isfinite(deltaSeconds)||deltaSeconds<=0.0f) return;
    if(velocities.size()<scene.objects.size()) velocities.resize(scene.objects.size());
    const float frame=std::clamp(deltaSeconds,0.0f,0.1f);
    constexpr float fixedStep=1.0f/60.0f;
    const int steps=std::max(1,static_cast<int>(std::ceil(frame/fixedStep)));
    const float dt=frame/static_cast<float>(steps);
    for(int step=0;step<steps;++step) {
        for(std::size_t i=0;i<scene.objects.size();++i) {
            auto& object=scene.objects[i];
            auto& velocity=velocities[i];
            if(object.type==PrimitiveType::Plane) { velocity={}; continue; }
            const float halfHeight=std::max(0.05f,std::abs(object.scale.y));
            const float restingY=groundY+halfHeight;
            if(object.position.y<restingY) {
                object.position.y=restingY;
                if(velocity.y<0.0f) velocity.y=0.0f;
            }
            velocity.y-=9.81f*dt;
            object.position.y+=velocity.y*dt;
            if(object.position.y-halfHeight<=groundY) {
                object.position.y=restingY;
                velocity.y=velocity.y<-0.4f?-velocity.y*0.10f:0.0f;
                velocity.x*=0.92f;
                velocity.z*=0.92f;
                if(std::abs(velocity.y)<0.25f) velocity.y=0.0f;
            }
        }
    }
}
} // namespace kix
