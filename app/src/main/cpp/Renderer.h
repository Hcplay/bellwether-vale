#pragma once

#include <GLES3/gl3.h>
#include <android/asset_manager.h>

#include <array>

#include "GameTypes.h"
#include "MeshBuilder.h"
#include "Shader.h"
#include "SpriteAtlas.h"
#include "TextureLoader.h"

namespace psx {

enum class TextureId : size_t {
    CobbleFloor = 0,
    CastleWall,
    ArchStone,
    StairStone,
    DarkWood,
    KnightArmor,
    SwordSteel,
    FoliageLeaves,
    SkyEmerald,
    TowerSilhouette,
    TerrainAsh,
    TerrainMoss,
    ObsidianStone,
    DeadBark,
    RoadCobble,
    ValePalette,
    FerryPalette,
    VertexColor,
    Count
};

struct RenderBatch {
    const GpuMesh* mesh = nullptr;
    GLuint textureId = 0;
    Mat4 model = Mat4::identity();
    Vec4 tint = {1.0f, 1.0f, 1.0f, 1.0f};
    float metallic = 0.0f;
    float specPower = 24.0f;
    float fogFactor = 1.0f;
    bool doubleSided = false;
    float emission = 0.0f;
    Vec2 textureScroll{};
    bool spriteMode = false;
    Vec4 spriteUvRect = {0.0f, 0.0f, 1.0f, 1.0f};
};

struct RenderFrameParams {
    Mat4 view = Mat4::identity();
    Mat4 proj = Mat4::identity();
    Vec3 cameraPos = {0.0f, 0.0f, 0.0f};
    Vec3 lightAt{};
    float timeSec = 0.0f;
    float damageFlash = 0.0f;
    float parryFlash = 0.0f;
    Vec3 fogColor = {0.106f, 0.322f, 0.122f};        // #1b521f
    Vec3 fogHorizonColor = {0.157f, 0.431f, 0.173f}; // #286e2c
    float fogStart = 12.0f;
    float valeSkyBlend = 0.0f;
    float fogDensity = 0.036f;
    float fogHeightBase = 10.0f;
    float fogHeightFalloff = 0.055f;
    Vec3 lightDir = {-0.38f, 0.85f, 0.35f};
    Vec3 lightColor = {0.82f, 0.90f, 0.78f};
    Vec3 ambientColor = {0.26f, 0.34f, 0.24f};
};

/**
 * OpenGL ES 3.0 PS1 Retro Rendering Pipeline:
 *   1. Offscreen low-res FBO (320x180 / 426x240 / 480x270 / 640x360, GL_NEAREST)
 *   2. Animated swirling emerald storm sky dome pass
 *   3. World & knight pass with clip-space vertex snap, affine UV mix,
 *      metallic specular, alpha-cutout discard, and toxic green distance+height fog
 *   4. First-person sword/gauntlet pass after depth clear
 *   5. Fullscreen 16:9 GL_NEAREST upscale blit with 8x8 Bayer RGB555 dithering
 *      plus damage/parry screen flashes
 */
class Renderer {
public:
    Renderer() = default;
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool init(AAssetManager* assetManager);
    void shutdown();

    void onSurfaceChanged(int screenWidth, int screenHeight);
    void setPsxPreset(int presetIndex);
    void setPsxOptions(bool vertexSnapEnabled,
                       bool ditherEnabled,
                       float affineStrength = 0.0f);

    void beginFrame(const RenderFrameParams& params);
    bool visible(Vec3 center, float radius, float farLimit) const;
    void drawHalo(Vec3 center, float radius, Vec4 tint, float turn = 0);
    void drawShadow(Vec3 position, float radius);
    void drawSparks(Vec3 origin, float age, bool gold);
    void drawWorldBatch(const RenderBatch& batch);
    void drawSprite(SpriteArchetype type,
                    SpriteAnim anim,
                    float animTimeSec,
                    float animDurationSec,
                    const Vec3& worldPos,
                    float entityYawRad,
                    float width,
                    float height,
                    const Vec4& tint = {1.0f, 1.0f, 1.0f, 1.0f},
                    bool forwardIsPosZ = false,
                    float emission = 0.0f);
    void beginFirstPersonPass();
    void drawFirstPersonBatch(const RenderBatch& batch);
    void endFrameAndBlit();

    GLuint getTexture(TextureId id) const;
    const GpuMesh& unitQuad() const { return fullscreenQuad_; }
    int getPresetIndex() const { return presetIndex_; }
    int getFboWidth() const { return fboWidth_; }
    int getFboHeight() const { return fboHeight_; }
    float getRenderAspect() const;
    bool isVertexSnapEnabled() const { return vertexSnapEnabled_; }
    bool isDitherEnabled() const { return ditherEnabled_; }
    float getAffineStrength() const { return affineStrength_; }
    bool isInitialized() const { return initialized_; }

private:
    bool createOrResizeFbo(int width, int height);
    void destroyFbo();
    void cacheUniformLocations();
    void updateBlitViewport();

    bool initialized_ = false;
    int presetIndex_ = 0;
    int fboWidth_ = 320;
    int fboHeight_ = 180;
    int snapGridW_ = 320;
    int snapGridH_ = 180;

    int screenWidth_ = 1280;
    int screenHeight_ = 720;
    int blitX_ = 0;
    int blitY_ = 0;
    int blitW_ = 1280;
    int blitH_ = 720;

    bool vertexSnapEnabled_ = false;
    bool ditherEnabled_ = true;
    float affineStrength_ = 0.0f;

    RenderFrameParams currentParams_{};
    bool cullingEnabled_ = true;

    GLuint fbo_ = 0;
    GLuint fboColorTex_ = 0;
    GLuint fboDepthRbo_ = 0;

    Shader worldShader_;
    Shader skyShader_;
    Shader blitShader_;

    GpuMesh skyDome_;
    GpuMesh fullscreenQuad_;
    GpuMesh sparkMesh_, halo_, shadow_;
    SpriteAtlas spriteAtlas_;

    std::array<Texture2D, static_cast<size_t>(TextureId::Count)> textures_{};

    // Cached uniform locations (zero per-frame string lookups)
    struct WorldUniforms {
        GLint model = -1;
        GLint view = -1;
        GLint proj = -1;
        GLint vertexSnap = -1;
        GLint snapGrid = -1;
        GLint lightDir = -1;
        GLint lightColor = -1;
        GLint ambientColor = -1;
        GLint diffuseTex = -1;
        GLint ashTex = -1, pathTex = -1;
        GLint affineStrength = -1;
        GLint tintColor = -1;
        GLint cameraPos = -1;
        GLint metallic = -1;
        GLint specPower = -1;
        GLint fogColor = -1;
        GLint fogHorizonColor = -1;
        GLint fogStart = -1;
        GLint fogDensity = -1;
        GLint fogHeightBase = -1;
        GLint fogHeightFalloff = -1;
        GLint fogFactorScale = -1;
        GLint emission = -1;
        GLint textureScroll = -1;
        GLint worldTime = -1;
        GLint lightAt = -1;
        GLint spriteMode = -1;
        GLint spriteUvRect = -1;
    } worldU_;

    struct SkyUniforms {
        GLint view = -1;
        GLint proj = -1;
        GLint skyTex = -1;
        GLint valeSkyBlend = -1;
        GLint time = -1;
        GLint fogColor = -1;
        GLint fogHorizonColor = -1;
    } skyU_;

    struct BlitUniforms {
        GLint sceneTex = -1;
        GLint fboSize = -1;
        GLint ditherEnabled = -1;
        GLint damageFlash = -1;
        GLint parryFlash = -1;
    } blitU_;
};

}  // namespace psx
