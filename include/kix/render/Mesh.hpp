#pragma once
#include "kix/math/Vector3.hpp"
#include <cstdint>
#include <array>
#include <vector>
namespace kix {
enum class PrimitiveType : std::uint8_t { Cube=0,Sphere=1,Plane=2,Cylinder=3,Cone=4 };
struct Vertex {
    Vector3 position{};
    Vector3 normal{0.0f,1.0f,0.0f};
    float u{0.0f},v{0.0f};
    std::array<float,4> joints{{0.0f,0.0f,0.0f,0.0f}};
    std::array<float,4> weights{{0.0f,0.0f,0.0f,0.0f}};
};
struct Mesh { std::vector<Vertex> vertices; std::vector<std::uint32_t> indices; bool valid() const noexcept { return !vertices.empty()&&!indices.empty(); } };
struct Material { Vector3 baseColor{0.18f,0.68f,1.0f}; float roughness{0.62f}; float metallic{0.0f}; };
class MeshFactory { public: static Mesh cube(); static Mesh sphere(unsigned int slices=24,unsigned int stacks=16); static Mesh plane(); static Mesh cylinder(unsigned int segments=24); static Mesh cone(unsigned int segments=12); };
} // namespace kix
