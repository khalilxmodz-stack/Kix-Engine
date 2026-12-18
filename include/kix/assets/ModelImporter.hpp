#pragma once

#include "kix/render/Mesh.hpp"
#include "kix/math/Matrix4.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace kix {

struct ImportedImage {
    std::string name;
    std::string sourcePath;
    int width{0};
    int height{0};
    std::vector<std::uint8_t> rgba;
};

struct ImportedMaterial {
    std::string name{"Default"};
    Material material{};
    int baseColorImage{-1};
};

struct ImportedNode {
    std::string name;
    int parentIndex{-1};
    Vector3 translation{};
    Quaternion rotation{};
    Vector3 scale{1.0f,1.0f,1.0f};
    Matrix4 matrix{Matrix4::identity()};
    bool hasMatrix{false};
};

struct ImportedSkin {
    std::string name;
    std::vector<std::uint32_t> joints;
    std::vector<Matrix4> inverseBindMatrices;
};

enum class AnimationTarget : std::uint8_t { Translation=0, Rotation=1, Scale=2 };
enum class AnimationInterpolation : std::uint8_t { Linear=0, Step=1, CubicSpline=2 };

struct ImportedAnimationChannel {
    std::uint32_t nodeIndex{0};
    AnimationTarget target{AnimationTarget::Translation};
    AnimationInterpolation interpolation{AnimationInterpolation::Linear};
    std::size_t components{3};
    std::vector<float> times;
    // CubicSpline stores [in tangent, value, out tangent] for every key.
    std::vector<float> values;
};

struct ImportedAnimation {
    std::string name;
    float duration{0.0f};
    std::vector<ImportedAnimationChannel> channels;
};

struct ImportedPrimitive {
    Mesh mesh;
    std::size_t materialIndex{0};
    int nodeIndex{-1};
    int skinIndex{-1};
    int vehicleWheelIndex{-1};
    Vector3 vehicleWheelCenter{};
    bool vehicleSteeringWheel{false};
};

struct ImportedModel {
    std::string sourcePath;
    Matrix4 modelTransform{Matrix4::identity()};
    std::vector<ImportedPrimitive> primitives;
    std::vector<ImportedMaterial> materials;
    std::vector<ImportedImage> images;
    std::vector<ImportedNode> nodes;
    std::vector<ImportedSkin> skins;
    std::vector<ImportedAnimation> animations;
};

class ModelImporter {
public:
    // OBJ remains static; glTF/GLB additionally imports JOINTS_0/WEIGHTS_0,
    // skin inverse-bind matrices and LINEAR/STEP/CUBICSPLINE animation tracks.
    static bool load(const std::string& path, ImportedModel& output, std::string* error = nullptr);
    static bool loadOBJ(const std::string& path, ImportedModel& output, std::string* error = nullptr);
    static bool loadGLTF(const std::string& path, ImportedModel& output, std::string* error = nullptr);
    static bool loadImage(const std::string& path, ImportedImage& output, std::string* error = nullptr);
};

// Evaluates one glTF animation clip into node world matrices. timeSeconds is wrapped
// when loop is true; missing channels retain the node's authored local transform.
bool evaluateAnimationPose(const ImportedModel& model,std::size_t animationIndex,
                           float timeSeconds,bool loop,std::vector<Matrix4>& worldMatrices) noexcept;

} // namespace kix
