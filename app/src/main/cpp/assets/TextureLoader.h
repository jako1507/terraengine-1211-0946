#pragma once
#include <GLES3/gl32.h>
#include <android/asset_manager.h>
#include <cstdint>
#include <cstddef>
#include <vector>

namespace terra {
struct Texture {
    GLuint id = 0;
    int width = 0;
    int height = 0;
    bool srgb = false;
};

class TextureLoader {
public:
    static bool readAsset(AAssetManager* mgr, const char* path, std::vector<uint8_t>& out);
    static bool decodePNG(const uint8_t* data, size_t size, std::vector<uint8_t>& rgba, int& w, int& h);
    static bool decodeTGA(const uint8_t* data, size_t size, std::vector<uint8_t>& rgba, int& w, int& h);
    static Texture upload(int w, int h, const uint8_t* rgba, bool srgb, bool mipmaps = true);
    static Texture loadFromMemory(const uint8_t* data, size_t size, bool srgb);
    static Texture loadFromAssets(AAssetManager* mgr, const char* path, bool srgb);
    static Texture procedural(int kind, int size);
    static void destroy(Texture& t);
};
}
