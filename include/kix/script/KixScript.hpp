#pragma once
#include "kix/math/Vector3.hpp"
#include <string>
#include <vector>
namespace kix {
struct CubeSpec {
    std::string name{"Cube"};
    Vector3 position{};
    Vector3 rotationDegrees{};
    Vector3 scale{1.0f,1.0f,1.0f};
    Vector3 color{0.18f,0.68f,1.0f};
    bool spin{false};
};
struct SceneDocument {
    std::string name{"Main"};
    std::vector<CubeSpec> cubes;
};
class KixScript {
public:
    // Parses a tiny line-based scene language. On failure, output is unchanged.
    static bool parse(const std::string& source,SceneDocument& output,std::string* error=nullptr);
};
} // namespace kix
