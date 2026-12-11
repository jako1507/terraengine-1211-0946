#pragma once
#include <GLES3/gl32.h>
#include <android/native_window.h>
#include <cstdint>

namespace terra {
const uint8_t* terraGlyph(char c);

class DebugText {
public:
    bool init();
    void destroy();
    bool ok() const { return prog_ != 0 && tex_ != 0; }
    void begin(int w, int h);
    void text(float x, float y, float scale, float r, float g, float b, const char* s);
    void end();
private:
    void flush();
    void setColor(float r, float g, float b);
    GLuint prog_ = 0, tex_ = 0, vao_ = 0, vbo_ = 0;
    GLint uScreen_ = -1, uTex_ = -1, uColor_ = -1;
    int w_ = 0, h_ = 0, n_ = 0;
    float cr_ = 1, cg_ = 1, cb_ = 1;
    bool drawing_ = false;
    static constexpr int kMaxChars = 512;
    float verts_[kMaxChars * 6 * 4];
};

void softwareScreen(ANativeWindow* win, const char* l1, const char* l2, const char* l3);
}
