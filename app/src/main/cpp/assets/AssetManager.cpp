#include "assets/AssetManager.h"
#include "core/Logger.h"

namespace terra {
void AssetManager::init(AAssetManager* mgr) {
    mgr_ = mgr;
    LOGI("AssetManager tayyor");
}

Model* AssetManager::loadModel(const char* path) {
    if (!path) return nullptr;
    auto it = models_.find(path);
    if (it != models_.end()) return it->second.get();
    auto m = std::make_unique<Model>(ModelLoader::load(mgr_, path));
    if (m->meshes.empty()) { LOGW("Model yuklanmadi: %s", path); return nullptr; }
    Model* raw = m.get();
    models_.emplace(path, std::move(m));
    return raw;
}

Texture* AssetManager::loadTexture(const char* path, bool srgb) {
    if (!path) return nullptr;
    std::string key = std::string(path) + (srgb ? "#s" : "#l");
    auto it = textures_.find(key);
    if (it != textures_.end()) return it->second.get();
    auto t = std::make_unique<Texture>(TextureLoader::loadFromAssets(mgr_, path, srgb));
    if (!t->id) return nullptr;
    Texture* raw = t.get();
    textures_.emplace(key, std::move(t));
    return raw;
}

Texture* AssetManager::cachedProcedural(const char* name, int kind, int size) {
    auto it = textures_.find(name);
    if (it != textures_.end()) return it->second.get();
    auto t = std::make_unique<Texture>(TextureLoader::procedural(kind, size));
    Texture* raw = t.get();
    textures_.emplace(name, std::move(t));
    return raw;
}

Model* AssetManager::proceduralCube() {
    auto it = models_.find("@cube");
    if (it != models_.end()) return it->second.get();
    auto m = std::make_unique<Model>(ModelLoader::makeCube());
    Model* raw = m.get();
    models_.emplace("@cube", std::move(m));
    return raw;
}

Model* AssetManager::proceduralSphere(int rings, int segments) {
    std::string key = "@sphere" + std::to_string(rings) + "x" + std::to_string(segments);
    auto it = models_.find(key);
    if (it != models_.end()) return it->second.get();
    auto m = std::make_unique<Model>(ModelLoader::makeSphere(rings, segments));
    Model* raw = m.get();
    models_.emplace(key, std::move(m));
    return raw;
}

Texture* AssetManager::white() { return cachedProcedural("@white", 2, 1); }
Texture* AssetManager::flatNormal() { return cachedProcedural("@flatnormal", 3, 1); }
Texture* AssetManager::checker() { return cachedProcedural("@checker", 0, 256); }
Texture* AssetManager::detailNormal() { return cachedProcedural("@detailnormal", 1, 256); }

void AssetManager::clear() {
    for (auto& kv : models_) ModelLoader::destroy(*kv.second);
    for (auto& kv : textures_) TextureLoader::destroy(*kv.second);
    models_.clear();
    textures_.clear();
}
}
