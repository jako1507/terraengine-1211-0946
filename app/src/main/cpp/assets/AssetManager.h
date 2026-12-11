#pragma once
#include <android/asset_manager.h>
#include <memory>
#include <string>
#include <unordered_map>
#include "assets/ModelLoader.h"
#include "assets/TextureLoader.h"

namespace terra {
class AssetManager {
public:
    void init(AAssetManager* mgr);
    AAssetManager* native() const { return mgr_; }
    Model* loadModel(const char* path);
    Texture* loadTexture(const char* path, bool srgb = true);
    Model* proceduralCube();
    Model* proceduralSphere(int rings = 32, int segments = 48);
    Texture* white();
    Texture* flatNormal();
    Texture* checker();
    Texture* detailNormal();
    void clear();
private:
    Texture* cachedProcedural(const char* name, int kind, int size);
    AAssetManager* mgr_ = nullptr;
    std::unordered_map<std::string, std::unique_ptr<Model>> models_;
    std::unordered_map<std::string, std::unique_ptr<Texture>> textures_;
};
}
