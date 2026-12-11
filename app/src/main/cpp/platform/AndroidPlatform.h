#pragma once
#include <android_native_app_glue.h>
#include <android/asset_manager.h>
#include <android/sensor.h>
#include <android/looper.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl32.h>
#include <cstdint>
#include "math/TerraMath.h"

namespace terra {
struct TouchPoint {
    int32_t id = -1;
    float x = 0, y = 0, px = 0, py = 0;
    float startX = 0, startY = 0, startTime = 0, moved = 0;
    bool down = false, justPressed = false, justReleased = false;
};

class AndroidPlatform {
public:
    bool init(android_app* app);
    void shutdown();
    bool frameBegin();
    void frameEnd();
    bool canRender() const { return surfaceValid_ && window_ != nullptr; }
    bool running() const { return !quit_; }
    bool glReady() const { return glOk_; }
    int glMajor() const { return glMajor_; }
    int glMinor() const { return glMinor_; }
    const char* eglStatus() const { return eglErr_; }
    ANativeWindow* window() const { return window_; }
    int width() const { return width_; }
    int height() const { return height_; }
    float deltaTime() const { return dt_; }
    float fps() const { return fps_; }
    float time() const { return time_; }
    AAssetManager* assetManager() const { return app_ ? app_->activity->assetManager : nullptr; }
    android_app* app() const { return app_; }
    Vec3 accelerometer() const { return accel_; }
    Vec3 gyroscope() const { return gyro_; }
    int touchCount() const { return kMaxTouches; }
    const TouchPoint& touch(int i) const { return touches_[i]; }
    int activeTouches() const;
private:
    static void cmdThunk(android_app* app, int32_t cmd);
    static int32_t inputThunk(android_app* app, AInputEvent* ev);
    void handleCmd(int32_t cmd);
    int32_t handleInput(AInputEvent* ev);
    bool initEGL();
    void createSurface();
    void destroySurface();
    void termEGL();
    void pollSensors();
    TouchPoint* findTouch(int32_t id);
    TouchPoint* allocTouch(int32_t id);
    static uint64_t nowNs();

    android_app* app_ = nullptr;
    ANativeWindow* window_ = nullptr;
    EGLDisplay display_ = EGL_NO_DISPLAY;
    EGLSurface surface_ = EGL_NO_SURFACE;
    EGLContext context_ = EGL_NO_CONTEXT;
    EGLConfig config_ = nullptr;
    ASensorManager* sensorManager_ = nullptr;
    ASensorEventQueue* sensorQueue_ = nullptr;
    const ASensor* accelSensor_ = nullptr;
    const ASensor* gyroSensor_ = nullptr;
    TouchPoint touches_[10];
    static constexpr int kMaxTouches = 10;
    Vec3 accel_{0, 0, 0}, gyro_{0, 0, 0};
    int width_ = 0, height_ = 0, glMajor_ = 0, glMinor_ = 0;
    uint64_t lastTime_ = 0;
    float dt_ = 0.0f, time_ = 0.0f, fps_ = 0.0f, fpsAcc_ = 0.0f;
    int fpsFrames_ = 0;
    bool surfaceValid_ = false, quit_ = false, hasFocus_ = false, eglReady_ = false, glOk_ = false;
    const char* eglErr_ = "OK";
};
}
