#include "kix/assets/ModelImporter.hpp"

#include "cgltf.h"
#include "stb_image.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <climits>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <fstream>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>

namespace kix {
namespace {

void setError(std::string* error, const std::string& message) {
    if (error) *error = message;
}

std::string lower(std::string value) {
    for (char& c : value) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return value;
}

bool readBytes(const std::string& path, std::vector<std::uint8_t>& bytes, std::string* error) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        setError(error, "Could not open asset: " + path);
        return false;
    }
    file.seekg(0, std::ios::end);
    const std::streamoff size = file.tellg();
    if (size <= 0 || size > static_cast<std::streamoff>(128U * 1024U * 1024U)) {
        setError(error, "Asset is empty or exceeds the 128 MiB import limit: " + path);
        return false;
    }
    file.seekg(0, std::ios::beg);
    bytes.resize(static_cast<std::size_t>(size));
    file.read(reinterpret_cast<char*>(bytes.data()), size);
    if (!file) {
        setError(error, "Could not read complete asset: " + path);
        return false;
    }
    return true;
}

bool decodeImageMemory(const std::uint8_t* data, std::size_t size,
                       const std::string& name, const std::string& sourcePath,
                       ImportedImage& output, std::string* error) {
    if (!data || size == 0 || size > static_cast<std::size_t>(INT_MAX)) {
        setError(error, "Invalid image data: " + name);
        return false;
    }
    int width = 0, height = 0, channels = 0;
    stbi_uc* pixels = stbi_load_from_memory(data, static_cast<int>(size),
                                             &width, &height, &channels, STBI_rgb_alpha);
    if (!pixels) {
        setError(error, std::string("PNG/JPEG decode failed: ") +
                        (stbi_failure_reason() ? stbi_failure_reason() : name.c_str()));
        return false;
    }
    const std::uint64_t pixelCount = static_cast<std::uint64_t>(width) *
                                     static_cast<std::uint64_t>(height);
    if (width < 1 || height < 1 || width > 4096 || height > 4096 ||
        pixelCount > 16ULL * 1024ULL * 1024ULL) {
        stbi_image_free(pixels);
        setError(error, "Image dimensions exceed 4096x4096 or 16 megapixels: " + name);
        return false;
    }
    output.name = name;
    output.sourcePath = sourcePath;
    output.width = width;
    output.height = height;
    output.rgba.resize(static_cast<std::size_t>(pixelCount) * 4U);
    // Flip to the bottom-left origin expected by OpenGL UV coordinates.
    const std::size_t rowBytes = static_cast<std::size_t>(width) * 4U;
    for (int y = 0; y < height; ++y) {
        const auto* source = pixels + static_cast<std::size_t>(height - 1 - y) * rowBytes;
        auto* destination = output.rgba.data() + static_cast<std::size_t>(y) * rowBytes;
        std::copy(source, source + rowBytes, destination);
    }
    stbi_image_free(pixels);
    return true;
}

std::vector<std::uint8_t> decodeBase64(const std::string& text) {
    static constexpr signed char table[256] = {
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,
        52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-1,-1,-1,
        -1,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,
        15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
        -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,
        41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1
    };
    std::vector<std::uint8_t> decoded;
    decoded.reserve(text.size() * 3U / 4U);
    unsigned int accumulator = 0;
    int bits = 0;
    for (unsigned char c : text) {
        if (c == '=') break;
        const signed char value = table[c];
        if (value < 0) {
            if (c == ' ' || c == '\n' || c == '\r' || c == '\t') continue;
            return {};
        }
        accumulator = (accumulator << 6U) | static_cast<unsigned int>(value);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            decoded.push_back(static_cast<std::uint8_t>((accumulator >> bits) & 0xffU));
        }
    }
    return decoded;
}

int ensureMaterial(ImportedModel& model, std::unordered_map<std::string, int>& indices,
                   const std::string& name) {
    const auto found = indices.find(name);
    if (found != indices.end()) return found->second;
    ImportedMaterial material;
    material.name = name.empty() ? "Default" : name;
    model.materials.push_back(material);
    const int index = static_cast<int>(model.materials.size() - 1U);
    indices.emplace(material.name, index);
    return index;
}

void readMtl(const std::filesystem::path& path, ImportedModel& model,
             std::unordered_map<std::string, int>& materialIndices) {
    std::ifstream input(path);
    if (!input) return;
    int current = -1;
    std::string line;
    while (std::getline(input, line)) {
        std::istringstream row(line);
        std::string command;
        row >> command;
        if (command.empty() || command[0] == '#') continue;
        if (command == "newmtl") {
            std::string name;
            row >> name;
            current = ensureMaterial(model, materialIndices, name);
        } else if (current >= 0 && command == "Kd") {
            row >> model.materials[static_cast<std::size_t>(current)].material.baseColor.x
                >> model.materials[static_cast<std::size_t>(current)].material.baseColor.y
                >> model.materials[static_cast<std::size_t>(current)].material.baseColor.z;
        } else if (current >= 0 && command == "Ns") {
            float shininess = 32.0f;
            row >> shininess;
            model.materials[static_cast<std::size_t>(current)].material.roughness =
                std::clamp(std::sqrt(2.0f / std::max(2.0f, shininess + 2.0f)), 0.045f, 1.0f);
        } else if (current >= 0 && command == "map_Kd") {
            std::string imageName;
            std::getline(row, imageName);
            const auto first = imageName.find_first_not_of(" \t");
            if (first != std::string::npos) {
                imageName = imageName.substr(first);
                ImportedImage image;
                std::string imageError;
                const std::filesystem::path imagePath = path.parent_path() / imageName;
                if (ModelImporter::loadImage(imagePath.string(), image, &imageError)) {
                    model.materials[static_cast<std::size_t>(current)].baseColorImage =
                        static_cast<int>(model.images.size());
                    model.images.push_back(std::move(image));
                }
            }
        }
    }
}

bool validIndex(int index, std::size_t size) {
    return index >= 0 && static_cast<std::size_t>(index) < size;
}

struct ObjIndex {
    int position{-1};
    int uv{-1};
    int normal{-1};
};

bool parseObjIndex(const std::string& token, std::size_t positions,
                   std::size_t uvs, std::size_t normals, ObjIndex& out) {
    std::array<std::string, 3> fields{};
    std::size_t field = 0;
    std::size_t start = 0;
    for (std::size_t i = 0; i <= token.size(); ++i) {
        if (i == token.size() || token[i] == '/') {
            if (field < fields.size()) fields[field++] = token.substr(start, i - start);
            start = i + 1;
        }
    }
    auto convert = [](const std::string& value, std::size_t count, int& target) {
        if (value.empty()) { target = -1; return true; }
        try {
            const int raw = std::stoi(value);
            if (raw == 0) return false;
            const long long resolved = raw > 0 ? static_cast<long long>(raw - 1)
                                                : static_cast<long long>(count) + raw;
            if (resolved < 0 || resolved >= static_cast<long long>(count)) return false;
            target = static_cast<int>(resolved);
            return true;
        } catch (...) { return false; }
    };
    return convert(fields[0], positions, out.position) && out.position >= 0 &&
           convert(fields[1], uvs, out.uv) && convert(fields[2], normals, out.normal);
}

Vector3 transformPoint(const float* m, const Vector3& p) {
    return {
        m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
        m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
        m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]
    };
}
Vector3 transformNormal(const float* m, const Vector3& n) {
    return Vector3{m[0] * n.x + m[4] * n.y + m[8] * n.z,
                   m[1] * n.x + m[5] * n.y + m[9] * n.z,
                   m[2] * n.x + m[6] * n.y + m[10] * n.z}.normalized();
}

bool importGltfPrimitive(const cgltf_primitive& primitive,
                         int nodeIndex,int skinIndex,std::size_t skinJointCount,
                         ImportedModel& output,std::string* error) {
    if (primitive.type != cgltf_primitive_type_triangles &&
        primitive.type != cgltf_primitive_type_triangle_strip &&
        primitive.type != cgltf_primitive_type_triangle_fan) return true;

    const cgltf_accessor* positions = nullptr;
    const cgltf_accessor* normals = nullptr;
    const cgltf_accessor* texcoords = nullptr;
    const cgltf_accessor* joints = nullptr;
    const cgltf_accessor* weights = nullptr;
    for (cgltf_size i = 0; i < primitive.attributes_count; ++i) {
        const auto& attribute = primitive.attributes[i];
        if (attribute.index != 0) continue;
        if (attribute.type == cgltf_attribute_type_position) positions = attribute.data;
        else if (attribute.type == cgltf_attribute_type_normal) normals = attribute.data;
        else if (attribute.type == cgltf_attribute_type_texcoord) texcoords = attribute.data;
        else if (attribute.type == cgltf_attribute_type_joints) joints = attribute.data;
        else if (attribute.type == cgltf_attribute_type_weights) weights = attribute.data;
    }
    if (!positions || positions->type != cgltf_type_vec3 || positions->count == 0 ||
        positions->count > 2U * 1024U * 1024U) {
        setError(error, "glTF primitive has missing or unsupported POSITION data");
        return false;
    }

    const std::size_t vertexCount = positions->count;
    std::vector<float> positionValues(vertexCount * 3U);
    if (cgltf_accessor_unpack_floats(positions, positionValues.data(), positionValues.size()) !=
        positionValues.size()) {
        setError(error, "Could not unpack glTF POSITION accessor");
        return false;
    }
    std::vector<float> normalValues;
    if (normals && normals->type == cgltf_type_vec3 && normals->count == vertexCount) {
        normalValues.resize(vertexCount * 3U);
        if (cgltf_accessor_unpack_floats(normals, normalValues.data(), normalValues.size()) !=
            normalValues.size()) normalValues.clear();
    }
    std::vector<float> jointValues, weightValues;
    if (skinIndex >= 0) {
        if (!joints || !weights || joints->type != cgltf_type_vec4 ||
            weights->type != cgltf_type_vec4 || joints->count != vertexCount ||
            weights->count != vertexCount || skinJointCount == 0U || skinJointCount > 256U) {
            setError(error, "Skinned glTF primitive requires matching JOINTS_0/WEIGHTS_0 and 1..256 skin joints");
            return false;
        }
        jointValues.resize(vertexCount * 4U);
        weightValues.resize(vertexCount * 4U);
        if (cgltf_accessor_unpack_floats(joints,jointValues.data(),jointValues.size()) != jointValues.size() ||
            cgltf_accessor_unpack_floats(weights,weightValues.data(),weightValues.size()) != weightValues.size()) {
            setError(error,"Could not unpack glTF skin vertex attributes");
            return false;
        }
    }
    std::vector<float> uvValues;
    if (texcoords && texcoords->type == cgltf_type_vec2 && texcoords->count == vertexCount) {
        uvValues.resize(vertexCount * 2U);
        if (cgltf_accessor_unpack_floats(texcoords, uvValues.data(), uvValues.size()) !=
            uvValues.size()) uvValues.clear();
    }

    Mesh mesh;
    mesh.vertices.reserve(vertexCount);
    for (std::size_t i = 0; i < vertexCount; ++i) {
        const Vector3 p{positionValues[i * 3U], positionValues[i * 3U + 1U],
                        positionValues[i * 3U + 2U]};
        Vector3 normal{0.0f, 1.0f, 0.0f};
        if (!normalValues.empty()) {
            normal = {normalValues[i * 3U], normalValues[i * 3U + 1U],
                      normalValues[i * 3U + 2U]};
        }
        const float u = uvValues.empty() ? 0.0f : uvValues[i * 2U];
        const float v = uvValues.empty() ? 0.0f : uvValues[i * 2U + 1U];
        Vertex vertex;
        // Keep glTF vertices mesh-local; the renderer composes the node hierarchy once.
        vertex.position=p;
        vertex.normal=normal.normalized();
        vertex.u=u;vertex.v=v;
        if(skinIndex>=0) {
            float totalWeight=0.0f;
            for(std::size_t influence=0;influence<4U;++influence) {
                const float rawJoint=jointValues[i*4U+influence];
                const float rawWeight=weightValues[i*4U+influence];
                if(!std::isfinite(rawJoint)||!std::isfinite(rawWeight)||rawWeight<0.0f||
                   rawJoint<0.0f||rawJoint>static_cast<float>(skinJointCount-1U)||
                   std::abs(rawJoint-std::round(rawJoint))>0.001f) {
                    setError(error,"glTF skin contains an invalid joint index or vertex weight");
                    return false;
                }
                vertex.joints[influence]=rawJoint;
                vertex.weights[influence]=rawWeight;
                totalWeight+=rawWeight;
            }
            if(totalWeight<=1.0e-8f) { vertex.joints[0]=0.0f;vertex.weights[0]=1.0f; }
            else for(float& weight:vertex.weights) weight/=totalWeight;
        }
        mesh.vertices.push_back(vertex);
    }

    std::vector<std::uint32_t> sourceIndices;
    if (primitive.indices) {
        const cgltf_accessor* accessor = primitive.indices;
        if (accessor->count > 6U * 1024U * 1024U) {
            setError(error, "glTF index accessor exceeds the import limit");
            return false;
        }
        sourceIndices.reserve(accessor->count);
        for (cgltf_size i = 0; i < accessor->count; ++i) {
            const cgltf_size index = cgltf_accessor_read_index(accessor, i);
            if (index >= vertexCount || index > std::numeric_limits<std::uint32_t>::max()) {
                setError(error, "glTF index references a vertex outside POSITION");
                return false;
            }
            sourceIndices.push_back(static_cast<std::uint32_t>(index));
        }
    } else {
        sourceIndices.reserve(vertexCount);
        for (std::size_t i = 0; i < vertexCount; ++i)
            sourceIndices.push_back(static_cast<std::uint32_t>(i));
    }

    if (primitive.type == cgltf_primitive_type_triangles) {
        const std::size_t triangleIndexCount = sourceIndices.size() - sourceIndices.size() % 3U;
        mesh.indices.assign(sourceIndices.begin(), sourceIndices.begin() +
                            static_cast<std::ptrdiff_t>(triangleIndexCount));
    } else if (primitive.type == cgltf_primitive_type_triangle_strip) {
        for (std::size_t i = 2; i < sourceIndices.size(); ++i) {
            if ((i & 1U) == 0U)
                mesh.indices.insert(mesh.indices.end(), {sourceIndices[i - 2U], sourceIndices[i - 1U], sourceIndices[i]});
            else
                mesh.indices.insert(mesh.indices.end(), {sourceIndices[i - 1U], sourceIndices[i - 2U], sourceIndices[i]});
        }
    } else {
        for (std::size_t i = 2; i < sourceIndices.size(); ++i)
            mesh.indices.insert(mesh.indices.end(), {sourceIndices[0], sourceIndices[i - 1U], sourceIndices[i]});
    }

    if (!mesh.valid()) {
        setError(error, "glTF primitive contains no triangle geometry");
        return false;
    }
    output.primitives.push_back({std::move(mesh),0U,nodeIndex,skinIndex});
    return true;
}

} // namespace

bool ModelImporter::loadImage(const std::string& path, ImportedImage& output, std::string* error) {
    std::vector<std::uint8_t> bytes;
    if (!readBytes(path, bytes, error)) return false;
    return decodeImageMemory(bytes.data(), bytes.size(),
                             std::filesystem::path(path).filename().string(), path, output, error);
}

bool ModelImporter::load(const std::string& path, ImportedModel& output, std::string* error) {
    const std::string extension = lower(std::filesystem::path(path).extension().string());
    if (extension == ".obj") return loadOBJ(path, output, error);
    if (extension == ".gltf" || extension == ".glb") return loadGLTF(path, output, error);
    setError(error, "Unsupported model format (expected OBJ, glTF or GLB): " + path);
    return false;
}

bool ModelImporter::loadOBJ(const std::string& path, ImportedModel& output, std::string* error) {
    std::ifstream input(path);
    if (!input) {
        setError(error, "Could not open OBJ model: " + path);
        return false;
    }
    ImportedModel parsed;
    parsed.sourcePath = path;
    std::vector<Vector3> positions, normals;
    std::vector<std::array<float, 2>> uvs;
    std::unordered_map<std::string, int> materialIndices;
    const int defaultMaterial = ensureMaterial(parsed, materialIndices, "Default");
    int activeMaterial = defaultMaterial;
    Mesh mesh;
    std::unordered_map<std::string, std::uint32_t> vertexMap;
    std::vector<Vector3> generatedNormals;
    std::vector<bool> hasNormal;

    auto flush = [&]() {
        if (mesh.valid()) {
            for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
                if (!hasNormal[i]) mesh.vertices[i].normal = generatedNormals[i].normalized();
                if (mesh.vertices[i].normal.lengthSquared() < 1.0e-8f)
                    mesh.vertices[i].normal = {0.0f, 1.0f, 0.0f};
            }
            parsed.primitives.push_back({std::move(mesh), static_cast<std::size_t>(activeMaterial)});
        }
        mesh = Mesh{};
        vertexMap.clear();
        generatedNormals.clear();
        hasNormal.clear();
    };

    std::string line;
    while (std::getline(input, line)) {
        std::istringstream row(line);
        std::string command;
        row >> command;
        if (command.empty() || command[0] == '#') continue;
        if (command == "v") {
            Vector3 value;
            if (!(row >> value.x >> value.y >> value.z) ||
                !std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z)) {
                setError(error, "Invalid OBJ vertex in " + path);
                return false;
            }
            positions.push_back(value);
        } else if (command == "vn") {
            Vector3 value;
            if (!(row >> value.x >> value.y >> value.z)) {
                setError(error, "Invalid OBJ normal in " + path);
                return false;
            }
            normals.push_back(value.normalized());
        } else if (command == "vt") {
            std::array<float, 2> value{};
            if (!(row >> value[0] >> value[1])) {
                setError(error, "Invalid OBJ texture coordinate in " + path);
                return false;
            }
            uvs.push_back(value);
        } else if (command == "mtllib") {
            std::string file;
            std::getline(row, file);
            const auto first = file.find_first_not_of(" \t");
            if (first != std::string::npos)
                readMtl(std::filesystem::path(path).parent_path() / file.substr(first),
                        parsed, materialIndices);
        } else if (command == "usemtl") {
            flush();
            std::string name;
            row >> name;
            activeMaterial = ensureMaterial(parsed, materialIndices, name);
        } else if (command == "o" || command == "g") {
            flush();
        } else if (command == "f") {
            std::vector<std::uint32_t> face;
            std::string token;
            while (row >> token) {
                ObjIndex index;
                if (!parseObjIndex(token, positions.size(), uvs.size(), normals.size(), index)) {
                    setError(error, "Invalid OBJ face index in " + path);
                    return false;
                }
                const std::string key = std::to_string(index.position) + "/" +
                                         std::to_string(index.uv) + "/" +
                                         std::to_string(index.normal);
                auto found = vertexMap.find(key);
                std::uint32_t vertexIndex = 0;
                if (found == vertexMap.end()) {
                    if (mesh.vertices.size() >= 2U * 1024U * 1024U) {
                        setError(error, "OBJ model exceeds the vertex import limit");
                        return false;
                    }
                    const Vector3 p = positions[static_cast<std::size_t>(index.position)];
                    const auto uv = validIndex(index.uv, uvs.size())
                        ? uvs[static_cast<std::size_t>(index.uv)] : std::array<float, 2>{0.0f, 0.0f};
                    const bool explicitNormal = validIndex(index.normal, normals.size());
                    const Vector3 n = explicitNormal ? normals[static_cast<std::size_t>(index.normal)]
                                                     : Vector3{};
                    vertexIndex = static_cast<std::uint32_t>(mesh.vertices.size());
                    mesh.vertices.push_back({p, n, uv[0], uv[1]});
                    generatedNormals.push_back({});
                    hasNormal.push_back(explicitNormal);
                    vertexMap.emplace(key, vertexIndex);
                } else {
                    vertexIndex = found->second;
                }
                face.push_back(vertexIndex);
            }
            if (face.size() < 3U) continue;
            for (std::size_t i = 2; i < face.size(); ++i) {
                const std::uint32_t a = face[0], b = face[i - 1U], c = face[i];
                mesh.indices.insert(mesh.indices.end(), {a, b, c});
                const Vector3 edge1 = mesh.vertices[b].position - mesh.vertices[a].position;
                const Vector3 edge2 = mesh.vertices[c].position - mesh.vertices[a].position;
                const Vector3 faceNormal = Vector3::cross(edge1, edge2);
                if (!hasNormal[a]) generatedNormals[a] += faceNormal;
                if (!hasNormal[b]) generatedNormals[b] += faceNormal;
                if (!hasNormal[c]) generatedNormals[c] += faceNormal;
            }
        }
    }
    flush();
    if (parsed.primitives.empty()) {
        setError(error, "OBJ file contains no supported triangle faces: " + path);
        return false;
    }
    output = std::move(parsed);
    if (error) error->clear();
    return true;
}

bool ModelImporter::loadGLTF(const std::string& path, ImportedModel& output, std::string* error) {
    cgltf_options options{};
    cgltf_data* data = nullptr;
    if (cgltf_parse_file(&options, path.c_str(), &data) != cgltf_result_success || !data) {
        setError(error, "Could not parse glTF/GLB file: " + path);
        if (data) cgltf_free(data);
        return false;
    }
    const auto freeData = [&]() { cgltf_free(data); };
    if (cgltf_load_buffers(&options, data, path.c_str()) != cgltf_result_success) {
        setError(error, "Could not load glTF buffers for: " + path);
        freeData();
        return false;
    }
    if (data->asset.version && std::string(data->asset.version).rfind("2.", 0) != 0) {
        setError(error, "Only glTF 2.x assets are supported");
        freeData();
        return false;
    }

    ImportedModel parsed;
    parsed.sourcePath = path;
    const std::filesystem::path parent = std::filesystem::path(path).parent_path();

    parsed.nodes.reserve(data->nodes_count);
    for(cgltf_size i=0;i<data->nodes_count;++i) {
        const cgltf_node& source=data->nodes[i];
        ImportedNode node;
        node.name=source.name?source.name:("Node "+std::to_string(i));
        node.translation=source.has_translation?Vector3{source.translation[0],source.translation[1],source.translation[2]}:Vector3{};
        node.rotation=source.has_rotation?Quaternion{source.rotation[0],source.rotation[1],source.rotation[2],source.rotation[3]}.normalized():Quaternion{};
        node.scale=source.has_scale?Vector3{source.scale[0],source.scale[1],source.scale[2]}:Vector3{1,1,1};
        node.hasMatrix=source.has_matrix!=0;
        float local[16];
        cgltf_node_transform_local(&source,local);
        for(int k=0;k<16;++k) node.matrix.data()[k]=local[k];
        if(source.parent) {
            const std::ptrdiff_t parentIndex=source.parent-data->nodes;
            if(parentIndex<0||static_cast<cgltf_size>(parentIndex)>=data->nodes_count) {
                setError(error,"glTF node parent pointer is outside the node array");
                freeData();
                return false;
            }
            node.parentIndex=static_cast<int>(parentIndex);
        }
        parsed.nodes.push_back(std::move(node));
    }

    // Build parent links from each node's child list. Some exported glTF files do
    // not populate cgltf_node::parent during parsing, although their child arrays
    // are valid; the engine hierarchy, wheel-pivot detection and pose evaluator all
    // need the explicit parent relation.
    for(cgltf_size parentIndex=0;parentIndex<data->nodes_count;++parentIndex) {
        const cgltf_node& sourceParent=data->nodes[parentIndex];
        for(cgltf_size childIndex=0;childIndex<sourceParent.children_count;++childIndex) {
            const cgltf_node* child=sourceParent.children[childIndex];
            if(!child)continue;
            const std::ptrdiff_t childOffset=child-data->nodes;
            if(childOffset<0||static_cast<cgltf_size>(childOffset)>=data->nodes_count) {
                setError(error,"glTF node child pointer is outside the node array");
                freeData();
                return false;
            }
            parsed.nodes[static_cast<std::size_t>(childOffset)].parentIndex=static_cast<int>(parentIndex);
        }
    }

    parsed.skins.reserve(data->skins_count);
    for(cgltf_size i=0;i<data->skins_count;++i) {
        const cgltf_skin& source=data->skins[i];
        if(source.joints_count==0||source.joints_count>256U) {
            setError(error,"glTF skin joint count must be between 1 and 256 for mobile GPU skinning");
            freeData();
            return false;
        }
        ImportedSkin skin;
        skin.name=source.name?source.name:("Skin "+std::to_string(i));
        skin.joints.reserve(source.joints_count);
        for(cgltf_size j=0;j<source.joints_count;++j) {
            const std::ptrdiff_t index=source.joints[j]-data->nodes;
            if(index<0||static_cast<cgltf_size>(index)>=data->nodes_count) {
                setError(error,"glTF skin references a joint outside the node array");
                freeData();
                return false;
            }
            skin.joints.push_back(static_cast<std::uint32_t>(index));
        }
        skin.inverseBindMatrices.assign(source.joints_count,Matrix4::identity());
        if(source.inverse_bind_matrices) {
            std::vector<float> matrices(source.joints_count*16U);
            if(source.inverse_bind_matrices->type!=cgltf_type_mat4||
               source.inverse_bind_matrices->count!=source.joints_count||
               cgltf_accessor_unpack_floats(source.inverse_bind_matrices,matrices.data(),matrices.size())!=matrices.size()) {
                setError(error,"glTF inverse bind matrix accessor is invalid");
                freeData();
                return false;
            }
            for(cgltf_size j=0;j<source.joints_count;++j)
                for(std::size_t k=0;k<16U;++k)
                    skin.inverseBindMatrices[j].data()[k]=matrices[static_cast<std::size_t>(j)*16U+k];
        }
        parsed.skins.push_back(std::move(skin));
    }

    parsed.animations.reserve(data->animations_count);
    for(cgltf_size i=0;i<data->animations_count;++i) {
        const cgltf_animation& source=data->animations[i];
        ImportedAnimation animation;
        animation.name=source.name?source.name:("Animation "+std::to_string(i));
        for(cgltf_size c=0;c<source.channels_count;++c) {
            const cgltf_animation_channel& sourceChannel=source.channels[c];
            if(!sourceChannel.target_node||!sourceChannel.sampler||!sourceChannel.sampler->input||
               !sourceChannel.sampler->output) continue;
            const std::ptrdiff_t nodeIndex=sourceChannel.target_node-data->nodes;
            if(nodeIndex<0||static_cast<cgltf_size>(nodeIndex)>=data->nodes_count) continue;
            ImportedAnimationChannel channel;
            channel.nodeIndex=static_cast<std::uint32_t>(nodeIndex);
            if(sourceChannel.target_path==cgltf_animation_path_type_translation) {
                channel.target=AnimationTarget::Translation;channel.components=3U;
            } else if(sourceChannel.target_path==cgltf_animation_path_type_rotation) {
                channel.target=AnimationTarget::Rotation;channel.components=4U;
            } else if(sourceChannel.target_path==cgltf_animation_path_type_scale) {
                channel.target=AnimationTarget::Scale;channel.components=3U;
            } else {
                // Morph-weight animation requires a separate morph-target pipeline.
                continue;
            }
            const cgltf_animation_sampler& sampler=*sourceChannel.sampler;
            if(sampler.input->type!=cgltf_type_scalar||sampler.input->count==0||
               sampler.input->count>100000U) {
                setError(error,"glTF animation input accessor is invalid or too large");
                freeData();
                return false;
            }
            channel.times.resize(sampler.input->count);
            if(cgltf_accessor_unpack_floats(sampler.input,channel.times.data(),channel.times.size())!=channel.times.size()) {
                setError(error,"Could not read glTF animation key times");
                freeData();
                return false;
            }
            for(std::size_t k=0;k<channel.times.size();++k) {
                if(!std::isfinite(channel.times[k])||channel.times[k]<0.0f||
                   (k>0&&channel.times[k]<=channel.times[k-1])) {
                    setError(error,"glTF animation key times must be finite, non-negative and sorted");
                    freeData();
                    return false;
                }
            }
            channel.interpolation=sampler.interpolation==cgltf_interpolation_type_step?
                AnimationInterpolation::Step:(sampler.interpolation==cgltf_interpolation_type_cubic_spline?
                AnimationInterpolation::CubicSpline:AnimationInterpolation::Linear);
            const std::size_t multiplier=channel.interpolation==AnimationInterpolation::CubicSpline?3U:1U;
            const std::size_t expected=channel.times.size()*channel.components*multiplier;
            const cgltf_type expectedType=channel.components==4U?cgltf_type_vec4:cgltf_type_vec3;
            if(sampler.output->type!=expectedType||
               sampler.output->count*static_cast<std::size_t>(cgltf_num_components(sampler.output->type))!=expected) {
                setError(error,"glTF animation output accessor does not match the target path and key count");
                freeData();
                return false;
            }
            channel.values.resize(expected);
            if(cgltf_accessor_unpack_floats(sampler.output,channel.values.data(),channel.values.size())!=channel.values.size()) {
                setError(error,"Could not read glTF animation output values");
                freeData();
                return false;
            }
            for(float value:channel.values) if(!std::isfinite(value)) {
                setError(error,"glTF animation contains a non-finite key value");
                freeData();
                return false;
            }
            animation.duration=std::max(animation.duration,channel.times.back());
            animation.channels.push_back(std::move(channel));
        }
        parsed.animations.push_back(std::move(animation));
    }
    parsed.images.reserve(data->images_count);
    for (cgltf_size i = 0; i < data->images_count; ++i) {
        const cgltf_image& image = data->images[i];
        ImportedImage imported;
        bool ok = false;
        std::string imageError;
        std::string imageName = image.name ? image.name : ("image_" + std::to_string(i));
        if (image.uri) {
            const std::string uri = image.uri;
            const std::string prefix = "base64,";
            const auto marker = uri.find(prefix);
            if (uri.rfind("data:", 0) == 0 && marker != std::string::npos) {
                const auto bytes = decodeBase64(uri.substr(marker + prefix.size()));
                ok = decodeImageMemory(bytes.data(), bytes.size(), imageName, path, imported, &imageError);
            } else if (uri.rfind("data:", 0) != 0) {
                const auto imagePath = parent / uri;
                ok = ModelImporter::loadImage(imagePath.string(), imported, &imageError);
                if(!ok) imageName=imagePath.string();
            }
        } else if (image.buffer_view && image.buffer_view->buffer &&
                   image.buffer_view->buffer->data) {
            const auto* bytes = static_cast<const std::uint8_t*>(image.buffer_view->buffer->data) +
                                image.buffer_view->offset;
            ok = decodeImageMemory(bytes, image.buffer_view->size, imageName, path, imported, &imageError);
        }
        if (ok) {
            parsed.images.push_back(std::move(imported));
        } else {
            // Keep a stable image-index mapping, but never hide a failed texture import.
            std::fprintf(stderr,"KIX_GLTF_IMAGE_IMPORT_FAILED: model=%s image=%s reason=%s\n",
                         path.c_str(),imageName.c_str(),
                         imageError.empty()?"image has no supported URI or buffer view":imageError.c_str());
            parsed.images.emplace_back();
        }
    }

    if (data->materials_count == 0) {
        parsed.materials.push_back(ImportedMaterial{});
    } else {
        parsed.materials.reserve(data->materials_count);
        for (cgltf_size i = 0; i < data->materials_count; ++i) {
            const cgltf_material& source = data->materials[i];
            ImportedMaterial material;
            material.name = source.name ? source.name : ("Material " + std::to_string(i));
            if (source.has_pbr_metallic_roughness) {
                const auto& pbr = source.pbr_metallic_roughness;
                material.material.baseColor = {pbr.base_color_factor[0], pbr.base_color_factor[1],
                                               pbr.base_color_factor[2]};
                material.material.metallic = std::clamp(pbr.metallic_factor, 0.0f, 1.0f);
                material.material.roughness = std::clamp(pbr.roughness_factor, 0.045f, 1.0f);
                if (pbr.base_color_texture.texture && pbr.base_color_texture.texture->image) {
                    const auto* image = pbr.base_color_texture.texture->image;
                    if (image >= data->images && image < data->images + data->images_count)
                        material.baseColorImage = static_cast<int>(image - data->images);
                }
            } else if (source.has_pbr_specular_glossiness) {
                // Sketchfab's Offroad Car uses the required KHR_materials_pbrSpecularGlossiness
                // extension. Its diffuse texture is the visible albedo/base-colour map.
                const auto& pbr = source.pbr_specular_glossiness;
                material.material.baseColor = {pbr.diffuse_factor[0], pbr.diffuse_factor[1],
                                               pbr.diffuse_factor[2]};
                material.material.metallic = 0.08f;
                material.material.roughness = std::clamp(1.0f - pbr.glossiness_factor,
                                                         0.08f, 1.0f);
                if (pbr.diffuse_texture.texture && pbr.diffuse_texture.texture->image) {
                    const auto* image = pbr.diffuse_texture.texture->image;
                    if (image >= data->images && image < data->images + data->images_count)
                        material.baseColorImage = static_cast<int>(image - data->images);
                }
            }
            parsed.materials.push_back(std::move(material));
        }
    }

    std::vector<Matrix4> importedNodeWorld(parsed.nodes.size(),Matrix4::identity());
    std::vector<unsigned char> importedNodeState(parsed.nodes.size(),0U);
    std::function<void(std::size_t)> buildImportedNodeWorld=[&](std::size_t index) {
        if(index>=parsed.nodes.size()||importedNodeState[index]==2U)return;
        if(importedNodeState[index]==1U)return;
        importedNodeState[index]=1U;
        const int parentIndex=parsed.nodes[index].parentIndex;
        if(parentIndex>=0&&static_cast<std::size_t>(parentIndex)<parsed.nodes.size()) {
            const std::size_t parent=static_cast<std::size_t>(parentIndex);
            buildImportedNodeWorld(parent);
            importedNodeWorld[index]=importedNodeWorld[parent]*parsed.nodes[index].matrix;
        } else importedNodeWorld[index]=parsed.nodes[index].matrix;
        importedNodeState[index]=2U;
    };
    for(std::size_t i=0;i<parsed.nodes.size();++i)buildImportedNodeWorld(i);

    const bool preserveStaticNodeHierarchy=lower(path).find("new_car")!=std::string::npos;
    bool importedAny = false;
    for (cgltf_size n = 0; n < data->nodes_count; ++n) {
        const cgltf_node& node = data->nodes[n];
        if (!node.mesh) continue;
        for (cgltf_size p = 0; p < node.mesh->primitives_count; ++p) {
            const std::size_t before = parsed.primitives.size();
            int skinIndex=-1;
            std::size_t skinJointCount=0U;
            if(node.skin) {
                const std::ptrdiff_t candidate=node.skin-data->skins;
                if(candidate<0||static_cast<cgltf_size>(candidate)>=data->skins_count) {
                    setError(error,"glTF mesh node references a skin outside the skin array");
                    freeData();
                    return false;
                }
                skinIndex=static_cast<int>(candidate);
                skinJointCount=node.skin->joints_count;
            }
            const int importedNodeIndex=(skinIndex>=0||preserveStaticNodeHierarchy)
                ?static_cast<int>(n):-1;
            if (!importGltfPrimitive(node.mesh->primitives[p],
                                     importedNodeIndex,skinIndex,skinJointCount,
                                     parsed,error)) {
                freeData();
                return false;
            }
            if (parsed.primitives.size() > before) {
                ImportedPrimitive& imported = parsed.primitives.back();
                if (node.mesh->primitives[p].material && data->materials_count > 0) {
                    const auto* sourceMaterial = node.mesh->primitives[p].material;
                    if (sourceMaterial >= data->materials &&
                        sourceMaterial < data->materials + data->materials_count)
                        imported.materialIndex = static_cast<std::size_t>(sourceMaterial - data->materials);
                }
                // Static models except the Offroad car bake transforms and merge by material.
                // The Offroad car keeps node-local meshes so its four wheel groups animate.
                if(skinIndex<0&&!preserveStaticNodeHierarchy&&
                   static_cast<std::size_t>(n)<importedNodeWorld.size()) {
                    const Matrix4& nodeWorld=importedNodeWorld[static_cast<std::size_t>(n)];
                    for(auto& vertex:imported.mesh.vertices) {
                        vertex.position=nodeWorld.transformPoint(vertex.position);
                        vertex.normal=transformNormal(nodeWorld.data(),vertex.normal);
                    }
                }
                importedAny = true;
            }
        }
    }
    if (!importedAny) {
        for (cgltf_size m = 0; m < data->meshes_count; ++m) {
            for (cgltf_size p = 0; p < data->meshes[m].primitives_count; ++p) {
                const std::size_t before = parsed.primitives.size();
                if (!importGltfPrimitive(data->meshes[m].primitives[p],-1,-1,0U,parsed,error)) {
                    freeData();
                    return false;
                }
                if (parsed.primitives.size() > before) {
                    ImportedPrimitive& imported = parsed.primitives.back();
                    const auto* sourceMaterial = data->meshes[m].primitives[p].material;
                    if (sourceMaterial && data->materials_count > 0 &&
                        sourceMaterial >= data->materials && sourceMaterial < data->materials + data->materials_count)
                        imported.materialIndex = static_cast<std::size_t>(sourceMaterial - data->materials);
                    importedAny = true;
                }
            }
        }
    }
    freeData();
    if (!importedAny) {
        setError(error, "glTF/GLB contains no supported triangle meshes: " + path);
        return false;
    }

    // Merge glTF submeshes by material/node/skin before GPU upload to reduce
    // mobile draw calls while preserving the full node hierarchy for rendering.
    const std::size_t originalPrimitiveCount=parsed.primitives.size();
    using PrimitiveKey=std::array<std::size_t,3>;
    std::map<PrimitiveKey,std::size_t> mergedLookup;
    std::vector<ImportedPrimitive> compacted;
    compacted.reserve(std::min<std::size_t>(parsed.primitives.size(),64U));
    for(auto& source:parsed.primitives) {
        const PrimitiveKey key{{source.materialIndex,
            static_cast<std::size_t>(source.nodeIndex+1),
            static_cast<std::size_t>(source.skinIndex+1)}};
        const auto found=mergedLookup.find(key);
        if(found==mergedLookup.end()) {
            const std::size_t index=compacted.size();
            mergedLookup.emplace(key,index);
            compacted.push_back(std::move(source));
            continue;
        }
        Mesh& target=compacted[found->second].mesh;
        const std::size_t maxVertices=static_cast<std::size_t>(
            std::numeric_limits<std::uint32_t>::max());
        if(source.mesh.vertices.size()>maxVertices-target.vertices.size()) {
            setError(error,"glTF merged primitive exceeds the 32-bit vertex index limit");
            return false;
        }
        const std::uint32_t base=static_cast<std::uint32_t>(target.vertices.size());
        target.vertices.insert(target.vertices.end(),
                               source.mesh.vertices.begin(),source.mesh.vertices.end());
        target.indices.reserve(target.indices.size()+source.mesh.indices.size());
        for(const std::uint32_t index:source.mesh.indices) {
            if(index>=source.mesh.vertices.size()) {
                setError(error,"glTF primitive contains an out-of-range index during compaction");
                return false;
            }
            target.indices.push_back(base+index);
        }
    }
    parsed.primitives=std::move(compacted);

    // The Sketchfab Offroad Car uses a diagonal local forward axis and metre fractions.
    // Build its full node hierarchy, then apply one global correction matrix to the
    // entire model: center it, align the front to engine -Z, and scale to road-car size.
    if (lower(path).find("new_car") != std::string::npos && parsed.skins.empty()) {
        std::vector<std::vector<std::size_t>> children(parsed.nodes.size());
        for(std::size_t i=0;i<parsed.nodes.size();++i) {
            const int parentIndex=parsed.nodes[i].parentIndex;
            if(parentIndex>=0&&static_cast<std::size_t>(parentIndex)<children.size())
                children[static_cast<std::size_t>(parentIndex)].push_back(i);
        }
        std::vector<Matrix4> nodeWorld(parsed.nodes.size(),Matrix4::identity());
        std::vector<unsigned char> visitState(parsed.nodes.size(),0U);
        std::function<void(std::size_t)> buildWorld=[&](std::size_t index) {
            if(index>=parsed.nodes.size()||visitState[index]==2U)return;
            if(visitState[index]==1U)return;
            visitState[index]=1U;
            const int parentIndex=parsed.nodes[index].parentIndex;
            if(parentIndex>=0&&static_cast<std::size_t>(parentIndex)<parsed.nodes.size()) {
                const std::size_t parent=static_cast<std::size_t>(parentIndex);
                buildWorld(parent);
                nodeWorld[index]=nodeWorld[parent]*parsed.nodes[index].matrix;
            } else nodeWorld[index]=parsed.nodes[index].matrix;
            visitState[index]=2U;
        };
        for(std::size_t i=0;i<parsed.nodes.size();++i)buildWorld(i);

        constexpr float vehicleAssetScale=3.5f;
        constexpr float vehicleYawDegrees=-138.0f;
        const Matrix4 align=Matrix4::rotation(Quaternion::fromEulerRadians(
            {0.0f,vehicleYawDegrees*3.1415926535f/180.0f,0.0f}));
        Vector3 minimum{std::numeric_limits<float>::max(),std::numeric_limits<float>::max(),
                        std::numeric_limits<float>::max()};
        Vector3 maximum{-std::numeric_limits<float>::max(),-std::numeric_limits<float>::max(),
                        -std::numeric_limits<float>::max()};
        bool hasBounds=false;
        for(const auto& primitive:parsed.primitives) {
            const Matrix4 node=primitive.nodeIndex>=0&&
                static_cast<std::size_t>(primitive.nodeIndex)<nodeWorld.size()
                ?nodeWorld[static_cast<std::size_t>(primitive.nodeIndex)]:Matrix4::identity();
            for(const auto& vertex:primitive.mesh.vertices) {
                const Vector3 p=align.transformPoint(node.transformPoint(vertex.position));
                if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z))continue;
                minimum.x=std::min(minimum.x,p.x);minimum.y=std::min(minimum.y,p.y);
                minimum.z=std::min(minimum.z,p.z);maximum.x=std::max(maximum.x,p.x);
                maximum.y=std::max(maximum.y,p.y);maximum.z=std::max(maximum.z,p.z);
                hasBounds=true;
            }
        }
        if(hasBounds) {
            const Vector3 center{(minimum.x+maximum.x)*0.5f,
                                 (minimum.y+maximum.y)*0.5f,
                                 (minimum.z+maximum.z)*0.5f};
            // This asset is already authored close to real-world metre units. Apply
            // orientation first, then center the rotated bounds to avoid offset drift.
            parsed.modelTransform=Matrix4::scaling(
                {vehicleAssetScale,vehicleAssetScale,vehicleAssetScale})*
                Matrix4::translation({-center.x,-center.y,-center.z})*align;

            // Detect four wheel assemblies structurally (four siblings, each with
            // three material sub-parts) instead of hard-coding generated node names.
            std::vector<std::size_t> wheelRoots;
            for(std::size_t parent=0;parent<children.size();++parent) {
                if(children[parent].size()!=4U)continue;
                bool fourWheels=true;
                for(const std::size_t wheelRoot:children[parent]) {
                    if(children[wheelRoot].size()!=3U) { fourWheels=false;break; }
                    for(const std::size_t partNode:children[wheelRoot]) {
                        if(children[partNode].size()!=1U) { fourWheels=false;break; }
                        const std::size_t meshNode=children[partNode].front();
                        const bool hasMesh=std::any_of(parsed.primitives.begin(),parsed.primitives.end(),
                            [&](const ImportedPrimitive& primitive) {
                                return primitive.nodeIndex==static_cast<int>(meshNode);
                            });
                        if(!hasMesh) { fourWheels=false;break; }
                    }
                    if(!fourWheels)break;
                }
                if(fourWheels) { wheelRoots=children[parent];break; }
            }

            int wheelIndex=0;
            for(const std::size_t wheelRoot:wheelRoots) {
                std::vector<std::size_t> subtree;
                std::function<void(std::size_t)> collect=[&](std::size_t index) {
                    subtree.push_back(index);
                    for(const std::size_t child:children[index])collect(child);
                };
                collect(wheelRoot);
                Vector3 wheelMin{std::numeric_limits<float>::max(),std::numeric_limits<float>::max(),
                                 std::numeric_limits<float>::max()};
                Vector3 wheelMax{-std::numeric_limits<float>::max(),-std::numeric_limits<float>::max(),
                                 -std::numeric_limits<float>::max()};
                bool wheelBounds=false;
                for(auto& primitive:parsed.primitives) {
                    if(primitive.nodeIndex<0||
                       std::find(subtree.begin(),subtree.end(),
                                 static_cast<std::size_t>(primitive.nodeIndex))==subtree.end())continue;
                    const Matrix4 node=nodeWorld[static_cast<std::size_t>(primitive.nodeIndex)];
                    for(const auto& vertex:primitive.mesh.vertices) {
                        const Vector3 p=parsed.modelTransform.transformPoint(
                            node.transformPoint(vertex.position));
                        wheelMin.x=std::min(wheelMin.x,p.x);wheelMin.y=std::min(wheelMin.y,p.y);
                        wheelMin.z=std::min(wheelMin.z,p.z);wheelMax.x=std::max(wheelMax.x,p.x);
                        wheelMax.y=std::max(wheelMax.y,p.y);wheelMax.z=std::max(wheelMax.z,p.z);
                        wheelBounds=true;
                    }
                }
                if(!wheelBounds)continue;
                const Vector3 wheelCenter{(wheelMin.x+wheelMax.x)*0.5f,
                                          (wheelMin.y+wheelMax.y)*0.5f,
                                          (wheelMin.z+wheelMax.z)*0.5f};
                const bool frontWheel=wheelCenter.z<0.0f;
                for(auto& primitive:parsed.primitives) {
                    if(primitive.nodeIndex<0||
                       std::find(subtree.begin(),subtree.end(),
                                 static_cast<std::size_t>(primitive.nodeIndex))==subtree.end())continue;
                    primitive.vehicleWheelIndex=wheelIndex;
                    primitive.vehicleWheelCenter=wheelCenter;
                    primitive.vehicleSteeringWheel=frontWheel;
                }
                ++wheelIndex;
            }
            std::fprintf(stderr,
                "KIX_OFFROAD_CAR_NORMALIZED: scale=%.1f yaw=%.1f size=(%.2f,%.2f,%.2f) wheelAssemblies=%d\\n",
                vehicleAssetScale,vehicleYawDegrees,
                (maximum.x-minimum.x)*vehicleAssetScale,(maximum.y-minimum.y)*vehicleAssetScale,
                (maximum.z-minimum.z)*vehicleAssetScale,wheelIndex);
        }
    }
    std::fprintf(stderr,"KIX_GLTF_PRIMITIVE_COMPACTION: model=%s before=%zu after=%zu materials=%zu\\n",
                 path.c_str(),originalPrimitiveCount,parsed.primitives.size(),parsed.materials.size());
    output = std::move(parsed);
    if (error) error->clear();
    return true;
}

} // namespace kix
