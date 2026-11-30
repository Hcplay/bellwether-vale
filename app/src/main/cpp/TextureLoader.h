#pragma once

#include <GLES3/gl3.h>
#include <android/asset_manager.h>

#include <cstdint>

namespace psx {

enum class TextureWrap {
    Repeat,
    ClampToEdge
};

struct Texture2D {
    GLuint id = 0;
    int width = 0;
    int height = 0;

    bool isValid() const { return id != 0; }
};

/**
 * Loads uncompressed 32-bit (or 24-bit) true-color TGA textures directly from
 * Android AAssetManager and uploads them with authentic PS1 GL_NEAREST filtering
 * and zero mipmaps.
 *
 * UV Orientation Convention:
 *   Uploaded so OpenGL v=0 corresponds to the bottom of the image and v=1 to
 *   the top of the image, regardless of TGA top-left vs bottom-left descriptor.
 */
class TextureLoader {
public:
    static Texture2D loadTgaFromAssets(AAssetManager* assetManager,
                                       const char* assetPath,
                                       TextureWrap wrap = TextureWrap::Repeat);

    static Texture2D createFromRgba(const uint8_t* rgbaPixels,
                                    int width,
                                    int height,
                                    TextureWrap wrap = TextureWrap::Repeat);

    static void destroyTexture(Texture2D& tex);
};

}  // namespace psx
