#pragma once
#include <GLES3/gl32.h>
#include <vector>
#include "core/Memory.h"
#include "ecs/ECS.h"
#include "assets/AssetManager.h"
#include "renderer/GLUtils.h"
#include "renderer/ShadowMap.h"
#include "renderer/PostProcessor.h"

namespace terra {
struct Renderable {
    const Model* model = nullptr;
    Vec3 baseColor{1, 1, 1};
    float metallic = -1.0f;
    float roughness = -1.0f;
    Vec3 emissive{0, 0, 0};
    int materialIndex = -1;
};

struct Camera {
    Vec3 position{0, 8, 24};
    Vec3 target{0, 2, 0};
    Vec3 up{0, 1, 0};
    float fov = 55.0f, nearZ = 0.1f, farZ = 300.0f;
    Mat4 view, proj, vp, invVP;
    void update(float aspect) {
        view = math::lookAt(position, target, up);
        proj = math::perspective(math::rad(fov), aspect, nearZ, farZ);
        vp = proj * view;
        invVP = math::inverse(vp);
    }
};

struct DirectionalLight {
    Vec3 direction{-0.45f, -1.0f, -0.35f};
    Vec3 color{1.0f, 0.96f, 0.9f};
    float intensity = 3.2f;
};

struct PointLight {
    Vec3 position{0, 4, 0};
    Vec3 color{1, 1, 1};
    float intensity = 12.0f;
};

struct RenderItem {
    const Mesh* mesh;
    const Material* mat;
    const Renderable* rend;
    Mat4 model;
    Mat3 normalMat;
};

class Renderer {
public:
    bool init(int w, int h);
    void resize(int w, int h);
    void destroy();
    void render(Registry& reg, LinearAllocator& frameArena);
    int width() const { return w_; }
    int height() const { return h_; }
    int drawCalls() const { return drawCalls_; }
    bool postEnabled() const { return postOk_; }
    bool shadowsEnabled() const { return shadow_.active(); }
    bool simpleShader() const { return simple_; }

    Camera camera;
    DirectionalLight sun;
    PointLight points[2];
    Vec3 ambient{0.05f, 0.06f, 0.09f};
    float exposure = 1.0f;
    float bloomThreshold = 1.0f;
    float bloomIntensity = 0.7f;
    AssetManager* assets = nullptr;
private:
    void fetchUniforms();
    void setMaterial(const RenderItem& item);
    GLuint pbr_ = 0;
    GLint uModel_ = -1, uNormalMat_ = -1, uVP_ = -1, uLightVP_ = -1;
    GLint uAlbedo_ = -1, uNormalMap_ = -1, uHasNormalMap_ = -1, uShadow_ = -1, uShadowTexel_ = -1;
    GLint uBaseColor_ = -1, uMetallic_ = -1, uRoughness_ = -1, uEmissive_ = -1;
    GLint uCamera_ = -1, uAmbient_ = -1;
    GLint uSunDir_ = -1, uSunColor_ = -1, uSunIntensity_ = -1;
    GLint uPointPos_ = -1, uPointColor_ = -1, uPointIntensity_ = -1;
    ShadowMap shadow_;
    PostProcessor post_;
    int w_ = 0, h_ = 0, drawCalls_ = 0;
    bool simple_ = false, postOk_ = false;
};
}
