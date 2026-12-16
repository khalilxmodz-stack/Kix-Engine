#pragma once
#include "kix/math/Camera3D.hpp"
#include "kix/render/Mesh.hpp"
#include <string>
#include <vector>

namespace kix {

struct SceneObjectSpec {
    PrimitiveType type{PrimitiveType::Cube};
    std::string name{"Cube"};
    Vector3 position{};
    Vector3 rotationDegrees{};
    Vector3 scale{1.0f,1.0f,1.0f};
    Material material{};
    Vector3 movePerSecond{};
    Vector3 rotatePerSecondDegrees{};
    bool spin{false};
};

// Kept as an alias so existing 0.2 scene examples remain source-compatible.
using CubeSpec = SceneObjectSpec;

struct SceneDocument {
    std::string name{"Main"};
    Camera3D camera{};
    std::vector<SceneObjectSpec> objects;
    // Legacy cube-only view for projects written against Kix Engine 0.2.
    std::vector<CubeSpec> cubes;
};

class KixScript {
public:
    // Parsing is transactional: output is unchanged when a syntax error occurs.
    static bool parse(const std::string& source,SceneDocument& output,std::string* error=nullptr);
    static std::string serialize(const SceneDocument& scene);
};

} // namespace kix
