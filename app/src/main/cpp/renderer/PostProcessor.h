#pragma once
#include <GLES3/gl32.h>

namespace terra {
class PostProcessor {
public:
    bool init(int w, int h);
    void resize(int w, int h);
    void destroy();
    void beginHDR();
    void endHDR();
    void process(float exposure, float bloomThreshold, float bloomIntensity);
    bool ok() const { return hdrFbo_ && ldrFbo_ && brightProg_ && blurProg_ && compositeProg_ && fxaaProg_; }
    int width() const { return w_; }
    int height() const { return h_; }
    bool hdrFloat() const { return hdrFloat_; }
private:
    void createTargets();
    void destroyTargets();
    void fullscreen();
    GLuint hdrFbo_ = 0, hdrTex_ = 0, depthRb_ = 0;
    GLuint bloomFbo_[2] = {0, 0}, bloomTex_[2] = {0, 0};
    GLuint ldrFbo_ = 0, ldrTex_ = 0;
    GLuint brightProg_ = 0, blurProg_ = 0, compositeProg_ = 0, fxaaProg_ = 0, vao_ = 0;
    int w_ = 0, h_ = 0, bw_ = 0, bh_ = 0;
    bool hdrFloat_ = false;
};
}
