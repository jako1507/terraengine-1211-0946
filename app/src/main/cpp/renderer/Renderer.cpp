#include "renderer/Renderer.h"
#include "core/Logger.h"
#include <algorithm>
#include <cstring>

namespace terra {
static const char* kPbrVS = R"GLSL(#version 320 es
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aUV;
layout(location=3) in vec4 aTangent;
uniform mat4 uModel;
uniform mat3 uNormalMat;
uniform mat4 uVP;
uniform mat4 uLightVP;
out vec3 vWorld;
out vec3 vNormal;
out vec2 vUV;
out vec4 vTangent;
out vec4 vShadow;
void main(){
  vec4 wp = uModel * vec4(aPos, 1.0);
  vWorld = wp.xyz;
  vNormal = normalize(uNormalMat * aNormal);
  vTangent = vec4(normalize(mat3(uModel) * aTangent.xyz), aTangent.w);
  vUV = aUV;
  vShadow = uLightVP * wp;
  gl_Position = uVP * wp;
}
)GLSL";

static const char* kPbrFS = R"GLSL(#version 320 es
precision highp float;
precision highp int;
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUV;
in vec4 vTangent;
in vec4 vShadow;
uniform sampler2D uAlbedo;
uniform sampler2D uNormalMap;
uniform int uHasNormalMap;
uniform highp sampler2DShadow uShadow;
uniform float uShadowTexel;
uniform vec3 uBaseColor;
uniform vec3 uEmissive;
uniform vec3 uCamera;
uniform vec3 uAmbient;
uniform float uMetallic;
uniform float uRoughness;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform float uSunIntensity;
uniform vec3 uPointPos[2];
uniform vec3 uPointColor[2];
uniform float uPointIntensity[2];
out vec4 outColor;
const float PI = 3.14159265359;
float distributionGGX(float NoH, float a){
  float a2 = a * a;
  float d = NoH * NoH * (a2 - 1.0) + 1.0;
  return a2 / max(PI * d * d, 1e-7);
}
float geometrySmith(float NoV, float NoL, float a){
  float k = a * 0.5;
  float gv = NoV / max(NoV * (1.0 - k) + k, 1e-5);
  float gl = NoL / max(NoL * (1.0 - k) + k, 1e-5);
  return gv * gl;
}
vec3 fresnelSchlick(float c, vec3 f0){ return f0 + (1.0 - f0) * pow(1.0 - c, 5.0); }
float pcfShadow(){
  vec3 p = vShadow.xyz / max(vShadow.w, 1e-6);
  if (p.x < 0.001 || p.x > 0.999 || p.y < 0.001 || p.y > 0.999 || p.z > 1.0) return 1.0;
  float s = 0.0;
  for (int y = -1; y <= 1; ++y){
    for (int x = -1; x <= 1; ++x){
      s += texture(uShadow, vec3(p.xy + vec2(float(x), float(y)) * uShadowTexel, p.z - 0.0018));
    }
  }
  return s / 9.0;
}
vec3 brdf(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 albedo, vec3 f0, float metal, float rough){
  float NoL = max(dot(N, L), 0.0);
  if (NoL <= 0.0) return vec3(0.0);
  vec3 H = normalize(V + L);
  float NoV = max(dot(N, V), 1e-4);
  float NoH = max(dot(N, H), 0.0);
  float VoH = max(dot(V, H), 0.0);
  float a = rough * rough;
  float D = distributionGGX(NoH, a);
  float G = geometrySmith(NoV, NoL, a);
  vec3 F = fresnelSchlick(VoH, f0);
  vec3 spec = (D * G) * F / max(4.0 * NoV * NoL, 1e-4);
  vec3 kd = (1.0 - F) * (1.0 - metal);
  return (kd * albedo / PI + spec) * radiance * NoL;
}
void main(){
  vec4 tex = texture(uAlbedo, vUV);
  vec3 albedo = tex.rgb * uBaseColor;
  vec3 N = normalize(vNormal);
  if (uHasNormalMap == 1){
    vec3 T = normalize(vTangent.xyz - N * dot(N, vTangent.xyz));
    vec3 B = cross(N, T) * vTangent.w;
    vec3 nm = texture(uNormalMap, vUV).xyz * 2.0 - 1.0;
    N = normalize(mat3(T, B, N) * nm);
  }
  vec3 V = normalize(uCamera - vWorld);
  float rough = clamp(uRoughness, 0.05, 1.0);
  vec3 f0 = mix(vec3(0.04), albedo, uMetallic);
  float sh = pcfShadow();
  vec3 col = brdf(N, V, normalize(-uSunDir), uSunColor * uSunIntensity * sh, albedo, f0, uMetallic, rough);
  for (int i = 0; i < 2; ++i){
    vec3 d = uPointPos[i] - vWorld;
    float dist = max(length(d), 1e-4);
    float att = 1.0 / (1.0 + 0.12 * dist * dist);
    col += brdf(N, V, d / dist, uPointColor[i] * uPointIntensity[i] * att, albedo, f0, uMetallic, rough);
  }
  col += uAmbient * albedo * (1.0 - uMetallic * 0.6);
  col += uEmissive;
  outColor = vec4(col, tex.a);
}
)GLSL";

static const char* kSimpleVS = R"GLSL(#version 320 es
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aUV;
uniform mat4 uModel;
uniform mat3 uNormalMat;
uniform mat4 uVP;
out vec3 vWorld;
out vec3 vNormal;
out vec2 vUV;
void main(){
  vec4 wp = uModel * vec4(aPos, 1.0);
  vWorld = wp.xyz;
  vNormal = normalize(uNormalMat * aNormal);
  vUV = aUV;
  gl_Position = uVP * wp;
}
)GLSL";

static const char* kSimpleFS = R"GLSL(#version 320 es
precision mediump float;
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUV;
uniform sampler2D uAlbedo;
uniform vec3 uBaseColor;
uniform vec3 uEmissive;
uniform vec3 uCamera;
uniform vec3 uAmbient;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform float uSunIntensity;
uniform float uMetallic;
uniform float uRoughness;
out vec4 outColor;
void main(){
  vec3 N = normalize(vNormal);
  vec3 L = normalize(-uSunDir);
  vec3 V = normalize(uCamera - vWorld);
  vec3 H = normalize(V + L);
  vec3 albedo = texture(uAlbedo, vUV).rgb * uBaseColor;
  float d = max(dot(N, L), 0.0);
  float sp = pow(max(dot(N, H), 0.0), mix(8.0, 96.0, 1.0 - uRoughness)) * (0.05 + uMetallic * 0.7);
  vec3 c = albedo * (uAmbient + uSunColor * uSunIntensity * d * 0.32) + uSunColor * sp + uEmissive;
  outColor = vec4(c, 1.0);
}
)GLSL";

void Renderer::fetchUniforms() {
    uModel_ = glGetUniformLocation(pbr_, "uModel");
    uNormalMat_ = glGetUniformLocation(pbr_, "uNormalMat");
    uVP_ = glGetUniformLocation(pbr_, "uVP");
    uLightVP_ = glGetUniformLocation(pbr_, "uLightVP");
    uAlbedo_ = glGetUniformLocation(pbr_, "uAlbedo");
    uNormalMap_ = glGetUniformLocation(pbr_, "uNormalMap");
    uHasNormalMap_ = glGetUniformLocation(pbr_, "uHasNormalMap");
    uShadow_ = glGetUniformLocation(pbr_, "uShadow");
    uShadowTexel_ = glGetUniformLocation(pbr_, "uShadowTexel");
    uBaseColor_ = glGetUniformLocation(pbr_, "uBaseColor");
    uMetallic_ = glGetUniformLocation(pbr_, "uMetallic");
    uRoughness_ = glGetUniformLocation(pbr_, "uRoughness");
    uEmissive_ = glGetUniformLocation(pbr_, "uEmissive");
    uCamera_ = glGetUniformLocation(pbr_, "uCamera");
    uAmbient_ = glGetUniformLocation(pbr_, "uAmbient");
    uSunDir_ = glGetUniformLocation(pbr_, "uSunDir");
    uSunColor_ = glGetUniformLocation(pbr_, "uSunColor");
    uSunIntensity_ = glGetUniformLocation(pbr_, "uSunIntensity");
    uPointPos_ = glGetUniformLocation(pbr_, "uPointPos[0]");
    uPointColor_ = glGetUniformLocation(pbr_, "uPointColor[0]");
    uPointIntensity_ = glGetUniformLocation(pbr_, "uPointIntensity[0]");
}

bool Renderer::init(int w, int h) {
    w_ = w > 0 ? w : 1;
    h_ = h > 0 ? h : 1;
    gl::detectCaps();
    LOGI("GPU: %s | %s", glGetString(GL_VENDOR), glGetString(GL_RENDERER));
    pbr_ = gl::program(kPbrVS, kPbrFS);
    if (!pbr_) {
        LOGW("PBR yuklanmadi — sodda shader");
        pbr_ = gl::program(kSimpleVS, kSimpleFS);
        simple_ = true;
    }
    if (!pbr_) { LOGE("Hech qanday shader yuklanmadi"); return false; }
    fetchUniforms();
    shadow_.init(2048);
    postOk_ = post_.init(w_, h_);
    if (!postOk_) LOGW("Post o'chirildi");
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glClearColor(0.015f, 0.02f, 0.035f, 1.0f);
    gl::check("Renderer::init");
    LOGI("Renderer tayyor: simple=%d post=%d shadow=%d", simple_ ? 1 : 0, postOk_ ? 1 : 0, shadow_.active() ? 1 : 0);
    return true;
}

void Renderer::resize(int w, int h) {
    w_ = w > 0 ? w : 1;
    h_ = h > 0 ? h : 1;
    if (postOk_) post_.resize(w_, h_);
}

void Renderer::setMaterial(const RenderItem& item) {
    const Material& m = *item.mat;
    const Renderable& r = *item.rend;
    Vec3 color = m.baseColor * r.baseColor;
    float metal = r.metallic >= 0.0f ? r.metallic : m.metallic;
    float rough = r.roughness >= 0.0f ? r.roughness : m.roughness;
    Vec3 emissive = m.emissive + r.emissive;
    glUniform3f(uBaseColor_, color.x, color.y, color.z);
    glUniform1f(uMetallic_, clampf(metal, 0.0f, 1.0f));
    glUniform1f(uRoughness_, clampf(rough, 0.045f, 1.0f));
    glUniform3f(uEmissive_, emissive.x, emissive.y, emissive.z);
    Texture* white = assets ? assets->white() : nullptr;
    Texture* flat = assets ? assets->flatNormal() : nullptr;
    GLuint albedo = m.albedo.id ? m.albedo.id : (white ? white->id : 0);
    GLuint nrm = m.normalMap.id ? m.normalMap.id : (flat ? flat->id : 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, albedo);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, nrm);
    glUniform1i(uHasNormalMap_, (!simple_ && m.normalMap.id) ? 1 : 0);
}

void Renderer::render(Registry& reg, LinearAllocator& frameArena) {
    drawCalls_ = 0;
    if (!pbr_) return;
    size_t count = reg.count<Renderable>();
    if (count == 0) {
        if (postOk_) { post_.beginHDR(); post_.endHDR(); post_.process(exposure, bloomThreshold, bloomIntensity); }
        return;
    }
    RenderItem* items = frameArena.array<RenderItem>(count);
    if (!items) return;
    size_t n = 0;
    reg.view<Transform, Renderable>([&](Entity, Transform& t, Renderable& r) {
        if (!r.model || r.model->meshes.empty() || r.model->materials.empty() || n >= count) return;
        int mi = r.materialIndex >= 0 ? r.materialIndex : 0;
        if (mi >= static_cast<int>(r.model->materials.size())) mi = 0;
        for (const Mesh& mesh : r.model->meshes) {
            if (n >= count) break;
            if (mesh.vao == 0 || mesh.indexCount <= 0) continue;
            RenderItem* it = new (&items[n]) RenderItem();
            it->mesh = &mesh;
            it->mat = &r.model->materials[mi];
            it->rend = &r;
            it->model = math::compose(t.position, t.rotation, t.scale);
            it->normalMat = math::normalMatrix(it->model);
            ++n;
        }
    });
    if (n == 0) {
        if (postOk_) { post_.beginHDR(); post_.endHDR(); post_.process(exposure, bloomThreshold, bloomIntensity); }
        return;
    }
    std::sort(items, items + n, [](const RenderItem& a, const RenderItem& b) {
        return a.mesh->vao < b.mesh->vao;
    });

    camera.update(static_cast<float>(w_) / static_cast<float>(h_));
    Vec3 lightDir = normalize(sun.direction);
    Vec3 lightPos = camera.target - lightDir * 60.0f;
    Mat4 lightView = math::lookAt(lightPos, camera.target, Vec3(0, 1, 0));
    Mat4 lightProj = math::ortho(-26.0f, 26.0f, -26.0f, 26.0f, 1.0f, 140.0f);
    Mat4 lightVP = lightProj * lightView;

    shadow_.begin(lightVP);
    if (shadow_.active()) {
        for (size_t i = 0; i < n; ++i) {
            shadow_.draw(items[i].model, *items[i].mesh);
            ++drawCalls_;
        }
    }
    shadow_.end();

    if (postOk_) {
        post_.beginHDR();
    } else {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, w_, h_);
        glClearColor(0.015f, 0.02f, 0.035f, 1.0f);
        glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glUseProgram(pbr_);
    glUniformMatrix4fv(uVP_, 1, GL_FALSE, camera.vp.m);
    glUniformMatrix4fv(uLightVP_, 1, GL_FALSE, lightVP.m);
    glUniform3f(uCamera_, camera.position.x, camera.position.y, camera.position.z);
    glUniform3f(uAmbient_, ambient.x, ambient.y, ambient.z);
    glUniform3f(uSunDir_, lightDir.x, lightDir.y, lightDir.z);
    glUniform3f(uSunColor_, sun.color.x, sun.color.y, sun.color.z);
    glUniform1f(uSunIntensity_, sun.intensity);
    float pp[6], pc[6], pi[2];
    for (int i = 0; i < 2; ++i) {
        pp[i * 3] = points[i].position.x; pp[i * 3 + 1] = points[i].position.y; pp[i * 3 + 2] = points[i].position.z;
        pc[i * 3] = points[i].color.x; pc[i * 3 + 1] = points[i].color.y; pc[i * 3 + 2] = points[i].color.z;
        pi[i] = points[i].intensity;
    }
    glUniform3fv(uPointPos_, 2, pp);
    glUniform3fv(uPointColor_, 2, pc);
    glUniform1fv(uPointIntensity_, 2, pi);
    glUniform1i(uAlbedo_, 0);
    glUniform1i(uNormalMap_, 1);
    glUniform1i(uShadow_, 2);
    glUniform1f(uShadowTexel_, 1.0f / static_cast<float>(shadow_.size() > 0 ? shadow_.size() : 1));
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, shadow_.depthTexture());

    for (size_t i = 0; i < n; ++i) {
        const RenderItem& it = items[i];
        glUniformMatrix4fv(uModel_, 1, GL_FALSE, it.model.m);
        glUniformMatrix3fv(uNormalMat_, 1, GL_FALSE, it.normalMat.m);
        setMaterial(it);
        glBindVertexArray(it.mesh->vao);
        glDrawElements(GL_TRIANGLES, it.mesh->indexCount, GL_UNSIGNED_INT, nullptr);
        ++drawCalls_;
    }
    glBindVertexArray(0);
    if (postOk_) {
        post_.endHDR();
        post_.process(exposure, bloomThreshold, bloomIntensity);
    }
}

void Renderer::destroy() {
    shadow_.destroy();
    post_.destroy();
    if (pbr_) glDeleteProgram(pbr_);
    pbr_ = 0;
    postOk_ = false;
}
}
