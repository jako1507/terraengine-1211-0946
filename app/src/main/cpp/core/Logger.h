#pragma once
#include <android/log.h>
#include <cstdarg>
#include <cstdint>

#define TERRA_TAG "TERRA"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, TERRA_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, TERRA_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, TERRA_TAG, __VA_ARGS__)
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, TERRA_TAG, __VA_ARGS__)

namespace terra {
class Logger {
public:
    static void info(const char* fmt, ...) {
        va_list a; va_start(a, fmt);
        __android_log_vprint(ANDROID_LOG_INFO, TERRA_TAG, fmt, a);
        va_end(a);
    }
    static void warn(const char* fmt, ...) {
        va_list a; va_start(a, fmt);
        __android_log_vprint(ANDROID_LOG_WARN, TERRA_TAG, fmt, a);
        va_end(a);
    }
    static void error(const char* fmt, ...) {
        va_list a; va_start(a, fmt);
        __android_log_vprint(ANDROID_LOG_ERROR, TERRA_TAG, fmt, a);
        va_end(a);
    }
    static void fps(float dt, int bodies, int contacts, int draws) {
        acc_ += dt; ++frames_;
        if (acc_ >= 1.0f) {
            LOGI("FPS %.1f | frame %.2f ms | body %d | contact %d | draw %d",
                 frames_ / acc_, acc_ * 1000.0f / frames_, bodies, contacts, draws);
            acc_ = 0.0f; frames_ = 0;
        }
    }
private:
    inline static float acc_ = 0.0f;
    inline static int frames_ = 0;
};
}
