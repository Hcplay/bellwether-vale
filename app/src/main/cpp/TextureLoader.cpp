#include "TextureLoader.h"

#include <android/log.h>

#include <vector>

namespace psx {

namespace {
constexpr const char* kLogTag = "DarkFantasyPSX";

inline uint16_t readU16LE(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}
}  // namespace

Texture2D TextureLoader::loadTgaFromAssets(AAssetManager* assetManager,
                                           const char* assetPath,
                                           TextureWrap wrap) {
    Texture2D result;
    if (!assetManager || !assetPath) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "TextureLoader::loadTgaFromAssets invalid arguments");
        return result;
    }

    AAsset* asset = AAssetManager_open(assetManager, assetPath, AASSET_MODE_BUFFER);
    if (!asset) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "Failed to open TGA asset: %s", assetPath);
        return result;
    }

    const off_t assetLen = AAsset_getLength(asset);
    if (assetLen < 18) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "TGA asset too small (%ld bytes): %s",
                            static_cast<long>(assetLen), assetPath);
        AAsset_close(asset);
        return result;
    }

    std::vector<uint8_t> raw(static_cast<size_t>(assetLen));
    const int bytesRead = AAsset_read(asset, raw.data(), static_cast<size_t>(assetLen));
    AAsset_close(asset);

    if (bytesRead != assetLen) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "Short read on TGA asset: %s", assetPath);
        return result;
    }

    const uint8_t idLength = raw[0];
    const uint8_t colorMapType = raw[1];
    const uint8_t imageType = raw[2];
    const uint16_t colorMapLength = readU16LE(&raw[5]);
    const uint8_t colorMapDepth = raw[7];
    const uint16_t width = readU16LE(&raw[12]);
    const uint16_t height = readU16LE(&raw[14]);
    const uint8_t bpp = raw[16];
    const uint8_t descriptor = raw[17];

    if (imageType != 2 || (bpp != 32 && bpp != 24) || width == 0 || height == 0) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "Unsupported TGA format in %s (type=%u, bpp=%u, %ux%u)",
                            assetPath, imageType, bpp, width, height);
        return result;
    }

    size_t colorMapBytes = 0;
    if (colorMapType != 0 && colorMapLength > 0) {
        colorMapBytes = static_cast<size_t>(colorMapLength) * ((colorMapDepth + 7u) / 8u);
    }

    const size_t pixelOffset = 18u + static_cast<size_t>(idLength) + colorMapBytes;
    const size_t bytesPerPixel = static_cast<size_t>(bpp / 8u);
    const size_t expectedPixelBytes = static_cast<size_t>(width) * static_cast<size_t>(height) * bytesPerPixel;

    if (pixelOffset + expectedPixelBytes > raw.size()) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "Truncated TGA pixel payload in %s", assetPath);
        return result;
    }

    const bool topOrigin = (descriptor & 0x20u) != 0;
    std::vector<uint8_t> rgba(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);

    const uint8_t* srcBase = raw.data() + pixelOffset;
    for (uint16_t y = 0; y < height; ++y) {
        const uint16_t dstY = topOrigin ? static_cast<uint16_t>(height - 1u - y) : y;
        const uint8_t* srcRow = srcBase + static_cast<size_t>(y) * width * bytesPerPixel;
        uint8_t* dstRow = rgba.data() + static_cast<size_t>(dstY) * width * 4u;

        for (uint16_t x = 0; x < width; ++x) {
            const uint8_t b = srcRow[x * bytesPerPixel + 0];
            const uint8_t g = srcRow[x * bytesPerPixel + 1];
            const uint8_t r = srcRow[x * bytesPerPixel + 2];
            const uint8_t a = (bytesPerPixel == 4) ? srcRow[x * bytesPerPixel + 3] : 255u;

            dstRow[x * 4 + 0] = r;
            dstRow[x * 4 + 1] = g;
            dstRow[x * 4 + 2] = b;
            dstRow[x * 4 + 3] = a;
        }
    }

    result = createFromRgba(rgba.data(), static_cast<int>(width), static_cast<int>(height), wrap);
    if (result.isValid()) {
        __android_log_print(ANDROID_LOG_INFO, kLogTag,
                            "Loaded PSX TGA '%s' (%dx%d, id=%u)",
                            assetPath, result.width, result.height, result.id);
    }
    return result;
}

Texture2D TextureLoader::createFromRgba(const uint8_t* rgbaPixels,
                                        int width,
                                        int height,
                                        TextureWrap wrap) {
    Texture2D tex;
    if (!rgbaPixels || width <= 0 || height <= 0) {
        return tex;
    }

    GLuint id = 0;
    glGenTextures(1, &id);
    if (id == 0) {
        return tex;
    }

    glBindTexture(GL_TEXTURE_2D, id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    const GLint wrapGl = (wrap == TextureWrap::ClampToEdge) ? GL_CLAMP_TO_EDGE : GL_REPEAT;
    const bool tiled = wrap == TextureWrap::Repeat;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, tiled ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapGl);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapGl);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
    if (!tiled) glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);

    glTexImage2D(GL_TEXTURE_2D,
                 0,
                 GL_RGBA8,
                 width,
                 height,
                 0,
                 GL_RGBA,
                 GL_UNSIGNED_BYTE,
                 rgbaPixels);
    if (tiled) glGenerateMipmap(GL_TEXTURE_2D);

    glBindTexture(GL_TEXTURE_2D, 0);

    tex.id = id;
    tex.width = width;
    tex.height = height;
    return tex;
}

void TextureLoader::destroyTexture(Texture2D& tex) {
    if (tex.id != 0) {
        glDeleteTextures(1, &tex.id);
        tex.id = 0;
    }
    tex.width = 0;
    tex.height = 0;
}

}  // namespace psx
