#pragma once
#include <GLES3/gl32.h>
#include <android/asset_manager.h>
#include <cstdint>
#include <string>
#include <vector>
#include "math/TerraMath.h"
#include "physics/Collider.h"
#include "assets/TextureLoader.h"

namespace terra {
struct Vertex {
    float px, py, pz;
    float nx, ny, nz;
    float u, v;
    float tx, ty, tz, tw;
};
static_assert(sizeof(Vertex) == 48, "Vertex 48 bayt bo'lishi shart");

struct Material {
    Vec3 baseColor{1, 1, 1};
    float metallic = 0.1f;
    float roughness = 0.6f;
    Vec3 emissive{0, 0, 0};
    Texture albedo{};
    Texture normalMap{};
};

struct Mesh {
    GLuint vao = 0, vbo = 0, ebo = 0;
    int indexCount = 0;
    int material = 0;
    AABB bounds;
};

struct Model {
    std::vector<Mesh> meshes;
    std::vector<Material> materials;
};

class ModelLoader {
public:
    static Model load(AAssetManager* mgr, const char* path);
    static Model loadGLTF(AAssetManager* mgr, const char* path);
    static Model loadOBJ(AAssetManager* mgr, const char* path);
    static Model fromCPU(const std::vector<Vertex>& verts, const std::vector<uint32_t>& idx, int materialIndex = 0);
    static Model makeCube();
    static Model makeSphere(int rings, int segments);
    static void computeNormals(std::vector<Vertex>& v, const std::vector<uint32_t>& idx);
    static void computeTangents(std::vector<Vertex>& v, const std::vector<uint32_t>& idx);
    static void destroy(Model& m);
};
}
