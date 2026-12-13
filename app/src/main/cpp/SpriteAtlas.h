#pragma once

#include <array>
#include <cstdint>

#include "GameTypes.h"
#include "MeshBuilder.h"
#include "TextureLoader.h"

namespace psx {

enum class SpriteArchetype : int {
    Knight = 0,
    Warden,
    Skeleton,
    Archer,
    Witch,
    Wizard,
    Cantor,
    BloodWitch,
    ArchWizard,
    Pilgrim,
    Spirit,
    Count
};

enum class SpriteAnim : int {
    Idle = 0,
    Move,
    Windup,
    Attack,
    Stagger,
    Dead,
    Guard,
    Recover
};

/**
 * Generates and stores curated dark-fantasy 2D pixel-art sprite sheets
 * (80x80 frames packed in 1024x512 GL_NEAREST atlases) with multi-angle views
 * (front, side, back + horizontal mirroring), depth-crease shading, and 1px
 * ink silhouettes.
 */
class SpriteAtlas {
public:
    static constexpr int kCellSize = 80;
    static constexpr int kCols = 12;
    static constexpr int kRows = 6;
    static constexpr int kSheetW = 1024;
    static constexpr int kSheetH = 512;

    SpriteAtlas() = default;
    ~SpriteAtlas();

    SpriteAtlas(const SpriteAtlas&) = delete;
    SpriteAtlas& operator=(const SpriteAtlas&) = delete;

    void build();
    void destroy();

    bool isBuilt() const { return built_; }
    GLuint getTexture(SpriteArchetype type) const;
    const GpuMesh& getQuadMesh() const { return quadMesh_; }

    // Compute (u0, v0, u1, v1) UV rectangle for a specific frame & view angle,
    // plus whether horizontal mirroring is needed.
    struct FrameSample {
        Vec2 uvMin{};
        Vec2 uvMax{};
        bool flipX = false;
    };

    static FrameSample sampleFrame(SpriteAnim anim,
                                   float animTimeSec,
                                   float animDurationSec,
                                   float entityYawRad,
                                   const Vec3& entityPos,
                                   const Vec3& cameraPos,
                                   bool forwardIsPosZ = false);

    // CPU-side sheet generator (exposed for offline verification / preview)
    static void generateSheetPixels(SpriteArchetype type, std::vector<uint8_t>& outRgba);

private:
    std::array<Texture2D, static_cast<size_t>(SpriteArchetype::Count)> sheets_{};
    GpuMesh quadMesh_;
    bool built_ = false;
};

}  // namespace psx
