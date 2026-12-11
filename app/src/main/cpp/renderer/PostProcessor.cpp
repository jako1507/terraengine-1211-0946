#include "renderer/PostProcessor.h"
#include "renderer/GLUtils.h"
#include <algorithm>

namespace terra {
static const char* kFullVS = R"GLSL(#version 320 es
out vec2 vUV;
void main(){
  vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
  vUV = p;
  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)GLSL";

static const char* kBrightFS = R"GLSL(#version 320 es
precision highp float;
in vec2 vUV;
uniform sampler2D uTex;
uniform float uThreshold;
out vec4 o;
void main(){
  vec3 c = texture(uTex, vUV).rgb;
  float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
  float k = max(l - uThreshold, 0.0) / max(l, 1e-4);
  o = vec4(c * k, 1.0);
}
)GLSL";

static const char* kBlurFS = R"GLSL(#version 320 es
precision highp float;
in vec2 vUV;
uniform sampler2D uTex;
uniform vec2 uDir;
out vec4 o;
void main(){
  vec3 c = texture(uTex, vUV).rgb * 0.2270270270;
  c += texture(uTex, vUV + uDir * 1.3846153846).rgb * 0.3162162162;
  c += texture(uTex, vUV - uDir * 1.3846153846).rgb * 0.3162162162;
  c += texture(uTex, vUV + uDir * 3.2307692308).rgb * 0.0702702703;
  c += texture(uTex, vUV - uDir * 3.2307692308).rgb * 0.0702702703;
  o = vec4(c, 1.0);
}
)GLSL";

static const char* kCompositeFS = R"GLSL(#version 320 es
precision highp float;
in vec2 vUV;
uniform sampler2D uHDR;
uniform sampler2D uBloom;
uniform float uExposure;
uniform float uBloomIntensity;
out vec4 o;
vec3 aces(vec3 x){
  return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}
void main(){
  vec3 hdr = texture(uHDR, vUV).rgb;
  vec3 bloom = texture(uBloom, vUV).rgb;
  vec3 c = (hdr + bloom * uBloomIntensity) * uExposure;
  c = aces(c);
  c = pow(c, vec3(1.0 / 2.2));
  o = vec4(c, 1.0);
}
)GLSL";

static const char* kFxaaFS = R"GLSL(#version 320 es
precision highp float;
in vec2 vUV;
uniform sampler2D uTex;
uniform vec2 uInvRes;
out vec4 o;
float luma(vec3 c){ return dot(c, vec3(0.299, 0.587, 0.114)); }
void main(){
  vec3 rgbM = texture(uTex, vUV).rgb;
  float lM = luma(rgbM);
  float lNW = luma(texture(uTex, vUV + vec2(-1.0, -1.0) * uInvRes).rgb);
  float lNE = luma(texture(uTex, vUV + vec2( 1.0, -1.0) * uInvRes).rgb);
  float lSW = luma(texture(uTex, vUV + vec2(-1.0,  1.0) * uInvRes).rgb);
  float lSE = luma(texture(uTex, vUV + vec2( 1.0,  1.0) * uInvRes).rgb);
  float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE)));
  float lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));
  if (lMax - lMin < max(0.0312, lMax * 0.125)) { o = vec4(rgbM, 1.0); return; }
  vec2 dir = vec2(-((lNW + lNE) - (lSW + lSE)), ((lNW + lSW) - (lNE + lSE)));
  float red = max((lNW + lNE + lSW + lSE) * 0.03125, 0.0078125);
  float rcp = 1.0 / (min(abs(dir.x), abs(dir.y)) + red);
  dir = clamp(dir * rcp, vec2(-8.0), vec2(8.0)) * uInvRes;
  vec3 a = 0.5 * (texture(uTex, vUV + dir * (1.0 / 3.0 - 0.5)).rgb +
                  texture(uTex, vUV + dir * (2.0 / 3.0 - 0.5)).rgb);
  vec3 b = a * 0.5 + 0.25 * (texture(uTex, vUV - dir * 0.5).rgb + texture(uTex, vUV + dir * 0.5).rgb);
  float lB = luma(b);
  o = vec4((lB < lMin || lB > lMax) ? a : b, 1.0);
}
)GLSL";

bool PostProcessor::init(int w, int h) {
    brightProg_ = gl::program(kFullVS, kBrightFS);
    blurProg_ = gl::program(kFullVS, kBlurFS);
    compositeProg_ = gl::program(kFullVS, kCompositeFS);
    fxaaProg_ = gl::program(kFullVS, kFxaaFS);
    if (!brightProg_ || !blurProg_ || !compositeProg_ || !fxaaProg_) {
        LOGW("PostProcessor shaderlari yuklanmadi");
        return false;
    }
    glGenVertexArrays(1, &vao_);
    hdrFloat_ = gl::caps().floatRT;
    LOGI("PostProcessor: HDR %s", hdrFloat_ ? "RGBA16F" : "RGBA8");
    resize(w, h);
    return ok();
}

void PostProcessor::destroyTargets() {
    if (hdrFbo_) glDeleteFramebuffers(1, &hdrFbo_);
    if (hdrTex_) glDeleteTextures(1, &hdrTex_);
    if (depthRb_) glDeleteRenderbuffers(1, &depthRb_);
    for (int i = 0; i < 2; ++i) {
        if (bloomFbo_[i]) glDeleteFramebuffers(1, &bloomFbo_[i]);
        if (bloomTex_[i]) glDeleteTextures(1, &bloomTex_[i]);
        bloomFbo_[i] = bloomTex_[i] = 0;
    }
    if (ldrFbo_) glDeleteFramebuffers(1, &ldrFbo_);
    if (ldrTex_) glDeleteTextures(1, &ldrTex_);
    hdrFbo_ = hdrTex_ = depthRb_ = ldrFbo_ = ldrTex_ = 0;
}

void PostProcessor::createTargets() {
    glGenTextures(1, &hdrTex_);
    glBindTexture(GL_TEXTURE_2D, hdrTex_);
    if (hdrFloat_) glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w_, h_, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
    else glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w_, h_, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenRenderbuffers(1, &depthRb_);
    glBindRenderbuffer(GL_RENDERBUFFER, depthRb_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w_, h_);
    glGenFramebuffers(1, &hdrFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, hdrFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, hdrTex_, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthRb_);
    if (!gl::fboComplete("HDR") && hdrFloat_) {
        LOGW("RGBA16F ishlamadi — RGBA8");
        hdrFloat_ = false;
        destroyTargets();
        createTargets();
        return;
    }
    for (int i = 0; i < 2; ++i) {
        glGenTextures(1, &bloomTex_[i]);
        glBindTexture(GL_TEXTURE_2D, bloomTex_[i]);
        if (hdrFloat_) glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, bw_, bh_, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
        else glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, bw_, bh_, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &bloomFbo_[i]);
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo_[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bloomTex_[i], 0);
        if (!gl::fboComplete("Bloom") && hdrFloat_) {
            LOGW("Bloom RGBA16F ishlamadi — RGBA8");
            hdrFloat_ = false;
            destroyTargets();
            createTargets();
            return;
        }
    }
    glGenTextures(1, &ldrTex_);
    glBindTexture(GL_TEXTURE_2D, ldrTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w_, h_, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &ldrFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, ldrFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ldrTex_, 0);
    gl::fboComplete("LDR");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void PostProcessor::resize(int w, int h) {
    w = std::max(w, 8);
    h = std::max(h, 8);
    if (w == w_ && h == h_ && hdrFbo_) return;
    int maxT = gl::caps().maxTex;
    w_ = std::min(w, maxT);
    h_ = std::min(h, maxT);
    bw_ = std::max(w_ / 2, 4);
    bh_ = std::max(h_ / 2, 4);
    destroyTargets();
    createTargets();
    LOGI("PostProcessor resize: %dx%d (bloom %dx%d)", w_, h_, bw_, bh_);
}

void PostProcessor::fullscreen() {
    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
}

void PostProcessor::beginHDR() {
    glBindFramebuffer(GL_FRAMEBUFFER, hdrFbo_);
    glViewport(0, 0, w_, h_);
    glClearColor(0.015f, 0.02f, 0.035f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void PostProcessor::endHDR() {
    GLenum att[1] = {GL_DEPTH_ATTACHMENT};
    glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, att);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void PostProcessor::process(float exposure, float bloomThreshold, float bloomIntensity) {
    if (!ok()) return;
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);

    glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo_[0]);
    glViewport(0, 0, bw_, bh_);
    glUseProgram(brightProg_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, hdrTex_);
    glUniform1i(glGetUniformLocation(brightProg_, "uTex"), 0);
    glUniform1f(glGetUniformLocation(brightProg_, "uThreshold"), bloomThreshold);
    fullscreen();

    glUseProgram(blurProg_);
    GLint uTex = glGetUniformLocation(blurProg_, "uTex");
    GLint uDir = glGetUniformLocation(blurProg_, "uDir");
    glUniform1i(uTex, 0);
    int src = 0;
    for (int i = 0; i < 5; ++i) {
        int dst = 1 - src;
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo_[dst]);
        glBindTexture(GL_TEXTURE_2D, bloomTex_[src]);
        glUniform2f(uDir, 1.0f / bw_, 0.0f);
        fullscreen();
        src = dst;
        dst = 1 - src;
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo_[dst]);
        glBindTexture(GL_TEXTURE_2D, bloomTex_[src]);
        glUniform2f(uDir, 0.0f, 1.0f / bh_);
        fullscreen();
        src = dst;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, ldrFbo_);
    glViewport(0, 0, w_, h_);
    glUseProgram(compositeProg_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, hdrTex_);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bloomTex_[src]);
    glUniform1i(glGetUniformLocation(compositeProg_, "uHDR"), 0);
    glUniform1i(glGetUniformLocation(compositeProg_, "uBloom"), 1);
    glUniform1f(glGetUniformLocation(compositeProg_, "uExposure"), exposure);
    glUniform1f(glGetUniformLocation(compositeProg_, "uBloomIntensity"), bloomIntensity);
    fullscreen();

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w_, h_);
    glUseProgram(fxaaProg_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, ldrTex_);
    glUniform1i(glGetUniformLocation(fxaaProg_, "uTex"), 0);
    glUniform2f(glGetUniformLocation(fxaaProg_, "uInvRes"), 1.0f / w_, 1.0f / h_);
    fullscreen();
    glActiveTexture(GL_TEXTURE0);
    glDepthMask(GL_TRUE);
}

void PostProcessor::destroy() {
    destroyTargets();
    if (brightProg_) glDeleteProgram(brightProg_);
    if (blurProg_) glDeleteProgram(blurProg_);
    if (compositeProg_) glDeleteProgram(compositeProg_);
    if (fxaaProg_) glDeleteProgram(fxaaProg_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    brightProg_ = blurProg_ = compositeProg_ = fxaaProg_ = vao_ = 0;
}
}
