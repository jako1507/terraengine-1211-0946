#pragma once
#include <GLES3/gl32.h>
#include "math/TerraMath.h"
#include "assets/ModelLoader.h"

namespace terra {
class ShadowMap {
public:
    bool init(int size = 2048);
    void destroy();
    void begin(const Mat4& lightVP);
    void draw(const Mat4& model, const Mesh& mesh);
    void end();
    bool active() const { return active_; }
    GLuint depthTexture() const { return tex_; }
    int size() const { return size_; }
    const Mat4& lightVP() const { return vp_; }
private:
    bool makeFallback();
    GLuint fbo_ = 0, tex_ = 0, prog_ = 0, vao_ = 0;
    GLint uVP_ = -1, uModel_ = -1;
    int size_ = 0;
    bool active_ = false;
    Mat4 vp_;
};
}
