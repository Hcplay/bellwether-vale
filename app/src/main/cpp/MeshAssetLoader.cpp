#include "MeshAssetLoader.h"

#include <android/log.h>

#include <cstring>
#include <vector>

namespace psx {

namespace {
constexpr const char* kLogTag = "DarkFantasyPSX";
}

LoadedMeshAsset MeshAssetLoader::loadFromAssets(AAssetManager* assetManager, const char* assetPath) {
    LoadedMeshAsset result;
    if (!assetManager || !assetPath) return result;

    AAsset* asset = AAssetManager_open(assetManager, assetPath, AASSET_MODE_BUFFER);
    if (!asset) {
        __android_log_print(ANDROID_LOG_WARN, kLogTag, "MeshAssetLoader: missing %s", assetPath);
        return result;
    }

    const off_t len = AAsset_getLength(asset);
    if (len <= 0) {
        AAsset_close(asset);
        return result;
    }

    std::vector<uint8_t> buf(static_cast<size_t>(len));
    const int readBytes = AAsset_read(asset, buf.data(), static_cast<size_t>(len));
    AAsset_close(asset);

    if (readBytes != len) {
        __android_log_print(ANDROID_LOG_WARN, kLogTag, "MeshAssetLoader: short read %s", assetPath);
        return result;
    }

    result = loadFromMemory(buf.data(), buf.size());
    if (!result.valid) {
        __android_log_print(ANDROID_LOG_WARN, kLogTag, "MeshAssetLoader: invalid .msh %s", assetPath);
    }
    return result;
}

LoadedMeshAsset MeshAssetLoader::loadFromMemory(const uint8_t* data, size_t sizeBytes) {
    LoadedMeshAsset result;
    // Header: 4B magic ("PMSH") + 3*uint32 (version, vCount, iCount) + 6*float (bmin, bmax) = 40 bytes
    constexpr size_t kHeaderSize = 40;
    if (!data || sizeBytes < kHeaderSize) return result;
    if (std::memcmp(data, "PMSH", 4) != 0) return result;

    uint32_t version = 0;
    uint32_t vCount = 0;
    uint32_t iCount = 0;
    std::memcpy(&version, data + 4, 4);
    std::memcpy(&vCount, data + 8, 4);
    std::memcpy(&iCount, data + 12, 4);
    if (version != 1 || vCount == 0 || iCount == 0 || vCount > 65536 || iCount > 500000) return result;

    std::memcpy(&result.boundsMin.x, data + 16, 12);
    std::memcpy(&result.boundsMax.x, data + 28, 12);

    const size_t vertBytes = static_cast<size_t>(vCount) * 48;
    const size_t idxBytes = static_cast<size_t>(iCount) * 2;
    const size_t payloadAvail = sizeBytes - kHeaderSize;
    if (payloadAvail < vertBytes || (payloadAvail - vertBytes) < idxBytes) return result;

    result.mesh.vertices.resize(vCount);
    result.mesh.indices.resize(iCount);

    const uint8_t* vPtr = data + kHeaderSize;
    for (uint32_t i = 0; i < vCount; ++i) {
        float raw[12];
        std::memcpy(raw, vPtr + static_cast<size_t>(i) * 48, 48);
        Vertex& v = result.mesh.vertices[i];
        v.pos = {raw[0], raw[1], raw[2]};
        v.normal = {raw[3], raw[4], raw[5]};
        v.uv = {raw[6], raw[7]};
        const uint8_t r = static_cast<uint8_t>(clampf(raw[8] * 255.0f, 0.0f, 255.0f));
        const uint8_t g = static_cast<uint8_t>(clampf(raw[9] * 255.0f, 0.0f, 255.0f));
        const uint8_t b = static_cast<uint8_t>(clampf(raw[10] * 255.0f, 0.0f, 255.0f));
        const uint8_t a = static_cast<uint8_t>(clampf(raw[11] * 255.0f, 0.0f, 255.0f));
        v.colorRgba = packRgba8(r, g, b, a);
    }

    const uint8_t* iPtr = vPtr + vertBytes;
    for (uint32_t i = 0; i < iCount; ++i) {
        uint16_t idx = 0;
        std::memcpy(&idx, iPtr + static_cast<size_t>(i) * 2, 2);
        if (static_cast<uint32_t>(idx) >= vCount) {
            result.mesh.clear();
            return result;
        }
        result.mesh.indices[i] = static_cast<uint32_t>(idx);
    }

    result.valid = true;
    return result;
}

}  // namespace psx
