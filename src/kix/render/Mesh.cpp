#include "kix/render/Mesh.hpp"
#include <algorithm>
#include <cmath>

namespace kix {
namespace {
constexpr float pi = 3.14159265358979323846f;

void addFace(Mesh& mesh, const Vector3& normal, const Vector3& a,
             const Vector3& b, const Vector3& c, const Vector3& d) {
    const std::uint32_t base = static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back({a, normal});
    mesh.vertices.push_back({b, normal});
    mesh.vertices.push_back({c, normal});
    mesh.vertices.push_back({d, normal});
    mesh.indices.insert(mesh.indices.end(), {base, base+1, base+2, base, base+2, base+3});
}
}

Mesh MeshFactory::cube() {
    Mesh mesh;
    mesh.vertices.reserve(24);
    mesh.indices.reserve(36);
    addFace(mesh,{0,0,1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1});
    addFace(mesh,{0,0,-1},{1,-1,-1},{-1,-1,-1},{-1,1,-1},{1,1,-1});
    addFace(mesh,{-1,0,0},{-1,-1,-1},{-1,-1,1},{-1,1,1},{-1,1,-1});
    addFace(mesh,{1,0,0},{1,-1,1},{1,-1,-1},{1,1,-1},{1,1,1});
    addFace(mesh,{0,1,0},{-1,1,1},{1,1,1},{1,1,-1},{-1,1,-1});
    addFace(mesh,{0,-1,0},{-1,-1,-1},{1,-1,-1},{1,-1,1},{-1,-1,1});
    return mesh;
}

Mesh MeshFactory::sphere(unsigned int slices, unsigned int stacks) {
    slices = std::clamp(slices, 3U, 256U);
    stacks = std::clamp(stacks, 2U, 256U);
    Mesh mesh;
    mesh.vertices.reserve(static_cast<std::size_t>(slices+1U)*(stacks+1U));
    mesh.indices.reserve(static_cast<std::size_t>(slices)*stacks*6U);
    for (unsigned int y=0; y<=stacks; ++y) {
        const float v=static_cast<float>(y)/static_cast<float>(stacks);
        const float phi=v*pi;
        for (unsigned int x=0; x<=slices; ++x) {
            const float u=static_cast<float>(x)/static_cast<float>(slices);
            const float theta=u*2.0f*pi;
            const Vector3 normal{std::sin(phi)*std::cos(theta),
                                 std::cos(phi),
                                 std::sin(phi)*std::sin(theta)};
            mesh.vertices.push_back({normal,normal});
        }
    }
    for (unsigned int y=0; y<stacks; ++y) {
        for (unsigned int x=0; x<slices; ++x) {
            const std::uint32_t a=y*(slices+1U)+x;
            const std::uint32_t b=a+slices+1U;
            mesh.indices.insert(mesh.indices.end(),{a,b,a+1U,a+1U,b,b+1U});
        }
    }
    return mesh;
}

Mesh MeshFactory::plane() {
    Mesh mesh;
    mesh.vertices={
        {{-1,0,-1},{0,1,0}}, {{-1,0,1},{0,1,0}},
        {{1,0,1},{0,1,0}}, {{1,0,-1},{0,1,0}}
    };
    mesh.indices={0,1,2,0,2,3};
    return mesh;
}

Mesh MeshFactory::cylinder(unsigned int segments) {
    segments=std::clamp(segments,3U,256U);
    Mesh mesh;
    mesh.vertices.reserve(static_cast<std::size_t>(segments+1U)*4U+2U);
    mesh.indices.reserve(static_cast<std::size_t>(segments)*12U);
    for (unsigned int i=0;i<=segments;++i) {
        const float angle=2.0f*pi*static_cast<float>(i)/static_cast<float>(segments);
        const float x=std::cos(angle), z=std::sin(angle);
        const Vector3 normal{x,0,z};
        mesh.vertices.push_back({{x,-1,z},normal});
        mesh.vertices.push_back({{x,1,z},normal});
    }
    for (unsigned int i=0;i<segments;++i) {
        const std::uint32_t bottom=i*2U, top=bottom+1U;
        const std::uint32_t nextBottom=bottom+2U, nextTop=bottom+3U;
        mesh.indices.insert(mesh.indices.end(),{bottom,top,nextTop,bottom,nextTop,nextBottom});
    }

    const std::uint32_t topCenter=static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back({{0,1,0},{0,1,0}});
    const std::uint32_t topRing=static_cast<std::uint32_t>(mesh.vertices.size());
    for (unsigned int i=0;i<segments;++i) {
        const float angle=2.0f*pi*static_cast<float>(i)/static_cast<float>(segments);
        mesh.vertices.push_back({{std::cos(angle),1,std::sin(angle)},{0,1,0}});
    }
    const std::uint32_t bottomCenter=static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back({{0,-1,0},{0,-1,0}});
    const std::uint32_t bottomRing=static_cast<std::uint32_t>(mesh.vertices.size());
    for (unsigned int i=0;i<segments;++i) {
        const float angle=2.0f*pi*static_cast<float>(i)/static_cast<float>(segments);
        mesh.vertices.push_back({{std::cos(angle),-1,std::sin(angle)},{0,-1,0}});
    }
    for (unsigned int i=0;i<segments;++i) {
        const std::uint32_t next=(i+1U)%segments;
        mesh.indices.insert(mesh.indices.end(),{
            topCenter,topRing+next,topRing+i,
            bottomCenter,bottomRing+i,bottomRing+next
        });
    }
    return mesh;
}

} // namespace kix
