#pragma once

#include <cstdio>
#include <sys/types.h>
#include <string>

struct AAssetManager {};
struct AAsset { std::FILE* file; off_t size; };
constexpr int AASSET_MODE_BUFFER = 3;

inline AAsset* AAssetManager_open(AAssetManager*, const char* name, int) {
    auto* file = std::fopen((std::string("/game/") + name).c_str(), "rb");
    if (!file) return nullptr;
    std::fseek(file, 0, SEEK_END);
    const auto size = std::ftell(file);
    std::rewind(file);
    return new AAsset{file, size};
}

inline off_t AAsset_getLength(AAsset* asset) { return asset->size; }
inline int AAsset_read(AAsset* asset, void* buffer, size_t size) {
    return static_cast<int>(std::fread(buffer, 1, size, asset->file));
}
inline void AAsset_close(AAsset* asset) { std::fclose(asset->file); delete asset; }
