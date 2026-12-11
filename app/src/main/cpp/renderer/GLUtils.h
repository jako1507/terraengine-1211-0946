#pragma once
#include <GLES3/gl32.h>
#include <cstring>
#include <cstdio>
#include <string>
#include "core/Logger.h"

namespace terra { namespace gl {
struct Caps {
    int major = 3;
    int minor = 0;
    bool es32 = false;
    int maxTex = 2048;
    bool floatRT = false;
    bool detected = false;
};
inline Caps& caps() { static Caps c; return c; }

inline void detectCaps() {
    Caps& c = caps();
    const char* ver = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    if (ver) {
        int a = 0, b = 0;
        if (std::sscanf(ver, "OpenGL ES %d.%d", &a, &b) == 2) { c.major = a; c.minor = b; }
        LOGI("GL_VERSION: %s", ver);
    } else {
        LOGW("glGetString(GL_VERSION) null");
    }
    c.es32 = (c.major > 3) || (c.major == 3 && c.minor >= 2);
    GLint mt = 2048;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &mt);
    c.maxTex = mt > 0 ? mt : 2048;
    const char* ext = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    c.floatRT = ext && (std::strstr(ext, "GL_EXT_color_buffer_float") ||
                        std::strstr(ext, "GL_EXT_color_buffer_half_float"));
    c.detected = true;
    LOGI("Caps: ES %d.%d | es32=%d | maxTex=%d | floatRT=%d",
         c.major, c.minor, c.es32 ? 1 : 0, c.maxTex, c.floatRT ? 1 : 0);
}

inline std::string versionize(const char* src) {
    std::string s(src ? src : "");
    if (!caps().es32) {
        size_t p = s.find("#version 320 es");
        if (p != std::string::npos) s.replace(p, 15, "#version 300 es");
    }
    return s;
}

inline GLuint shader(GLenum type, const char* src) {
    std::string text = versionize(src);
    const char* p = text.c_str();
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &p, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        LOGE("Shader xatosi (ES %d.%d): %s", caps().major, caps().minor, log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

inline GLuint program(const char* vsSrc, const char* fsSrc) {
    GLuint vs = shader(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = shader(GL_FRAGMENT_SHADER, fsSrc);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return 0;
    }
    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        LOGE("Program link xatosi: %s", log);
        glDeleteProgram(p);
        p = 0;
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return p;
}

inline bool fboComplete(const char* name) {
    GLenum s = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (s != GL_FRAMEBUFFER_COMPLETE) { LOGE("%s FBO to'liq emas: 0x%X", name, s); return false; }
    return true;
}

inline bool hasExtension(const char* name) {
    const char* ext = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    return ext && std::strstr(ext, name) != nullptr;
}

inline void check(const char* where) {
    GLenum e = glGetError();
    if (e != GL_NO_ERROR) LOGE("GL xato (%s): 0x%X", where, e);
}
} }
