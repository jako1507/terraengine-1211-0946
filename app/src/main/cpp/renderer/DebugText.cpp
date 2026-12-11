#include "renderer/DebugText.h"
#include "renderer/GLUtils.h"
#include "core/Logger.h"
#include <cstring>
#include <cstdlib>

namespace terra {
namespace {
struct GlyphRow { char c; uint8_t b[5]; };
const GlyphRow kFont[] = {
    {' ', {0x00,0x00,0x00,0x00,0x00}},
    {'!', {0x00,0x00,0x5F,0x00,0x00}},
    {'(', {0x00,0x1C,0x22,0x41,0x00}},
    {')', {0x00,0x41,0x22,0x1C,0x00}},
    {'+', {0x08,0x08,0x3E,0x08,0x08}},
    {'-', {0x08,0x08,0x08,0x08,0x08}},
    {'.', {0x00,0x60,0x60,0x00,0x00}},
    {'/', {0x20,0x10,0x08,0x04,0x02}},
    {'0', {0x3E,0x51,0x49,0x45,0x3E}},
    {'1', {0x00,0x42,0x7F,0x40,0x00}},
    {'2', {0x42,0x61,0x51,0x49,0x46}},
    {'3', {0x21,0x41,0x45,0x4B,0x31}},
    {'4', {0x18,0x14,0x12,0x7F,0x10}},
    {'5', {0x27,0x45,0x45,0x45,0x39}},
    {'6', {0x3C,0x4A,0x49,0x49,0x30}},
    {'7', {0x01,0x71,0x09,0x05,0x03}},
    {'8', {0x36,0x49,0x49,0x49,0x36}},
    {'9', {0x06,0x49,0x49,0x29,0x1E}},
    {':', {0x00,0x36,0x36,0x00,0x00}},
    {'?', {0x02,0x01,0x51,0x09,0x06}},
    {'A', {0x7E,0x11,0x11,0x11,0x7E}},
    {'B', {0x7F,0x49,0x49,0x49,0x36}},
    {'C', {0x3E,0x41,0x41,0x41,0x22}},
    {'D', {0x7F,0x41,0x41,0x22,0x1C}},
    {'E', {0x7F,0x49,0x49,0x49,0x41}},
    {'F', {0x7F,0x09,0x09,0x09,0x01}},
    {'G', {0x3E,0x41,0x49,0x49,0x7A}},
    {'H', {0x7F,0x08,0x08,0x08,0x7F}},
    {'I', {0x00,0x41,0x7F,0x41,0x00}},
    {'J', {0x20,0x40,0x41,0x3F,0x01}},
    {'K', {0x7F,0x08,0x14,0x22,0x41}},
    {'L', {0x7F,0x40,0x40,0x40,0x40}},
    {'M', {0x7F,0x02,0x0C,0x02,0x7F}},
    {'N', {0x7F,0x04,0x08,0x10,0x7F}},
    {'O', {0x3E,0x41,0x41,0x41,0x3E}},
    {'P', {0x7F,0x09,0x09,0x09,0x06}},
    {'Q', {0x3E,0x41,0x51,0x21,0x5E}},
    {'R', {0x7F,0x09,0x19,0x29,0x46}},
    {'S', {0x46,0x49,0x49,0x49,0x31}},
    {'T', {0x01,0x01,0x7F,0x01,0x01}},
    {'U', {0x3F,0x40,0x40,0x40,0x3F}},
    {'V', {0x1F,0x20,0x40,0x20,0x1F}},
    {'W', {0x3F,0x40,0x38,0x40,0x3F}},
    {'X', {0x63,0x14,0x08,0x14,0x63}},
    {'Y', {0x07,0x08,0x70,0x08,0x07}},
    {'Z', {0x61,0x51,0x49,0x45,0x43}},
};
const uint8_t kBlank[5] = {0,0,0,0,0};

const char* kTextVS = R"GLSL(#version 320 es
layout(location=0) in vec2 aPos;
layout(location=1) in vec2 aUV;
uniform vec2 uScreen;
out vec2 vUV;
void main(){
  vUV = aUV;
  gl_Position = vec4(aPos.x / uScreen.x * 2.0 - 1.0, 1.0 - aPos.y / uScreen.y * 2.0, 0.0, 1.0);
}
)GLSL";

const char* kTextFS = R"GLSL(#version 320 es
precision mediump float;
in vec2 vUV;
uniform sampler2D uTex;
uniform vec4 uColor;
out vec4 o;
void main(){
  float a = texture(uTex, vUV).a;
  if (a < 0.5) discard;
  o = uColor;
}
)GLSL";

constexpr int kAtlasW = 96 * 6;
constexpr int kAtlasH = 8;
}

const uint8_t* terraGlyph(char c) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    for (const GlyphRow& g : kFont) if (g.c == c) return g.b;
    return kBlank;
}

bool DebugText::init() {
    prog_ = gl::program(kTextVS, kTextFS);
    if (!prog_) { LOGW("HUD shader yuklanmadi"); return false; }
    uScreen_ = glGetUniformLocation(prog_, "uScreen");
    uTex_ = glGetUniformLocation(prog_, "uTex");
    uColor_ = glGetUniformLocation(prog_, "uColor");

    uint8_t* px = static_cast<uint8_t*>(std::calloc(static_cast<size_t>(kAtlasW) * kAtlasH * 4, 1));
    if (!px) { glDeleteProgram(prog_); prog_ = 0; return false; }
    for (int i = 0; i < 96; ++i) {
        const uint8_t* g = terraGlyph(static_cast<char>(32 + i));
        for (int col = 0; col < 5; ++col)
            for (int row = 0; row < 7; ++row)
                if (g[col] & (1u << row)) {
                    size_t o = (static_cast<size_t>(row) * kAtlasW + (i * 6 + col)) * 4;
                    px[o] = 255; px[o + 1] = 255; px[o + 2] = 255; px[o + 3] = 255;
                }
    }
    glGenTextures(1, &tex_);
    glBindTexture(GL_TEXTURE_2D, tex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kAtlasW, kAtlasH, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    std::free(px);

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts_), nullptr, GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, reinterpret_cast<void*>(8));
    glBindVertexArray(0);
    LOGI("DebugText HUD tayyor");
    return true;
}

void DebugText::setColor(float r, float g, float b) {
    if (r == cr_ && g == cg_ && b == cb_) return;
    flush();
    cr_ = r; cg_ = g; cb_ = b;
}

void DebugText::flush() {
    if (n_ == 0 || !drawing_) return;
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(n_ * 4 * sizeof(float)), verts_);
    glUniform4f(uColor_, cr_, cg_, cb_, 1.0f);
    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, n_);
    n_ = 0;
}

void DebugText::begin(int w, int h) {
    if (!ok()) return;
    w_ = w > 0 ? w : 1;
    h_ = h > 0 ? h : 1;
    n_ = 0;
    cr_ = cg_ = cb_ = 1.0f;
    drawing_ = true;
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glUseProgram(prog_);
    glUniform2f(uScreen_, static_cast<float>(w_), static_cast<float>(h_));
    glUniform1i(uTex_, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex_);
}

void DebugText::text(float x, float y, float scale, float r, float g, float b, const char* s) {
    if (!drawing_ || !s) return;
    setColor(r, g, b);
    if (scale < 1.0f) scale = 1.0f;
    float cx = x;
    for (const char* p = s; *p; ++p) {
        if (*p == '\n') { cx = x; y += 9.0f * scale; continue; }
        char ch = *p;
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
        const uint8_t* g5 = terraGlyph(ch);
        int slot = (ch >= 32 && ch <= 127) ? (ch - 32) : 0;
        for (int col = 0; col < 5; ++col) {
            if (!g5[col]) continue;
            for (int row = 0; row < 7; ++row) {
                if (!(g5[col] & (1u << row))) continue;
                if (n_ + 24 > kMaxChars * 6 * 4) flush();
                float px = cx + col * scale, py = y + row * scale;
                float uu = (slot * 6 + col + 0.5f) / kAtlasW;
                float vv = (row + 0.5f) / kAtlasH;
                float v[24] = {
                    px, py, uu, vv,
                    px + scale, py, uu, vv,
                    px + scale, py + scale, uu, vv,
                    px, py, uu, vv,
                    px + scale, py + scale, uu, vv,
                    px, py + scale, uu, vv
                };
                std::memcpy(&verts_[n_], v, sizeof(v));
                n_ += 24;
            }
        }
        cx += 6.0f * scale;
    }
}

void DebugText::end() {
    if (!drawing_) return;
    flush();
    drawing_ = false;
    glBindVertexArray(0);
    glUseProgram(0);
    glEnable(GL_DEPTH_TEST);
}

void DebugText::destroy() {
    if (prog_) glDeleteProgram(prog_);
    if (tex_) glDeleteTextures(1, &tex_);
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    prog_ = tex_ = vbo_ = vao_ = 0;
}

void softwareScreen(ANativeWindow* win, const char* l1, const char* l2, const char* l3) {
    if (!win) return;
    int W = ANativeWindow_getWidth(win);
    int H = ANativeWindow_getHeight(win);
    if (W <= 0 || H <= 0) return;
    if (ANativeWindow_setBuffersGeometry(win, W, H, WINDOW_FORMAT_RGBA_8888) != 0) return;
    ANativeWindow_Buffer buf;
    if (ANativeWindow_lock(win, &buf, nullptr) != 0) return;
    if (buf.format != WINDOW_FORMAT_RGBA_8888 && buf.format != WINDOW_FORMAT_RGBX_8888) {
        ANativeWindow_unlockAndPost(win);
        return;
    }
    for (int y = 0; y < buf.height; ++y) {
        uint8_t* row = static_cast<uint8_t*>(buf.bits) + static_cast<size_t>(y) * buf.stride * 4;
        uint8_t shade = static_cast<uint8_t>(10 + (y * 18) / (buf.height > 0 ? buf.height : 1));
        for (int x = 0; x < buf.width; ++x) {
            row[x * 4 + 0] = static_cast<uint8_t>(shade + 14);
            row[x * 4 + 1] = static_cast<uint8_t>(shade / 2);
            row[x * 4 + 2] = static_cast<uint8_t>(shade / 2 + 6);
            row[x * 4 + 3] = 255;
        }
    }
    auto put = [&](int x, int y, uint8_t r, uint8_t g, uint8_t b) {
        if (x < 0 || y < 0 || x >= buf.width || y >= buf.height) return;
        uint8_t* p = static_cast<uint8_t*>(buf.bits) + static_cast<size_t>(y) * buf.stride * 4 + static_cast<size_t>(x) * 4;
        p[0] = r; p[1] = g; p[2] = b; p[3] = 255;
    };
    auto drawText = [&](const char* s, int ox, int oy, int sc, uint8_t r, uint8_t g, uint8_t b) {
        if (!s) return;
        int cx = ox;
        for (const char* p = s; *p; ++p) {
            const uint8_t* gl = terraGlyph(*p);
            for (int col = 0; col < 5; ++col)
                for (int row = 0; row < 7; ++row)
                    if (gl[col] & (1u << row))
                        for (int sy = 0; sy < sc; ++sy)
                            for (int sx = 0; sx < sc; ++sx)
                                put(cx + col * sc + sx, oy + row * sc + sy, r, g, b);
            cx += 6 * sc;
        }
    };
    int sc = buf.width / 260;
    if (sc < 2) sc = 2;
    if (sc > 8) sc = 8;
    int y = buf.height / 4;
    drawText(l1, 16, y, sc, 255, 176, 32);
    drawText(l2, 16, y + 11 * sc, sc, 255, 90, 110);
    drawText(l3, 16, y + 22 * sc, sc, 150, 200, 210);
    for (int x = 0; x < buf.width; ++x) { put(x, y - 6 * sc, 255, 45, 149); put(x, y - 6 * sc + 1, 255, 45, 149); }
    ANativeWindow_unlockAndPost(win);
}
}
