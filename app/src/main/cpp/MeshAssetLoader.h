#pragma once

#include <android/asset_manager.h>

#include <string>

#include "GameTypes.h"
#include "MeshBuilder.h"

namespace psx {

struct LoadedMeshAsset {
    MeshData mesh;
    Vec3 boundsMin = {0.0f, 0.0f, 0.0f};
    Vec3 boundsMax = {0.0f, 0.0f, 0.0f};
    bool valid = false;
};

/**
 * Loads lightweight binary .msh assets (generated from CC0 .glb/.obj models)
 * from Android assets/meshes/ into CPU MeshData for batching or GPU upload.
 */
class MeshAssetLoader {
public:
    static LoadedMeshAsset loadFromAssets(AAssetManager* assetManager, const char* assetPath);
    static LoadedMeshAsset loadFromMemory(const uint8_t* data, size_t sizeBytes);
};

}  // namespace psx
