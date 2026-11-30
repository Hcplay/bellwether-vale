#pragma once

#include <android/asset_manager.h>
#include <vector>

#include "GameTypes.h"
#include "MeshBuilder.h"
#include "PhysicsWorld.h"
#include "Renderer.h"

namespace psx {

struct WorldInteractable {
    enum Type {
        CURSED_SHRINE = 0,
        BONFIRE_REST = 1,
        RELIC_CHEST = 2
    };
    Type type = CURSED_SHRINE;
    Vec3 position = {0.0f, 0.0f, 0.0f};
    float radius = 2.4f;
    bool activated = false;
    int cacheId = 0;
};

/**
 * Builds and renders the 4-zone PSX dark fantasy castle + seamless outer realm:
 *   Zone 0..3: Citadel Rampart Bridge -> Gatehouse -> Grand Staircase -> Courtyard
 *   Zone 4: Cursed Village & Ash Graveyard (with 3 Cursed Shrines & Bonfire)
 *   Zone 5: Witch's Swamp Forest & Mire Clearing
 *   Zone 6: Wizard's Obsidian Causeway & Spire Sanctum
 */
class CastleLevel {
public:
    CastleLevel() = default;
    ~CastleLevel() = default;

    CastleLevel(const CastleLevel&) = delete;
    CastleLevel& operator=(const CastleLevel&) = delete;

    void build(Renderer& renderer, PhysicsWorld& physics, AAssetManager* assetManager = nullptr);
    void destroy();
    void draw(Renderer& renderer, float timeSec = 0.0f) const;
    void resetInteractables();

    std::vector<WorldInteractable>& getInteractables() { return interactables_; }
    const std::vector<WorldInteractable>& getInteractables() const { return interactables_; }

    static constexpr std::array<Vec3, 3> kWildCaches = {{
        {-69.0f, 0.0f, -96.0f}, {70.0f, 0.0f, -163.0f}, {52.0f, 0.0f, -272.0f}
    }};
    int findInteractable(Vec3 player, float yaw, const PhysicsWorld& physics) const;
    static ZoneId classifyZone(const Vec3& pos);

private:
    void buildZone1RampartBridge(MeshData& cobble,
                                 MeshData& wall,
                                 MeshData& archTrim,
                                 MeshData& wood,
                                 MeshData& foliage,
                                 PhysicsWorld& physics);

    void buildZone2Gatehouse(MeshData& cobble,
                             MeshData& wall,
                             MeshData& archTrim,
                             MeshData& wood,
                             PhysicsWorld& physics);

    void buildZone3GrandStaircase(MeshData& wall,
                                  MeshData& archTrim,
                                  MeshData& stair,
                                  PhysicsWorld& physics);

    void buildZone4Courtyard(MeshData& cobble,
                             MeshData& wall,
                             MeshData& archTrim,
                             MeshData& wood,
                             MeshData& foliage,
                             PhysicsWorld& physics);

    void buildDistantSilhouettes(MeshData& silhouettes);

    GpuMesh cobbleMesh_;
    GpuMesh wallMesh_;
    GpuMesh archTrimMesh_;
    GpuMesh stairMesh_;
    GpuMesh woodMesh_;
    GpuMesh foliageMesh_;
    GpuMesh silhouetteMesh_;
    GpuMesh terrainAshMesh_;
    GpuMesh terrainMossMesh_;
    GpuMesh terrainRoadMesh_;
    GpuMesh terrainObsidianMesh_;
    GpuMesh realmPropsMesh_;
    GpuMesh outerStoneMesh_, cloisterWaterMesh_;
    GpuMesh shrineBeaconMesh_;
    GpuMesh bonfireMesh_;
    GpuMesh chestMesh_;

    GLuint cobbleTex_ = 0;
    GLuint wallTex_ = 0;
    GLuint archTrimTex_ = 0;
    GLuint stairTex_ = 0;
    GLuint woodTex_ = 0;
    GLuint foliageTex_ = 0;
    GLuint silhouetteTex_ = 0;
    GLuint terrainAshTex_ = 0;
    GLuint terrainMossTex_ = 0;
    GLuint terrainRoadTex_ = 0;
    GLuint terrainObsidianTex_ = 0;

    std::vector<WorldInteractable> interactables_;
};

}  // namespace psx
