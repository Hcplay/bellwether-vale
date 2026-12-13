#include "Renderer.h"
#include "Armor.h"

#include <android/log.h>

#include <algorithm>

namespace psx {

namespace {
constexpr const char* kLogTag = "DarkFantasyPSX";

struct TextureAssetSpec {
    TextureId id;
    const char* assetPath;
    TextureWrap wrap;
};

constexpr std::array<TextureAssetSpec, static_cast<size_t>(TextureId::Count)> kTextureSpecs = {{
    {TextureId::CobbleFloor,     "textures/cobble_floor.tga",     TextureWrap::Repeat},
    {TextureId::CastleWall,      "textures/castle_wall.tga",      TextureWrap::Repeat},
    {TextureId::ArchStone,       "textures/arch_stone.tga",       TextureWrap::Repeat},
    {TextureId::StairStone,      "textures/stair_stone.tga",      TextureWrap::Repeat},
    {TextureId::DarkWood,        "textures/dark_wood.tga",        TextureWrap::Repeat},
    {TextureId::KnightArmor,     "textures/knight_armor.tga",     TextureWrap::ClampToEdge},
    {TextureId::SwordSteel,      "textures/sword_steel.tga",      TextureWrap::ClampToEdge},
    {TextureId::FoliageLeaves,   "textures/foliage_leaves.tga",   TextureWrap::ClampToEdge},
    {TextureId::SkyEmerald,      "textures/sky_emerald.tga",      TextureWrap::Repeat},
    {TextureId::TowerSilhouette, "textures/tower_silhouette.tga", TextureWrap::Repeat},
    {TextureId::TerrainAsh,      "textures/terrain_ash.tga",      TextureWrap::Repeat},
    {TextureId::TerrainMoss,     "textures/terrain_moss.tga",     TextureWrap::Repeat},
    {TextureId::ObsidianStone,   "textures/obsidian_stone.tga",   TextureWrap::Repeat},
    {TextureId::DeadBark,        "textures/dead_bark.tga",        TextureWrap::Repeat},
    {TextureId::RoadCobble,      "textures/road_cobble.tga",      TextureWrap::Repeat},
    {TextureId::ValePalette,     "textures/vale_palette.tga",     TextureWrap::ClampToEdge},
    {TextureId::FerryPalette,    "textures/vale_ferry_palette.tga", TextureWrap::ClampToEdge},
    {TextureId::VertexColor,     nullptr,                        TextureWrap::ClampToEdge}
}};
}  // namespace

Renderer::~Renderer() {
    shutdown();
}

bool Renderer::init(AAssetManager* assetManager) {
    shutdown();

    if (!assetManager) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag, "Renderer::init null AAssetManager");
        return false;
    }

    if (!worldShader_.loadFromAssets(assetManager, "psx_world.vert", "psx_world.frag") ||
        !skyShader_.loadFromAssets(assetManager, "psx_sky.vert", "psx_sky.frag") ||
        !blitShader_.loadFromAssets(assetManager, "psx_blit.vert", "psx_blit.frag")) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag, "Renderer::init shader load failed");
        shutdown();
        return false;
    }

    cacheUniformLocations();

    for (const auto& spec : kTextureSpecs) {
        if (spec.id == TextureId::KnightArmor) {
            textures_[static_cast<size_t>(spec.id)] = forgeArmor();
            continue;
        }
        if (!spec.assetPath) {
            const uint8_t flat[4] = {255, 255, 255, 255};
            textures_[static_cast<size_t>(spec.id)] = TextureLoader::createFromRgba(flat, 1, 1, spec.wrap);
            continue;
        }
        Texture2D tex = TextureLoader::loadTgaFromAssets(assetManager, spec.assetPath, spec.wrap);
        if (!tex.isValid()) {
            __android_log_print(ANDROID_LOG_WARN, kLogTag,
                                "Texture load failed for %s; using 1x1 fallback",
                                spec.assetPath);
            const uint8_t fallback[4] = {128, 128, 128, 255};
            tex = TextureLoader::createFromRgba(fallback, 1, 1, spec.wrap);
        }
        textures_[static_cast<size_t>(spec.id)] = tex;
    }

    skyDome_ = MeshBuilder::createSkyDome(180.0f, 12, 24);
    fullscreenQuad_ = MeshBuilder::createFullscreenQuad();
    MeshData spark;
    MeshBuilder::addCylinder(spark, 0.50f, 0.03f, 1.0f, 4);
    sparkMesh_ = spark.uploadToGpu();
    MeshData halo, shade;
    auto point=[](int i,float r) {
        const float a=i*kTwoPi/64;
        return Vec3{std::cos(a)*r,0,std::sin(a)*r};
    };
    for (int i=0;i<64;i++) {
        const float inner=i%8==0 ? .74f : .953f;
        MeshBuilder::addQuad(halo,point(i,inner),point(i+1,.953f),point(i+1,1),point(i,1),
                             {0,1,0},{},{},{},{});
    }
    MeshBuilder::addQuad(shade,{-1,0,-1},{-1,0,1},{1,0,1},{1,0,-1},
                         {0,1,0},{0,0},{0,1},{1,1},{1,0});
    halo_=halo.uploadToGpu();
    shadow_=shade.uploadToGpu();
    spriteAtlas_.build();

    const PsxPreset& preset = kPsxPresets[static_cast<size_t>(presetIndex_)];
    fboWidth_ = preset.width;
    fboHeight_ = preset.height;
    snapGridW_ = preset.snapGridW;
    snapGridH_ = preset.snapGridH;

    if (!createOrResizeFbo(fboWidth_, fboHeight_)) {
        shutdown();
        return false;
    }

    updateBlitViewport();
    initialized_ = true;
    __android_log_print(ANDROID_LOG_INFO, kLogTag,
                        "Renderer initialized (FBO=%dx%d, snap=%dx%d)",
                        fboWidth_, fboHeight_, snapGridW_, snapGridH_);
    return true;
}

void Renderer::shutdown() {
    initialized_ = false;
    destroyFbo();
    skyDome_.destroy();
    fullscreenQuad_.destroy();
    sparkMesh_.destroy();
    halo_.destroy();
    shadow_.destroy();
    spriteAtlas_.destroy();

    for (Texture2D& tex : textures_) {
        TextureLoader::destroyTexture(tex);
    }

    worldShader_.destroy();
    skyShader_.destroy();
    blitShader_.destroy();
}

void Renderer::cacheUniformLocations() {
    worldU_.model = worldShader_.getUniformLocation("uModel");
    worldU_.view = worldShader_.getUniformLocation("uView");
    worldU_.proj = worldShader_.getUniformLocation("uProj");
    worldU_.vertexSnap = worldShader_.getUniformLocation("uVertexSnap");
    worldU_.snapGrid = worldShader_.getUniformLocation("uSnapGrid");
    worldU_.lightDir = worldShader_.getUniformLocation("uLightDir");
    worldU_.lightColor = worldShader_.getUniformLocation("uLightColor");
    worldU_.ambientColor = worldShader_.getUniformLocation("uAmbientColor");
    worldU_.diffuseTex = worldShader_.getUniformLocation("uDiffuseTex");
    worldU_.ashTex = worldShader_.getUniformLocation("uAsh");
    worldU_.pathTex = worldShader_.getUniformLocation("uPath");
    worldU_.affineStrength = worldShader_.getUniformLocation("uAffineStrength");
    worldU_.tintColor = worldShader_.getUniformLocation("uTintColor");
    worldU_.cameraPos = worldShader_.getUniformLocation("uCameraPos");
    worldU_.metallic = worldShader_.getUniformLocation("uMetallic");
    worldU_.specPower = worldShader_.getUniformLocation("uSpecPower");
    worldU_.fogColor = worldShader_.getUniformLocation("uFogColor");
    worldU_.fogHorizonColor = worldShader_.getUniformLocation("uFogHorizonColor");
    worldU_.fogStart = worldShader_.getUniformLocation("uFogStart");
    worldU_.fogDensity = worldShader_.getUniformLocation("uFogDensity");
    worldU_.fogHeightBase = worldShader_.getUniformLocation("uFogHeightBase");
    worldU_.fogHeightFalloff = worldShader_.getUniformLocation("uFogHeightFalloff");
    worldU_.fogFactorScale = worldShader_.getUniformLocation("uFogFactorScale");
    worldU_.emission = worldShader_.getUniformLocation("uEmission");
    worldU_.textureScroll = worldShader_.getUniformLocation("uTextureScroll");
    worldU_.worldTime = worldShader_.getUniformLocation("uWorldTime");
    worldU_.lightAt = worldShader_.getUniformLocation("uLightAt");
    worldU_.spriteMode = worldShader_.getUniformLocation("uSpriteMode");
    worldU_.spriteUvRect = worldShader_.getUniformLocation("uSpriteUvRect");

    skyU_.view = skyShader_.getUniformLocation("uView");
    skyU_.proj = skyShader_.getUniformLocation("uProj");
    skyU_.valeSkyBlend = skyShader_.getUniformLocation("uValeSkyBlend");
    skyU_.skyTex = skyShader_.getUniformLocation("uSkyTex");
    skyU_.time = skyShader_.getUniformLocation("uTime");
    skyU_.fogColor = skyShader_.getUniformLocation("uFogColor");
    skyU_.fogHorizonColor = skyShader_.getUniformLocation("uFogHorizonColor");

    blitU_.sceneTex = blitShader_.getUniformLocation("uSceneTex");
    blitU_.fboSize = blitShader_.getUniformLocation("uFboSize");
    blitU_.ditherEnabled = blitShader_.getUniformLocation("uDitherEnabled");
    blitU_.damageFlash = blitShader_.getUniformLocation("uDamageFlash");
    blitU_.parryFlash = blitShader_.getUniformLocation("uParryFlash");
}

bool Renderer::createOrResizeFbo(int width, int height) {
    destroyFbo();

    glGenFramebuffers(1, &fbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);

    glGenTextures(1, &fboColorTex_);
    glBindTexture(GL_TEXTURE_2D, fboColorTex_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, fboColorTex_, 0);

    glGenRenderbuffers(1, &fboDepthRbo_);
    glBindRenderbuffer(GL_RENDERBUFFER, fboDepthRbo_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                              GL_RENDERBUFFER, fboDepthRbo_);

    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    if (status != GL_FRAMEBUFFER_COMPLETE) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "Offscreen FBO incomplete (status=0x%x, %dx%d)",
                            status, width, height);
        destroyFbo();
        return false;
    }

    fboWidth_ = width;
    fboHeight_ = height;
    return true;
}

void Renderer::destroyFbo() {
    if (fboDepthRbo_ != 0) {
        glDeleteRenderbuffers(1, &fboDepthRbo_);
        fboDepthRbo_ = 0;
    }
    if (fboColorTex_ != 0) {
        glDeleteTextures(1, &fboColorTex_);
        fboColorTex_ = 0;
    }
    if (fbo_ != 0) {
        glDeleteFramebuffers(1, &fbo_);
        fbo_ = 0;
    }
}

void Renderer::onSurfaceChanged(int screenWidth, int screenHeight) {
    screenWidth_ = std::max(1, screenWidth);
    screenHeight_ = std::max(1, screenHeight);
    updateBlitViewport();
}

void Renderer::updateBlitViewport() {
    const float targetAspect = getRenderAspect();
    const float screenAspect = static_cast<float>(screenWidth_) / static_cast<float>(screenHeight_);

    if (std::fabs(screenAspect - targetAspect) < 0.03f) {
        blitX_ = 0;
        blitY_ = 0;
        blitW_ = screenWidth_;
        blitH_ = screenHeight_;
    } else if (screenAspect > targetAspect) {
        blitH_ = screenHeight_;
        blitW_ = std::max(1, static_cast<int>(std::round(static_cast<float>(screenHeight_) * targetAspect)));
        blitX_ = (screenWidth_ - blitW_) / 2;
        blitY_ = 0;
    } else {
        blitW_ = screenWidth_;
        blitH_ = std::max(1, static_cast<int>(std::round(static_cast<float>(screenWidth_) / targetAspect)));
        blitX_ = 0;
        blitY_ = (screenHeight_ - blitH_) / 2;
    }
}

void Renderer::setPsxPreset(int presetIndex) {
    const int maxIdx = static_cast<int>(kPsxPresets.size()) - 1;
    const int clamped = std::max(0, std::min(presetIndex, maxIdx));
    if (clamped == presetIndex_ && fbo_ != 0) {
        return;
    }

    presetIndex_ = clamped;
    const PsxPreset& preset = kPsxPresets[static_cast<size_t>(presetIndex_)];
    snapGridW_ = preset.snapGridW;
    snapGridH_ = preset.snapGridH;

    if (initialized_) {
        createOrResizeFbo(preset.width, preset.height);
        updateBlitViewport();
    } else {
        fboWidth_ = preset.width;
        fboHeight_ = preset.height;
    }
}

void Renderer::setPsxOptions(bool vertexSnapEnabled,
                             bool ditherEnabled,
                             float affineStrength) {
    vertexSnapEnabled_ = vertexSnapEnabled;
    ditherEnabled_ = ditherEnabled;
    affineStrength_ = clampf(affineStrength, 0.0f, 1.0f);
}

void Renderer::beginFrame(const RenderFrameParams& params) {
    if (!initialized_) return;
    currentParams_ = params;

    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glViewport(0, 0, fboWidth_, fboHeight_);

    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glDisable(GL_BLEND);

    glClearColor(params.fogColor.x, params.fogColor.y, params.fogColor.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // 1. Animated Swirling Emerald Storm Sky Dome Pass
    glDepthMask(GL_FALSE);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    cullingEnabled_ = true;

    skyShader_.use();
    skyShader_.setMat4(skyU_.view, params.view);
    skyShader_.setMat4(skyU_.proj, params.proj);
    skyShader_.setFloat(skyU_.time, params.timeSec);
    skyShader_.setFloat(skyU_.valeSkyBlend, params.valeSkyBlend);
    skyShader_.setVec3(skyU_.fogColor, params.fogColor);
    skyShader_.setVec3(skyU_.fogHorizonColor, params.fogHorizonColor);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, getTexture(TextureId::SkyEmerald));
    skyShader_.setInt(skyU_.skyTex, 0);
    skyDome_.draw();

    glDepthMask(GL_TRUE);

    // 2. Bind PSX World Shader & Per-Frame Uniforms
    worldShader_.use();
    worldShader_.setMat4(worldU_.view, params.view);
    worldShader_.setMat4(worldU_.proj, params.proj);
    worldShader_.setFloat(worldU_.vertexSnap, vertexSnapEnabled_ ? 1.0f : 0.0f);
    worldShader_.setVec2(worldU_.snapGrid,
                         {static_cast<float>(snapGridW_), static_cast<float>(snapGridH_)});
    worldShader_.setVec3(worldU_.lightDir, params.lightDir.normalized());
    worldShader_.setVec3(worldU_.lightColor, params.lightColor);
    worldShader_.setVec3(worldU_.ambientColor, params.ambientColor);
    worldShader_.setInt(worldU_.diffuseTex, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, getTexture(TextureId::TerrainAsh));
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, getTexture(TextureId::RoadCobble));
    worldShader_.setInt(worldU_.ashTex, 1);
    worldShader_.setInt(worldU_.pathTex, 2);
    glActiveTexture(GL_TEXTURE0);
    worldShader_.setFloat(worldU_.affineStrength, affineStrength_);
    worldShader_.setVec3(worldU_.cameraPos, params.cameraPos);
    worldShader_.setVec3(worldU_.lightAt,params.lightAt);
    worldShader_.setVec3(worldU_.fogColor, params.fogColor);
    worldShader_.setVec3(worldU_.fogHorizonColor, params.fogHorizonColor);
    worldShader_.setFloat(worldU_.fogStart, params.fogStart);
    worldShader_.setFloat(worldU_.worldTime, params.timeSec);
    worldShader_.setFloat(worldU_.fogDensity, params.fogDensity);
    worldShader_.setFloat(worldU_.fogHeightBase, params.fogHeightBase);
    worldShader_.setFloat(worldU_.fogHeightFalloff, params.fogHeightFalloff);
}

bool Renderer::visible(Vec3 center,float radius,float farLimit) const {
    Vec3 p=currentParams_.view.transformPoint(center);
    if(p.z>radius || p.lengthSq() > farLimit*farLimit) return false;
    return std::fabs(p.x)*currentParams_.proj.m[0] < -p.z + 2*radius;
}

void Renderer::drawShadow(Vec3 position, float radius) {
    RenderBatch b;
    b.mesh=&shadow_;
    b.textureId=getTexture(TextureId::VertexColor);
    b.model=Mat4::translation(position+Vec3{0,.048f,0})*Mat4::scale({radius,1,radius*.82f});
    b.tint={0,0,0,-1};
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    drawWorldBatch(b);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void Renderer::drawHalo(Vec3 center, float radius, Vec4 tint, float turn) {
    RenderBatch b;
    b.mesh=&halo_;
    b.doubleSided=true;
    b.textureId=getTexture(TextureId::VertexColor);
    b.model=Mat4::translation(center)*Mat4::rotationY(turn)*Mat4::scale({radius,1,radius});
    b.tint=tint;
    b.emission=1;
    drawWorldBatch(b);
}

void Renderer::drawSparks(Vec3 origin, float age, bool gold) {
    const float life = clampf(1.0f - age / 0.31f, 0.0f, 1.0f);
    for (int i = 0; i < 8; ++i) {
        const float direction = i * kTwoPi / 8.0f + 0.28f;
        const float speed = 1.3f + (i * 5 % 7) * 0.47f;
        const float rise = (i % 4 - 1) * 1.25f;
        const Vec3 offset{std::cos(direction) * age * speed, age * (rise - age * 4.0f),
                          std::sin(direction) * age * speed};
        RenderBatch batch;
        batch.mesh = &sparkMesh_;
        batch.textureId = getTexture(TextureId::VertexColor);
        batch.emission = 1.0f;
        batch.tint = gold ? Vec4{1.0f, 0.57f + 0.40f * life, 0.28f + 0.65f * life, 1.0f}
                          : Vec4{1.0f, 0.32f + 0.51f * life, 0.12f + 0.48f * life, 1.0f};
        const float width = 0.045f * life;
        batch.model = Mat4::translation(origin + offset) * Mat4::rotationY(-direction) *
                      Mat4::rotationZ(1.22f - rise * 0.32f) * Mat4::scale({width, 0.21f * life, width});
        drawWorldBatch(batch);
    }
}

void Renderer::drawWorldBatch(const RenderBatch& batch) {
    if (!initialized_ || !batch.mesh || !batch.mesh->isValid()) return;

    const bool wantCull = !batch.doubleSided;
    if (wantCull != cullingEnabled_) {
        if (wantCull) {
            glEnable(GL_CULL_FACE);
        } else {
            glDisable(GL_CULL_FACE);
        }
        cullingEnabled_ = wantCull;
    }

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, batch.textureId);

    worldShader_.setMat4(worldU_.model, batch.model);
    Vec4 tint = batch.tint;
    if (batch.textureId == getTexture(TextureId::TerrainMoss) || batch.textureId == getTexture(TextureId::TerrainAsh) ||
        batch.textureId == getTexture(TextureId::CastleWall) || batch.textureId == getTexture(TextureId::RoadCobble) ||
        batch.textureId == getTexture(TextureId::DarkWood)) tint.w = std::max(tint.w, 2.0f);
    worldShader_.setVec4(worldU_.tintColor, tint);
    worldShader_.setFloat(worldU_.metallic, batch.metallic);
    worldShader_.setFloat(worldU_.specPower, batch.specPower);
    worldShader_.setFloat(worldU_.fogFactorScale, batch.fogFactor);
    worldShader_.setFloat(worldU_.emission, batch.emission);
    worldShader_.setVec2(worldU_.textureScroll, batch.textureScroll);
    worldShader_.setFloat(worldU_.spriteMode, batch.spriteMode ? 1.0f : 0.0f);
    worldShader_.setVec4(worldU_.spriteUvRect, batch.spriteUvRect);

    batch.mesh->draw();
}

void Renderer::drawSprite(SpriteArchetype type,
                          SpriteAnim anim,
                          float animTimeSec,
                          float animDurationSec,
                          const Vec3& worldPos,
                          float entityYawRad,
                          float width,
                          float height,
                          const Vec4& tint,
                          bool forwardIsPosZ,
                          float emission) {
    if (!initialized_ || !spriteAtlas_.isBuilt()) return;
    const GLuint tex = spriteAtlas_.getTexture(type);
    if (tex == 0) return;

    const SpriteAtlas::FrameSample frame = SpriteAtlas::sampleFrame(
        anim, animTimeSec, animDurationSec, entityYawRad, worldPos, currentParams_.cameraPos, forwardIsPosZ);

    const float dx = currentParams_.cameraPos.x - worldPos.x;
    const float dz = currentParams_.cameraPos.z - worldPos.z;
    const float billYaw = (dx * dx + dz * dz > 1e-6f) ? std::atan2(dx, dz) : 0.0f;

    RenderBatch batch;
    batch.mesh = &spriteAtlas_.getQuadMesh();
    batch.textureId = tex;
    batch.doubleSided = true;
    batch.spriteMode = true;
    batch.emission = emission;
    batch.tint = tint;
    batch.spriteUvRect = frame.flipX
        ? Vec4{frame.uvMax.x, frame.uvMin.y, frame.uvMin.x, frame.uvMax.y}
        : Vec4{frame.uvMin.x, frame.uvMin.y, frame.uvMax.x, frame.uvMax.y};
    batch.model = Mat4::translation(worldPos) * Mat4::rotationY(billYaw) * Mat4::scale({width, height, 1.0f});
    drawWorldBatch(batch);
}

void Renderer::beginFirstPersonPass() {
    if (!initialized_) return;
    glClear(GL_DEPTH_BUFFER_BIT);
}

void Renderer::drawFirstPersonBatch(const RenderBatch& batch) {
    if (!initialized_ || !batch.mesh || !batch.mesh->isValid()) return;

    RenderBatch fpBatch = batch;
    fpBatch.fogFactor = 0.0f;
    drawWorldBatch(fpBatch);
}

void Renderer::endFrameAndBlit() {
    if (!initialized_) return;

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    cullingEnabled_ = false;

    glViewport(0, 0, screenWidth_, screenHeight_);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glViewport(blitX_, blitY_, blitW_, blitH_);

    blitShader_.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, fboColorTex_);
    blitShader_.setInt(blitU_.sceneTex, 0);
    blitShader_.setVec2(blitU_.fboSize,
                        {static_cast<float>(fboWidth_), static_cast<float>(fboHeight_)});
    blitShader_.setFloat(blitU_.ditherEnabled, ditherEnabled_ ? 1.0f : 0.0f);
    blitShader_.setFloat(blitU_.damageFlash, currentParams_.damageFlash);
    blitShader_.setFloat(blitU_.parryFlash, currentParams_.parryFlash);

    fullscreenQuad_.draw();
}

GLuint Renderer::getTexture(TextureId id) const {
    const size_t idx = static_cast<size_t>(id);
    if (idx >= textures_.size()) return 0;
    return textures_[idx].id;
}

float Renderer::getRenderAspect() const {
    // The presentation rectangle and projection use the same aspect on wide phones.
    return clampf(static_cast<float>(screenWidth_) / screenHeight_, 1.32f, 2.5f);
}

}  // namespace psx
