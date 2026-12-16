#pragma once
#include "kix/math/Camera3D.hpp"
#include "kix/render/Mesh.hpp"
#include <array>
#include <string>
#include <vector>
namespace kix {
struct SceneObjectSpec {
    PrimitiveType type{PrimitiveType::Cube};
    std::string name{"Cube"};
    Vector3 position{},rotationDegrees{},scale{1.0f,1.0f,1.0f};
    Material material{};
    Vector3 movePerSecond{},rotatePerSecondDegrees{};
    bool spin{false},collisionEnabled{false};
    std::string textureName;
};
struct KeyMapButton { std::string keyName{"KEY_A"}; float x{0.62f},y{0.62f}; };
struct SceneDocument {
    std::string name{"Main"};
    Camera3D camera{};
    std::vector<SceneObjectSpec> objects;
    std::array<KeyMapButton,16> keyMap{{
        {"KEY_W",0.67f,0.62f},{"KEY_A",0.67f,0.72f},{"KEY_S",0.75f,0.72f},{"KEY_D",0.83f,0.72f},
        {"KEY_SPACE",0.83f,0.62f},{"KEY_J",0.91f,0.62f},{"KEY_K",0.91f,0.72f},{"KEY_L",0.91f,0.82f},
        {"KEY_I",0.67f,0.82f},{"KEY_U",0.75f,0.82f},{"KEY_O",0.83f,0.82f},{"KEY_P",0.75f,0.62f},
        {"KEY_Q",0.67f,0.92f},{"KEY_E",0.75f,0.92f},{"KEY_R",0.83f,0.92f},{"KEY_F",0.91f,0.92f}
    }};
    bool skyboxEnabled{true};
};
} // namespace kix
