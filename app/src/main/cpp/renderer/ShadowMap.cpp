#include "renderer/ShadowMap.h"
#include "renderer/GLUtils.h"

namespace terra {
static const char* kShadowVS = R"GLSL(#version 320 es
layout(location=0) in vec3 aPos;
uniform mat4 uLightVP;
uniform mat4 uModel;
void main(){ gl_Position = uLightVP * uModel * vec4(aPos, 1.0); }
)GLSL";

static const char* kShadowFS = R"GLSL(#version 320 es
precision mediump float;
void main(){ }
)GLSL";

bool ShadowMap::makeFallback() {
    if (fbo_) { glDeleteFramebuffers(1, &fbo_); fbo_ = 0; }
    if (tex_) { glDeleteTextures(1, &tex_); tex_ = 0; }
    uint32_t white = 0xFFFFFFFFu;
    glGenTextures(1, &tex_);
    glBindTexture(GL_TEXTURE_2D, tex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, 1, 1, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, &white);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_ALWAYS);
    glBindTexture(GL_TEXTURE_2D, 0);
    active_ = false;
    LOGW("ShadowMap fallback: soyalar o'chirildi");
    return true;
}

bool ShadowMap::init(int size) {
    int maxT = gl::caps().maxTex;
    if (size > maxT) size = maxT;
    if (size > 2048) size = 2048;
    if (size < 256) size = 256;
    size_ = size;
    prog_ = gl::program(kShadowVS, kShadowFS);
    if (!prog_) return makeFallback();
    uVP_ = glGetUniformLocation(prog_, "uLightVP");
    uModel_ = glGetUniformLocation(prog_, "uModel");
    glGenVertexArrays(1, &vao_);
    glGenTextures(1, &tex_);
    glBindTexture(GL_TEXTURE_2D, tex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, size_, size_, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glGenFramebuffers(1, &fbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, tex_, 0);
    const GLenum drawBufs[1] = {GL_NONE};
    glDrawBuffers(1, drawBufs);
    glReadBuffer(GL_NONE);
    bool ok = gl::fboComplete("ShadowMap");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (!ok) return makeFallback();
    active_ = true;
    LOGI("ShadowMap %dx%d tayyor", size_, size_);
    return true;
}

void ShadowMap::begin(const Mat4& lightVP) {
    vp_ = lightVP;
    if (!active_) return;
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glViewport(0, 0, size_, size_);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(2.0f, 4.0f);
    glUseProgram(prog_);
    glUniformMatrix4fv(uVP_, 1, GL_FALSE, vp_.m);
}

void ShadowMap::draw(const Mat4& model, const Mesh& mesh) {
    if (!active_) return;
    glUniformMatrix4fv(uModel_, 1, GL_FALSE, model.m);
    glBindVertexArray(mesh.vao);
    glDrawElements(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr);
}

void ShadowMap::end() {
    if (!active_) return;
    glDisable(GL_POLYGON_OFFSET_FILL);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void ShadowMap::destroy() {
    if (fbo_) glDeleteFramebuffers(1, &fbo_);
    if (tex_) glDeleteTextures(1, &tex_);
    if (prog_) glDeleteProgram(prog_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    fbo_ = tex_ = prog_ = vao_ = 0;
    active_ = false;
}
}
