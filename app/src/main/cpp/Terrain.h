#pragma once

#include "GameTypes.h"
#include "MeshBuilder.h"

namespace psx {

/**
 * Seamless 4-zone Dark Fantasy heightfield terrain:
 *   - Citadel Outer Grounds & Breached Gate (z: -34 .. -48)
 *   - Cursed Village & Ash Graveyard (z: -48 .. -120)
 *   - Witch's Swamp Forest & Mire Clearing (z: -120 .. -198)
 *   - Wizard's Obsidian Causeway & Spire Sanctum (z: -198 .. -272)
 */
class Terrain {
public:
    static constexpr float kMinX = -112.0f;
    static constexpr float kMaxX = 112.0f;
    static constexpr float kMinZ = -310.0f;
    static constexpr float kMaxZ = -41.5f;

    static float sampleHeight(float x, float z);
    static Vec3 sampleNormal(float x, float z);
    static float roadCenterX(float z);
    static float roadMask(float x, float z);  // 1.0 on cobblestone/obsidian road, 0.0 off-road

    static void buildMeshes(MeshData& outAshGround,
                            MeshData& outMossGround,
                            MeshData& outRoad,
                            MeshData& outObsidian);
};

}  // namespace psx
