#pragma once

#include "kix/render/Mesh.hpp"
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

struct ImportedPrimitive {
    Mesh mesh;
    std::size_t materialIndex{0};
};

struct ImportedModel {
    std::string sourcePath;
    std::vector<ImportedPrimitive> primitives;
    std::vector<ImportedMaterial> materials;
    std::vector<ImportedImage> images;
};

class ModelImporter {
public:
    // Imports static triangle meshes. Skinned animation and morph targets are intentionally
    // excluded from this game-runtime foundation and will be added with the animation system.
    static bool load(const std::string& path, ImportedModel& output, std::string* error = nullptr);
    static bool loadOBJ(const std::string& path, ImportedModel& output, std::string* error = nullptr);
    static bool loadGLTF(const std::string& path, ImportedModel& output, std::string* error = nullptr);
    static bool loadImage(const std::string& path, ImportedImage& output, std::string* error = nullptr);
};

} // namespace kix
