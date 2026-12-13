#include "CastleLevel.h"
#include "MeshAssetLoader.h"
#include "Terrain.h"

#include <cmath>

namespace psx {

namespace {

constexpr uint32_t kColorWhite = packRgba8(255, 255, 255, 255);
constexpr uint32_t kColorShadowSlit = packRgba8(36, 40, 34, 255);
constexpr uint32_t kColorUnderArch = packRgba8(190, 195, 185, 255);
constexpr uint32_t kColorDistantTower = packRgba8(185, 210, 185, 255);

void addArrowSlitRow(MeshData& wallMesh,
                     float faceX,
                     float inwardDirX,
                     float yBottom,
                     float yTop,
                     float zStart,
                     float zEnd,
                     float spacing) {
    const float slitWidthZ = 0.22f;
    const float depthX = 0.14f;
    const float x0 = (inwardDirX > 0.0f) ? (faceX - 0.04f) : (faceX - depthX);
    const float x1 = (inwardDirX > 0.0f) ? (faceX + depthX) : (faceX + 0.04f);

    for (float z = zStart; z <= zEnd; z += spacing) {
        MeshBuilder::addBoxBounds(wallMesh,
                                  {x0, yBottom, z - slitWidthZ * 0.5f},
                                  {x1, yTop, z + slitWidthZ * 0.5f},
                                  1.5f, kColorShadowSlit);
    }
}

void addCrenellationsAlongZ(MeshData& wallMesh,
                            float xMin,
                            float xMax,
                            float yBase,
                            float merlonHeight,
                            float merlonLenZ,
                            float gapZ,
                            float zStart,
                            float zEnd) {
    const float stride = merlonLenZ + gapZ;
    for (float z = zStart; z + merlonLenZ <= zEnd + 0.01f; z += stride) {
        MeshBuilder::addBoxBounds(wallMesh,
                                  {xMin, yBase, z},
                                  {xMax, yBase + merlonHeight, z + merlonLenZ},
                                  2.0f, kColorWhite);
    }
}

void addCrenellationsAlongX(MeshData& wallMesh,
                            float zMin,
                            float zMax,
                            float yBase,
                            float merlonHeight,
                            float merlonLenX,
                            float gapX,
                            float xStart,
                            float xEnd) {
    const float stride = merlonLenX + gapX;
    for (float x = xStart; x + merlonLenX <= xEnd + 0.01f; x += stride) {
        MeshBuilder::addBoxBounds(wallMesh,
                                  {x, yBase, zMin},
                                  {x + merlonLenX, yBase + merlonHeight, zMax},
                                  2.0f, kColorWhite);
    }
}

}  // namespace

void CastleLevel::build(Renderer& renderer, PhysicsWorld& physics, AAssetManager* assetManager) {
    destroy();
    physics.clear();
    interactables_.clear();

    cobbleTex_ = renderer.getTexture(TextureId::CobbleFloor);
    wallTex_ = renderer.getTexture(TextureId::CastleWall);
    archTrimTex_ = renderer.getTexture(TextureId::ArchStone);
    stairTex_ = renderer.getTexture(TextureId::StairStone);
    woodTex_ = renderer.getTexture(TextureId::DarkWood);
    foliageTex_ = renderer.getTexture(TextureId::FoliageLeaves);
    silhouetteTex_ = renderer.getTexture(TextureId::TowerSilhouette);
    terrainAshTex_ = renderer.getTexture(TextureId::TerrainAsh);
    terrainMossTex_ = renderer.getTexture(TextureId::TerrainMoss);
    terrainRoadTex_ = renderer.getTexture(TextureId::RoadCobble);
    terrainObsidianTex_ = renderer.getTexture(TextureId::ObsidianStone);

    MeshData cobble;
    MeshData wall;
    MeshData archTrim;
    MeshData stair;
    MeshData wood;
    MeshData foliage;
    MeshData silhouettes;

    buildZone1RampartBridge(cobble, wall, archTrim, wood, foliage, physics);
    buildZone2Gatehouse(cobble, wall, archTrim, wood, physics);
    buildZone3GrandStaircase(wall, archTrim, stair, physics);
    buildZone4Courtyard(cobble, wall, archTrim, wood, foliage, physics);
    buildDistantSilhouettes(silhouettes);

    cobbleMesh_ = cobble.uploadToGpu();
    wallMesh_ = wall.uploadToGpu();
    archTrimMesh_ = archTrim.uploadToGpu();
    stairMesh_ = stair.uploadToGpu();
    woodMesh_ = wood.uploadToGpu();
    foliageMesh_ = foliage.uploadToGpu();
    silhouetteMesh_ = silhouettes.uploadToGpu();

    // Build seamless 4-zone open-world Terrain
    MeshData tAsh, tMoss, tRoad, tObsidian;
    Terrain::buildMeshes(tAsh, tMoss, tRoad, tObsidian);
    terrainAshMesh_ = tAsh.uploadToGpu();
    terrainMossMesh_ = tMoss.uploadToGpu();
    terrainRoadMesh_ = tRoad.uploadToGpu();
    terrainObsidianMesh_ = tObsidian.uploadToGpu();

    // Load and place downloaded CC0 3D props & interactive shrines/bonfires/chests
    MeshData props;
    auto loadMsh = [&](const char* path) -> LoadedMeshAsset {
        return assetManager ? MeshAssetLoader::loadFromAssets(assetManager, path) : LoadedMeshAsset{};
    };

    const LoadedMeshAsset deadTree1 = loadMsh("meshes/dead_tree_1.msh");
    const LoadedMeshAsset deadTree2 = loadMsh("meshes/dead_tree_2.msh");
    const LoadedMeshAsset swampTree = loadMsh("meshes/swamp_tree.msh");
    const LoadedMeshAsset boulder = loadMsh("meshes/boulder.msh");
    const LoadedMeshAsset cottage = loadMsh("meshes/cottage_ruin.msh");
    const LoadedMeshAsset bonfire = loadMsh("meshes/bonfire.msh");
    const LoadedMeshAsset cauldron = loadMsh("meshes/cauldron.msh");
    const LoadedMeshAsset colBroken = loadMsh("meshes/column_broken.msh");
    const LoadedMeshAsset chest = loadMsh("meshes/relic_chest.msh");
    const LoadedMeshAsset crypt = loadMsh("meshes/grave_crypt.msh");
    const LoadedMeshAsset shrine = loadMsh("meshes/shrine_altar.msh");
    const LoadedMeshAsset fence = loadMsh("meshes/iron_fence.msh");
    const LoadedMeshAsset gravestone = loadMsh("meshes/gravestone.msh");

    auto placeProp = [&](const LoadedMeshAsset& asset, float x, float z, float yaw, float scale,
                         float colliderRadius, float colliderH, uint32_t tint = 0xFFFFFFFFu) {
        if (!asset.valid) return;
        const float y = Terrain::sampleHeight(x, z) - 0.08f;
        const Mat4 xform = Mat4::translation({x, y, z}) * Mat4::rotationY(yaw) * Mat4::scale({scale, scale, scale});
        props.append(asset.mesh, xform, tint);
        if (colliderRadius > 0.05f) {
            Aabb bounds{asset.boundsMin, asset.boundsMax};
            if (&asset == &deadTree1 || &asset == &deadTree2 || &asset == &swampTree) {
                const float trunk = colliderRadius / scale;
                bounds = {{-trunk, bounds.min.y, -trunk},
                          {trunk, std::min(bounds.max.y, colliderH / scale), trunk}};
            } else if (&asset == &colBroken) {
                // The chipped upright is solid. The far ends of the fallen rubble are walkable.
                bounds.min.z = std::max(bounds.min.z, -1.25f);
                bounds.max.z = std::min(bounds.max.z, 1.25f);
            }
            physics.addPropCollider(bounds, xform);
        }
    };

    // Zone 4: Cursed Village & Ash Graveyard (z: -45 .. -118)
    placeProp(crypt, -24.0f, -60.0f, 0.4f, 1.35f, 2.2f, 4.5f);
    placeProp(crypt, 24.0f, -94.0f, -0.5f, 1.35f, 2.2f, 4.5f);
    // Leave a clear approach around the chest and the nearby moonlit relic.
    placeProp(cottage, -34.0f, -84.0f, 0.8f, 1.15f, 2.8f, 4.8f);
    placeProp(cottage, 26.0f, -64.0f, -0.9f, 1.15f, 2.8f, 4.8f);

    // Gravestones & Iron Fences lining the graveyard
    for (int i = 0; i < 14; ++i) {
        const float gz = -52.0f - static_cast<float>(i) * 4.5f;
        const float side = (i % 2 == 0) ? -1.0f : 1.0f;
        const float gx = Terrain::roadCenterX(gz) + side * (6.2f + static_cast<float>(i % 3) * 3.8f);
        placeProp(gravestone, gx, gz, side * 0.25f, 1.15f, 0.45f, 1.6f);
        if (i % 3 == 0) {
            placeProp(fence, Terrain::roadCenterX(gz) + side * 4.6f, gz, 1.57f, 1.25f, 0.35f, 1.5f);
        }
    }

    // Gnarled Dead Trees & Boulders in Graveyard + Swamp
    for (int i = 0; i < 24; ++i) {
        const float tz = -48.0f - static_cast<float>(i) * 6.0f;
        const float side = (i % 2 == 0) ? -1.0f : 1.0f;
        const float offset = 11.0f + static_cast<float>((i * 7) % 18);
        const float tx = Terrain::roadCenterX(tz) + side * offset;
        const float sc = 0.95f + 0.35f * static_cast<float>(i % 3);
        if (tz < -120.0f) {
            placeProp((i % 2 == 0) ? swampTree : deadTree2, tx, tz, static_cast<float>(i) * 0.9f, sc, 0.65f, 4.5f);
        } else {
            placeProp((i % 2 == 0) ? deadTree1 : deadTree2, tx, tz, static_cast<float>(i) * 0.7f, sc, 0.65f, 4.5f);
        }
        if (i % 2 == 1) {
            placeProp(boulder, tx - side * 3.2f, tz + 1.8f, static_cast<float>(i) * 1.1f, 1.1f, 0.95f, 1.8f);
        }
    }

    // Zone 5: Witch's Swamp Forest props & cauldrons
    placeProp(cauldron, -5.5f, -168.0f, 0.2f, 1.3f, 0.75f, 1.2f);
    placeProp(cauldron, 6.2f, -175.0f, -0.4f, 1.2f, 0.75f, 1.2f);
    placeProp(cottage, -16.0f, -172.0f, 1.1f, 1.1f, 2.8f, 4.5f);

    // Zone 6: Wizard's Obsidian Spire broken columns framing the causeway & sanctum
    for (int i = 0; i < 6; ++i) {
        const float cz = -205.0f - static_cast<float>(i) * 9.5f;
        const float span = (cz < -224.0f) ? 16.0f : 10.5f;
        placeProp(colBroken, -span, cz, 0.3f * i, 1.35f, 0.85f, 3.8f, packRgba8(170, 150, 210));
        placeProp(colBroken, span, cz, -0.3f * i, 1.35f, 0.85f, 3.8f, packRgba8(170, 150, 210));
    }

    MeshData outerStone, cloisterWater;
    auto stone = [&](Vec3 min, Vec3 max, uint32_t tone) {
        MeshBuilder::addBoxBounds(outerStone, min, max, 1.7f, tone);
        physics.addWallBox(min, max);
    };
    const uint32_t gray = packRgba8(170, 172, 178);
    const uint32_t moss = packRgba8(147, 174, 156);
    const uint32_t violet = packRgba8(175, 156, 188);
    auto wing = [&](Vec3 cache, float halfSpan, float towerHeight, uint32_t tone) {
        const float x = cache.x;
        const float z = cache.z;
        const float y = Terrain::sampleHeight(x, z);
        stone({x - halfSpan, y - 0.8f, z - 6.5f}, {x - halfSpan + 3.0f, y + towerHeight, z - 2.0f}, tone);
        stone({x + halfSpan - 3.0f, y - 0.8f, z - 6.5f}, {x + halfSpan, y + towerHeight * 0.74f, z - 2.0f}, tone);
        stone({x - halfSpan, y - 0.7f, z - 9.0f}, {x + halfSpan, y + 3.25f, z - 8.25f}, tone);
        MeshBuilder::addSteppedArchway(outerStone, {x, y - 0.3f, z + 1.4f}, 5.4f, 2.8f, 2.7f,
                                      1.4f, 12.6f, 6.2f, 9, 1.8f, tone);
        physics.addWallBox({x - 6.3f, y - 0.3f, z + 0.7f}, {x - 2.7f, y + 6.0f, z + 2.1f});
        physics.addWallBox({x + 2.7f, y - 0.3f, z + 0.7f}, {x + 6.3f, y + 6.0f, z + 2.1f});
        physics.addWallBox({x - 2.7f, y + 4.65f, z + 0.7f}, {x + 2.7f, y + 6.0f, z + 2.1f});
    };
    wing(kWildCaches[0], 10.5f, 10.4f, gray);
    wing(kWildCaches[1], 10.0f, 9.2f, moss);
    wing(kWildCaches[2], 8.2f, 12.7f, violet);
    for (int i = 0; i < 7; ++i) {
        const float d = static_cast<float>(i);
        const float row = static_cast<float>(i / 2);
        const float side = i % 2 == 0 ? -1.0f : 1.0f;
        placeProp(gravestone, -69.0f + side * (4.2f + row * 0.55f), -88.5f - row * 2.5f,
                  d * 0.2f, 1.15f, 0.45f, 1.5f, gray);
        placeProp(colBroken, 70.0f + side * (5.2f + row * 0.6f), -152.0f - row * 2.8f,
                  d * 0.33f, 1.05f, 0.48f, 2.8f, moss);
        placeProp(boulder, 42.0f + d * 3.4f, -278.0f + (i % 3) * 2.0f, d * 0.7f, 1.3f, 0.75f, 1.6f, violet);
    }
    for (float x : {61.0f, 77.0f}) {
        const float surfaceY = Terrain::sampleHeight(x, -163.0f) + 0.26f;
        MeshBuilder::addQuad(cloisterWater, {x - 4, surfaceY, -169}, {x - 4, surfaceY, -151},
                             {x + 4, surfaceY, -151}, {x + 4, surfaceY, -169}, {0, 1, 0},
                             {0, 0}, {0, 2}, {1, 2}, {1, 0}, packRgba8(78, 136, 153));
    }
    for (const Vec3& p : {Vec3{-40, 0, -78}, Vec3{-54, 0, -90}, Vec3{29, 0, -143},
                         Vec3{46, 0, -153}, Vec3{40, 0, -248}, Vec3{49, 0, -263}}) {
        placeProp(colBroken, p.x, p.z, 0.18f, 0.93f, 0.45f, 2.6f, gray);
    }
    outerStoneMesh_ = outerStone.uploadToGpu();
    cloisterWaterMesh_ = cloisterWater.uploadToGpu();

    realmPropsMesh_ = props.uploadToGpu();

    // Interactive World Objects: 3 Cursed Shrines, 2 Shrine Bonfires, 2 Relic Chests
    const Vec3 shrineCoords[3] = {
        {-20.0f, Terrain::sampleHeight(-20.0f, -68.0f), -68.0f},
        { 20.0f, Terrain::sampleHeight( 20.0f, -84.0f), -84.0f},
        {  0.0f, Terrain::sampleHeight(  0.0f, -106.0f), -106.0f}
    };
    for (const Vec3& sc : shrineCoords) {
        interactables_.push_back({WorldInteractable::CURSED_SHRINE, sc, 2.6f, false});
    }
    interactables_.push_back({WorldInteractable::BONFIRE_REST,
        {4.5f, Terrain::sampleHeight(4.5f, -56.0f), -56.0f}, 2.4f, false});
    interactables_.push_back({WorldInteractable::BONFIRE_REST,
        {-5.5f, Terrain::sampleHeight(-5.5f, -138.0f), -138.0f}, 2.4f, false});
    interactables_.push_back({WorldInteractable::RELIC_CHEST,
        {-26.0f, Terrain::sampleHeight(-26.0f, -88.0f), -88.0f}, 2.2f, false});
    interactables_.push_back({WorldInteractable::RELIC_CHEST,
        {18.0f, Terrain::sampleHeight(18.0f, -154.0f), -154.0f}, 2.2f, false});

    for (size_t i = 0; i < kWildCaches.size(); ++i) {
        Vec3 p = kWildCaches[i];
        p.y = Terrain::sampleHeight(p.x, p.z);
        interactables_.push_back({WorldInteractable::RELIC_CHEST, p, 3.25f, false,
                                  static_cast<int>(i) + 1});
    }
    for (const WorldInteractable& object : interactables_) {
        const LoadedMeshAsset& asset = object.type == WorldInteractable::CURSED_SHRINE ? shrine :
                                      object.type == WorldInteractable::BONFIRE_REST ? bonfire : chest;
        Aabb bounds = asset.valid ? Aabb{asset.boundsMin, asset.boundsMax} :
                                    Aabb{{-0.44f, 0, -0.44f}, {0.44f, 0.95f, 0.44f}};
        // The upper part stays visible and targetable from the far side of the base.
        bounds.max.y = std::min(bounds.max.y, 0.86f);
        physics.addPropCollider(bounds, Mat4::translation(object.position));
    }
    if (shrine.valid) {
        shrineBeaconMesh_ = shrine.mesh.uploadToGpu();
    } else {
        MeshData fb;
        MeshBuilder::addBoxBounds(fb, {-0.6f, 0.0f, -0.6f}, {0.6f, 1.4f, 0.6f}, 1.0f);
        shrineBeaconMesh_ = fb.uploadToGpu();
    }
    if (bonfire.valid) {
        bonfireMesh_ = bonfire.mesh.uploadToGpu();
    } else {
        MeshData fb;
        MeshBuilder::addBoxBounds(fb, {-0.5f, 0.0f, -0.5f}, {0.5f, 0.9f, 0.5f}, 1.0f);
        bonfireMesh_ = fb.uploadToGpu();
    }
    if (chest.valid) {
        chestMesh_ = chest.mesh.uploadToGpu();
    } else {
        MeshData fb;
        MeshBuilder::addBoxBounds(fb, {-0.5f, 0.0f, -0.4f}, {0.5f, 0.8f, 0.4f}, 1.0f);
        chestMesh_ = fb.uploadToGpu();
    }
}

void CastleLevel::resetInteractables() {
    for (auto& obj : interactables_) {
        obj.activated = false;
    }
}

void CastleLevel::destroy() {
    cobbleMesh_.destroy();
    wallMesh_.destroy();
    archTrimMesh_.destroy();
    stairMesh_.destroy();
    woodMesh_.destroy();
    foliageMesh_.destroy();
    silhouetteMesh_.destroy();
    terrainAshMesh_.destroy();
    terrainMossMesh_.destroy();
    terrainRoadMesh_.destroy();
    terrainObsidianMesh_.destroy();
    realmPropsMesh_.destroy();
    outerStoneMesh_.destroy();
    cloisterWaterMesh_.destroy();
    shrineBeaconMesh_.destroy();
    bonfireMesh_.destroy();
    chestMesh_.destroy();
}

void CastleLevel::draw(Renderer& renderer, float timeSec) const {
    RenderBatch side;
    side.mesh = &outerStoneMesh_;
    side.textureId = wallTex_;
    renderer.drawWorldBatch(side);
    side.mesh = &cloisterWaterMesh_;
    side.textureId = terrainObsidianTex_;
    side.textureScroll = {0.0f, timeSec * 0.06f};
    side.emission = 0.15f;
    renderer.drawWorldBatch(side);
    if (silhouetteMesh_.isValid()) {
        RenderBatch b;
        b.mesh = &silhouetteMesh_;
        b.textureId = silhouetteTex_;
        b.fogFactor = 0.65f;
        renderer.drawWorldBatch(b);
    }
    if (terrainAshMesh_.isValid()) {
        RenderBatch b;
        b.mesh = &terrainAshMesh_;
        b.textureId = terrainAshTex_;
        renderer.drawWorldBatch(b);
    }
    if (terrainMossMesh_.isValid()) {
        RenderBatch b;
        b.mesh = &terrainMossMesh_;
        b.textureId = terrainMossTex_;
        renderer.drawWorldBatch(b);
    }
    if (terrainRoadMesh_.isValid()) {
        RenderBatch b;
        b.mesh = &terrainRoadMesh_;
        b.textureId = terrainRoadTex_;
        renderer.drawWorldBatch(b);
    }
    if (terrainObsidianMesh_.isValid()) {
        RenderBatch b;
        b.mesh = &terrainObsidianMesh_;
        b.textureId = terrainObsidianTex_;
        b.metallic = 0.25f;
        renderer.drawWorldBatch(b);
    }
    if (realmPropsMesh_.isValid()) {
        RenderBatch b;
        b.mesh = &realmPropsMesh_;
        b.textureId = archTrimTex_;
        renderer.drawWorldBatch(b);
    }
    for (const auto& obj : interactables_) {
        RenderBatch b;
        b.model = Mat4::translation(obj.position);
        b.textureId = archTrimTex_;
        if (obj.type == WorldInteractable::CURSED_SHRINE) {
            b.mesh = &shrineBeaconMesh_;
            b.tint = obj.activated ? Vec4{0.45f, 0.95f, 0.62f, 1.0f} : Vec4{0.95f, 0.28f, 0.35f, 1.0f};
        } else if (obj.type == WorldInteractable::BONFIRE_REST) {
            b.mesh = &bonfireMesh_;
            b.tint = Vec4{1.0f, 0.72f, 0.32f, 1.0f};
        } else {
            b.mesh = &chestMesh_;
            b.tint = obj.activated ? Vec4{0.4f, 0.4f, 0.4f, 1.0f} : Vec4{1.0f, 0.88f, 0.45f, 1.0f};
            b.metallic = 0.4f;
        }
        if (b.mesh && b.mesh->isValid()) {
            renderer.drawWorldBatch(b);
        }
        if (obj.cacheId != 0 && !obj.activated) {
            RenderBatch glint;
            glint.mesh = &renderer.unitQuad();
            glint.textureId = renderer.getTexture(TextureId::VertexColor);
            glint.doubleSided = true;
            glint.emission = 1.0f;
            glint.tint = {0.97f, 0.70f, 0.34f, 1.0f};
            const float bob = 0.10f * std::sin(timeSec * 2.2f);
            glint.model = Mat4::translation(obj.position + Vec3{0, 1.28f + bob, 0}) *
                          Mat4::rotationY(timeSec * 0.95f) * Mat4::rotationZ(kPi * 0.25f) *
                          Mat4::scale({0.085f, 0.085f, 1});
            renderer.drawWorldBatch(glint);
        }
    }
    if (cobbleMesh_.isValid()) {
        RenderBatch b;
        b.mesh = &cobbleMesh_;
        b.textureId = cobbleTex_;
        renderer.drawWorldBatch(b);
    }
    if (wallMesh_.isValid()) {
        RenderBatch b;
        b.mesh = &wallMesh_;
        b.textureId = wallTex_;
        renderer.drawWorldBatch(b);
    }
    if (archTrimMesh_.isValid()) {
        RenderBatch b;
        b.mesh = &archTrimMesh_;
        b.textureId = archTrimTex_;
        renderer.drawWorldBatch(b);
    }
    if (stairMesh_.isValid()) {
        RenderBatch b;
        b.mesh = &stairMesh_;
        b.textureId = stairTex_;
        renderer.drawWorldBatch(b);
    }
    if (woodMesh_.isValid()) {
        RenderBatch b;
        b.mesh = &woodMesh_;
        b.textureId = woodTex_;
        renderer.drawWorldBatch(b);
    }
    if (foliageMesh_.isValid()) {
        RenderBatch b;
        b.mesh = &foliageMesh_;
        b.textureId = foliageTex_;
        b.doubleSided = true;
        renderer.drawWorldBatch(b);
    }
}

int CastleLevel::findInteractable(Vec3 player, float yaw, const PhysicsWorld& physics) const {
    const Vec3 forward{-std::sin(yaw), 0.0f, -std::cos(yaw)};
    float closest = 99.0f;
    int index = -1;
    for (size_t i = 0; i < interactables_.size(); ++i) {
        const auto& object = interactables_[i];
        if (object.activated && object.type != WorldInteractable::BONFIRE_REST) continue;
        Vec3 delta = object.position - player;
        if (std::fabs(delta.y) >= 2.0f) continue;
        delta.y = 0;
        const float distance = delta.length();
        if (distance > std::max(3.0f, object.radius) || distance >= closest ||
            (distance > 0.8f && Vec3::dot(delta, forward) < distance * 0.42f) ||
            !physics.hasLineOfSightXZ(player, object.position, std::max(player.y, object.position.y) + 0.83f)) continue;
        index = static_cast<int>(i);
        closest = distance;
    }
    return index;
}

ZoneId CastleLevel::classifyZone(const Vec3& pos) {
    if (pos.x < -42.0f && pos.z < -75.0f && pos.z > -123.0f) return ZONE_WIDOW_OSSUARY;
    if (pos.x > 43.0f && pos.z < -142.0f && pos.z > -190.0f) return ZONE_FLOODED_CLOISTER;
    if (pos.x > 31.0f && pos.z < -254.0f) return ZONE_CROWN_OVERLOOK;
    if (pos.z > 2.0f) {
        return ZONE_RAMPART_BRIDGE;
    }
    if (pos.z >= -7.5f) {
        return ZONE_GATEHOUSE;
    }
    if (pos.z >= -19.5f && pos.x >= -3.8f && pos.x <= 3.8f && pos.y >= -0.1f) {
        return ZONE_GRAND_STAIRCASE;
    }
    if (pos.z >= -41.5f) {
        return ZONE_COURTYARD;
    }
    if (pos.z >= -120.0f) {
        return ZONE_CURSED_GRAVEYARD;
    }
    if (pos.z >= -198.0f) {
        return ZONE_WITCH_SWAMP;
    }
    return ZONE_OBSIDIAN_SPIRE;
}

void CastleLevel::buildZone1RampartBridge(MeshData& cobble,
                                          MeshData& wall,
                                          MeshData& archTrim,
                                          MeshData& wood,
                                          MeshData& foliage,
                                          PhysicsWorld& physics) {
    // Walkable Cobblestone Bridge Deck (x in [-3.0, +3.0], z in [+2.0, +18.0], y = 6.0)
    MeshBuilder::addBoxBounds(cobble, {-3.0f, 5.2f, 2.0f}, {3.0f, 6.0f, 18.0f}, 2.4f, kColorWhite);
    physics.addFloorBox({-3.2f, 5.0f, 2.0f}, {3.2f, 6.0f, 18.2f});

    // Supporting Stone Piers underneath bridge so lower angles look monumental
    MeshBuilder::addBoxBounds(wall, {-2.9f, 0.0f, 14.5f}, {2.9f, 5.2f, 18.0f}, 2.5f, kColorUnderArch);
    MeshBuilder::addBoxBounds(wall, {-2.9f, 0.0f, 7.8f}, {2.9f, 5.2f, 10.6f}, 2.5f, kColorUnderArch);
    MeshBuilder::addBoxBounds(wall, {-2.9f, 0.0f, 2.0f}, {2.9f, 5.2f, 4.4f}, 2.5f, kColorUnderArch);

    // Left Battlement Parapet (x in [-3.55, -3.0], z in [2.0, 18.0], y in [5.2, 7.05])
    MeshBuilder::addBoxBounds(wall, {-3.55f, 5.2f, 2.0f}, {-3.0f, 7.05f, 18.0f}, 2.0f, kColorWhite);
    physics.addWallBox({-3.65f, 5.2f, 2.0f}, {-3.0f, 8.2f, 18.5f});

    for (float z = 3.2f; z <= 16.8f; z += 2.4f) {
        MeshBuilder::addGabledMerlon(archTrim, {-3.275f, 7.05f, z}, 0.55f, 0.36f, 0.24f, 1.15f, 1.5f);
    }

    // Right Flanking Wall & Buttress Coping (x in [3.0, 3.65], z in [2.0, 18.0])
    MeshBuilder::addBoxBounds(wall, {3.0f, 5.2f, 2.0f}, {3.65f, 7.45f, 18.0f}, 2.0f, kColorWhite);
    physics.addWallBox({3.0f, 5.2f, 2.0f}, {3.8f, 8.6f, 18.5f});

    for (float z = 3.2f; z <= 16.8f; z += 2.4f) {
        MeshBuilder::addGabledMerlon(archTrim, {3.325f, 7.45f, z}, 0.68f, 0.44f, 0.34f, 1.35f, 1.5f);
    }

    // Rear Parapet Spawn Backstop (z in [18.0, 18.65])
    MeshBuilder::addBoxBounds(wall, {-3.55f, 5.2f, 18.0f}, {3.65f, 7.3f, 18.65f}, 2.0f, kColorWhite);
    addCrenellationsAlongX(wall, 18.0f, 18.65f, 7.3f, 0.55f, 1.1f, 0.9f, -3.4f, 3.4f);
    physics.addWallBox({-3.65f, 5.2f, 17.95f}, {3.65f, 8.5f, 18.75f});

    // Tall Rampart Keep Tower on Right (+X) matching frame_01.jpg & frame_02.jpg
    MeshBuilder::addBoxBounds(wall, {3.5f, 0.0f, 4.0f}, {11.5f, 18.5f, 16.0f}, 2.6f, kColorWhite);
    physics.addWallBox({3.4f, 0.0f, 3.8f}, {11.6f, 18.5f, 16.2f});
    addCrenellationsAlongZ(wall, 3.5f, 4.2f, 18.5f, 0.95f, 1.3f, 1.0f, 4.2f, 15.8f);
    addCrenellationsAlongZ(wall, 10.8f, 11.5f, 18.5f, 0.95f, 1.3f, 1.0f, 4.2f, 15.8f);

    // Keep Tower Dark Wood Roof Eaves & Brackets (top-right of frame_01.jpg)
    MeshBuilder::addBoxBounds(wood, {2.75f, 16.1f, 4.1f}, {3.65f, 16.55f, 15.9f}, 1.8f, kColorWhite);
    for (float z = 5.2f; z <= 14.8f; z += 3.2f) {
        MeshBuilder::addSlopedBeam(wood, {3.55f, 15.1f, z}, {2.85f, 16.1f, z}, 0.22f, 0.24f, 1.5f);
    }
    // Recessed vertical window slits on Keep Tower facing bridge
    addArrowSlitRow(wall, 3.5f, 1.0f, 12.6f, 14.7f, 6.4f, 13.6f, 3.6f);
    // Arched dark recess near base of tower (frame_01.jpg right edge)
    MeshBuilder::addBoxBounds(wall, {3.42f, 6.2f, 9.2f}, {3.62f, 8.1f, 10.6f}, 1.5f, kColorShadowSlit);

    // Overhanging Olive-Green Foliage Branches along Left Bridge Parapet (frame_01 & frame_04)
    MeshBuilder::addCrossedFoliageCard(foliage, {-3.75f, 8.6f, 11.2f}, 2.5f, 2.1f, 2);
    MeshBuilder::addCrossedFoliageCard(foliage, {-4.15f, 9.4f, 13.6f}, 2.7f, 2.2f, 2);
    MeshBuilder::addCrossedFoliageCard(foliage, {-3.55f, 8.1f, 7.6f}, 2.2f, 1.9f, 2);
}

void CastleLevel::buildZone2Gatehouse(MeshData& cobble,
                                      MeshData& wall,
                                      MeshData& archTrim,
                                      MeshData& wood,
                                      PhysicsWorld& physics) {
    // Gatehouse Floor & Upper Stair Landing Floor (y = 6.0)
    MeshBuilder::addBoxBounds(cobble, {-8.0f, 5.2f, -3.5f}, {8.0f, 6.0f, 2.0f}, 2.4f, kColorWhite);
    MeshBuilder::addBoxBounds(cobble, {-3.8f, 5.2f, -7.5f}, {3.8f, 6.0f, -3.5f}, 2.4f, kColorWhite);
    physics.addFloorBox({-8.0f, 5.0f, -3.5f}, {8.0f, 6.0f, 2.0f});
    physics.addFloorBox({-3.8f, 5.0f, -7.5f}, {3.8f, 6.0f, -3.5f});

    // Solid Gatehouse Lower Base Masonry (y in [0.0, 5.2])
    MeshBuilder::addBoxBounds(wall, {-8.0f, 0.0f, -3.5f}, {8.0f, 5.2f, 2.0f}, 2.5f, kColorUnderArch);

    // Entrance Archway Facade (z in [+0.6, +2.0], center z = +1.3)
    MeshBuilder::addSteppedArchway(wall,
                                   {0.0f, 6.0f, 1.3f},
                                   3.5f,    // 3.5m clear opening
                                   2.0f,    // jambs up to y = 8.0
                                   1.75f,   // crown at y = 9.75
                                   1.4f,    // depthZ
                                   16.0f,   // wallWidthTotal [-8, +8]
                                   8.5f,    // wallHeightTotal -> top at y = 14.5
                                   8, 2.2f, kColorWhite);
    MeshBuilder::addArchTrimRing(archTrim, {0.0f, 8.0f, 1.3f}, 1.72f, 2.14f, 1.50f, 8, 1.2f);

    // Exit Archway Facade (z in [-3.5, -2.1], center z = -2.8)
    MeshBuilder::addSteppedArchway(wall,
                                   {0.0f, 6.0f, -2.8f},
                                   3.5f,
                                   2.0f,
                                   1.75f,
                                   1.4f,
                                   16.0f,
                                   8.5f,
                                   8, 2.2f, kColorWhite);
    MeshBuilder::addArchTrimRing(archTrim, {0.0f, 8.0f, -2.8f}, 1.72f, 2.14f, 1.50f, 8, 1.2f);

    // Interior Gatehouse Chamber Side Walls (z in [-2.1, +0.6], x in [-8, -3.2] & [+3.2, +8])
    MeshBuilder::addBoxBounds(wall, {-8.0f, 6.0f, -2.1f}, {-3.2f, 14.5f, 0.6f}, 2.2f, kColorWhite);
    MeshBuilder::addBoxBounds(wall, {3.2f, 6.0f, -2.1f}, {8.0f, 14.5f, 0.6f}, 2.2f, kColorWhite);

    // Gatehouse Ceiling / Roof Mass above rafters (y in [10.8, 14.5])
    MeshBuilder::addBoxBounds(wall, {-3.2f, 10.8f, -2.1f}, {3.2f, 14.5f, 0.6f}, 2.2f, kColorWhite);
    addCrenellationsAlongX(wall, 1.3f, 2.0f, 14.5f, 0.9f, 1.3f, 0.9f, -7.8f, 7.8f);
    addCrenellationsAlongX(wall, -3.5f, -2.8f, 14.5f, 0.9f, 1.3f, 0.9f, -7.8f, 7.8f);

    // Dark Timber Ceiling Beams inside Gatehouse Passage (matches frame_06.jpg)
    for (float z = -1.65f; z <= 0.2f; z += 0.90f) {
        MeshBuilder::addBoxBounds(wood, {-3.25f, 10.15f, z - 0.16f}, {3.25f, 10.65f, z + 0.16f}, 1.5f);
    }
    MeshBuilder::addBoxBounds(wood, {-1.45f, 10.40f, -2.1f}, {-1.15f, 10.80f, 0.6f}, 1.5f);
    MeshBuilder::addBoxBounds(wood, {1.15f, 10.40f, -2.1f}, {1.45f, 10.80f, 0.6f}, 1.5f);

    // Gatehouse Physics Colliders (clear 3.5m x 3.55m central passage!)
    physics.addWallBox({-8.2f, 0.0f, -3.55f}, {-1.75f, 14.5f, 2.05f});
    physics.addWallBox({1.75f, 0.0f, -3.55f}, {8.2f, 14.5f, 2.05f});
    physics.addWallBox({-1.75f, 9.55f, -3.55f}, {1.75f, 14.5f, 2.05f});

    // Upper Stair Landing Parapets (x = ±3.2..±4.0, flush with stair stringers!)
    MeshBuilder::addBoxBounds(wall, {-4.0f, 6.0f, -7.5f}, {-3.2f, 7.25f, -3.5f}, 2.0f, kColorWhite);
    MeshBuilder::addBoxBounds(wall, {3.2f, 6.0f, -7.5f}, {4.0f, 7.25f, -3.5f}, 2.0f, kColorWhite);
    physics.addWallBox({-4.0f, 0.0f, -7.5f}, {-3.2f, 7.8f, -3.5f});
    physics.addWallBox({3.2f, 0.0f, -7.5f}, {4.0f, 7.8f, -3.5f});
}

void CastleLevel::buildZone3GrandStaircase(MeshData& wall,
                                           MeshData& archTrim,
                                           MeshData& stair,
                                           PhysicsWorld& physics) {
    // 20 discrete stone steps descending y = 6.0 -> 0.0 across z = [-7.5, -19.5]
    MeshBuilder::addStaircase(stair,
                              {0.0f, 0.0f, -19.5f},
                              6.4f,   // x in [-3.2, +3.2]
                              20,
                              0.60f,  // stepRun -> 12.0m
                              0.30f,  // stepRise -> 6.0m
                              true,   // ascend toward +Z
                              2.0f,
                              kColorWhite);

    // Solid Masonry Understructure beneath staircase
    MeshBuilder::addBoxBounds(wall, {-3.4f, 0.0f, -9.5f}, {3.4f, 4.6f, -7.5f}, 2.4f, kColorUnderArch);
    MeshBuilder::addBoxBounds(wall, {-3.4f, 0.0f, -13.5f}, {3.4f, 2.8f, -9.5f}, 2.4f, kColorUnderArch);
    MeshBuilder::addBoxBounds(wall, {-3.4f, 0.0f, -17.5f}, {3.4f, 0.9f, -13.5f}, 2.4f, kColorUnderArch);

    // Sloped Stone Stringer Balustrades (matches frame_11.jpg & frame_13.jpg)
    MeshBuilder::addSlopedBeam(archTrim, {-3.5f, 0.0f, -19.5f}, {-3.5f, 6.0f, -7.5f}, 0.60f, 0.85f, 1.8f);
    MeshBuilder::addSlopedBeam(archTrim, {3.5f, 0.0f, -19.5f}, {3.5f, 6.0f, -7.5f}, 0.60f, 0.85f, 1.8f);

    // Solid side cheeks beneath stringers down to courtyard floor
    MeshBuilder::addBoxBounds(wall, {-3.8f, 0.0f, -13.5f}, {-3.2f, 3.0f, -7.5f}, 2.0f, kColorWhite);
    MeshBuilder::addBoxBounds(wall, {3.2f, 0.0f, -13.5f}, {3.8f, 3.0f, -7.5f}, 2.0f, kColorWhite);

    // Analytical continuous ramp collider for butter-smooth 60fps stair traversal
    RampCollider stairRamp;
    stairRamp.minX = -3.2f;
    stairRamp.maxX = 3.2f;
    stairRamp.minZ = -19.5f;
    stairRamp.maxZ = -7.5f;
    stairRamp.yAtMinZ = 0.0f;
    stairRamp.yAtMaxZ = 6.0f;
    physics.addRamp(stairRamp);

    // Staircase side stringer wall colliders (prevents stepping off sides or clipping under stairs)
    physics.addWallBox({-3.85f, 0.0f, -19.5f}, {-3.2f, 7.2f, -7.45f});
    physics.addWallBox({3.2f, 0.0f, -19.5f}, {3.85f, 7.2f, -7.45f});
}

void CastleLevel::buildZone4Courtyard(MeshData& cobble,
                                      MeshData& wall,
                                      MeshData& archTrim,
                                      MeshData& wood,
                                      MeshData& foliage,
                                      PhysicsWorld& physics) {
    // 26m x 22m Flagstone Courtyard Arena + side courtyard aisles flanking staircase
    MeshBuilder::addBoxBounds(cobble, {-13.0f, -0.6f, -41.5f}, {13.0f, 0.0f, -19.5f}, 2.5f, kColorWhite);
    MeshBuilder::addBoxBounds(cobble, {-13.0f, -0.6f, -19.5f}, {-3.8f, 0.0f, -7.5f}, 2.5f, kColorWhite);
    MeshBuilder::addBoxBounds(cobble, {3.8f, -0.6f, -19.5f}, {13.0f, 0.0f, -7.5f}, 2.5f, kColorWhite);
    physics.addFloorBox({-13.2f, -0.8f, -41.6f}, {13.2f, 0.0f, -19.4f});
    physics.addFloorBox({-13.2f, -0.8f, -19.5f}, {-3.8f, 0.0f, -7.5f});
    physics.addFloorBox({3.8f, -0.8f, -19.5f}, {13.2f, 0.0f, -7.5f});

    // West Curtain Wall (x in [-14.2, -13.0], z in [-42.5, +2.0], y in [0.0, 13.0])
    MeshBuilder::addBoxBounds(wall, {-14.2f, 0.0f, -42.5f}, {-13.0f, 13.0f, 2.0f}, 2.6f, kColorWhite);
    addCrenellationsAlongZ(wall, -14.2f, -13.0f, 13.0f, 1.1f, 1.5f, 1.1f, -41.8f, 1.2f);
    addArrowSlitRow(wall, -13.0f, 1.0f, 9.8f, 11.4f, -39.5f, -5.0f, 2.3f);
    physics.addWallBox({-14.4f, 0.0f, -42.6f}, {-13.0f, 14.5f, 2.0f});

    // East Curtain Wall (x in [+13.0, +14.2], z in [-42.5, -3.5], y in [0.0, 13.0])
    MeshBuilder::addBoxBounds(wall, {13.0f, 0.0f, -42.5f}, {14.2f, 13.0f, -3.5f}, 2.6f, kColorWhite);
    addCrenellationsAlongZ(wall, 13.0f, 14.2f, 13.0f, 1.1f, 1.5f, 1.1f, -41.8f, -4.2f);
    addArrowSlitRow(wall, 13.0f, -1.0f, 9.8f, 11.4f, -39.5f, -6.0f, 2.3f);
    physics.addWallBox({13.0f, 0.0f, -42.6f}, {14.4f, 14.5f, -3.4f});

    // South Retaining Wall flanking Upper Stair Landing (z in [-8.0, -7.2])
    MeshBuilder::addBoxBounds(wall, {-13.0f, 0.0f, -8.0f}, {-3.8f, 7.2f, -7.2f}, 2.5f, kColorWhite);
    MeshBuilder::addBoxBounds(wall, {3.8f, 0.0f, -8.0f}, {13.0f, 7.2f, -7.2f}, 2.5f, kColorWhite);
    physics.addWallBox({-13.0f, 0.0f, -8.0f}, {-3.8f, 7.4f, -7.0f});
    physics.addWallBox({3.8f, 0.0f, -8.0f}, {13.0f, 7.4f, -7.0f});

    // Breached North Courtyard Gatehouse Archway (clear 4.2m passage out to Cursed Graveyard)
    MeshBuilder::addSteppedArchway(wall,
                                   {0.0f, 0.0f, -42.1f},
                                   4.2f,
                                   2.4f,
                                   2.1f,
                                   1.2f,
                                   28.4f,
                                   13.2f,
                                   8, 2.5f, kColorWhite);
    MeshBuilder::addArchTrimRing(archTrim, {0.0f, 2.4f, -42.1f}, 2.06f, 2.55f, 1.32f, 8, 1.3f);
    addCrenellationsAlongX(wall, -42.7f, -41.5f, 13.2f, 1.1f, 1.6f, 1.1f, -13.6f, 13.6f);
    // Cobble threshold through the open gate
    MeshBuilder::addBoxBounds(cobble, {-2.4f, -0.6f, -42.8f}, {2.4f, 0.0f, -41.4f}, 2.5f, kColorWhite);

    physics.addWallBox({-14.2f, 0.0f, -42.8f}, {-2.1f, 14.5f, -41.5f});
    physics.addWallBox({2.1f, 0.0f, -42.8f}, {14.2f, 14.5f, -41.5f});
    physics.addWallBox({-2.1f, 4.4f, -42.8f}, {2.1f, 14.5f, -41.5f});

    // West Wooden Scaffolding Tower (matches frame_13.jpg & frame_14.jpg)
    const float scafX[2] = {-12.5f, -8.7f};
    const float scafZ[4] = {-27.0f, -23.7f, -20.4f, -17.1f};
    const float scafY[4] = {0.0f, 3.1f, 6.2f, 9.3f};

    // Vertical timber posts
    for (float x : scafX) {
        for (float z : scafZ) {
            MeshBuilder::addBoxBounds(wood, {x - 0.12f, 0.0f, z - 0.12f}, {x + 0.12f, 9.8f, z + 0.12f}, 1.5f);
        }
    }
    // Horizontal ledgers & planked tiers
    for (int t = 1; t < 4; ++t) {
        const float y = scafY[t];
        // Longitudinal rails
        for (float x : scafX) {
            MeshBuilder::addBoxBounds(wood, {x - 0.09f, y - 0.18f, -27.1f}, {x + 0.09f, y, -17.0f}, 1.5f);
        }
        // Cross-ledgers
        for (float z : scafZ) {
            MeshBuilder::addBoxBounds(wood, {-12.6f, y - 0.18f, z - 0.09f}, {-8.6f, y, z + 0.09f}, 1.5f);
        }
        // Plank deck
        if (t < 3) {
            MeshBuilder::addBoxBounds(wood, {-12.4f, y, -26.9f}, {-8.8f, y + 0.12f, -17.2f}, 1.8f);
        }
    }
    // Diagonal X-braces along courtyard-facing front (x = -8.7)
    for (int bay = 0; bay < 3; ++bay) {
        const float zA = scafZ[bay];
        const float zB = scafZ[bay + 1];
        for (int tier = 0; tier < 3; ++tier) {
            const float yA = scafY[tier];
            const float yB = scafY[tier + 1];
            MeshBuilder::addSlopedBeam(wood, {-8.7f, yA, zA}, {-8.7f, yB, zB}, 0.12f, 0.14f, 1.5f);
            MeshBuilder::addSlopedBeam(wood, {-8.7f, yB, zA}, {-8.7f, yA, zB}, 0.12f, 0.14f, 1.5f);
        }
    }
    physics.addWallBox({-12.7f, 0.0f, -27.2f}, {-8.5f, 9.8f, -16.9f});

    // Subtle courtyard foliage clinging near West Wall
    MeshBuilder::addCrossedFoliageCard(foliage, {-12.7f, 9.8f, -31.5f}, 2.4f, 2.2f, 2);
}

void CastleLevel::buildDistantSilhouettes(MeshData& silhouettes) {
    // Frame the distant Obsidian Spire horizon (z ~ -295 .. -325)
    MeshBuilder::addBoxBounds(silhouettes, {-38.0f, -6.0f, -308.0f}, {-24.0f, 34.0f, -294.0f}, 6.0f, kColorDistantTower);
    MeshBuilder::addBoxBounds(silhouettes, {-39.0f, 34.0f, -309.0f}, {-23.0f, 37.5f, -293.0f}, 6.0f, kColorDistantTower);

    MeshData spire;
    std::vector<Vec2> spireProfile = {
        {6.2f, 0.0f},
        {5.6f, 36.0f},
        {6.8f, 38.0f},
        {7.0f, 40.0f},
        {4.6f, 45.0f},
        {2.4f, 50.5f},
        {0.90f, 56.0f},
        {0.20f, 62.0f},
        {0.02f, 66.0f}
    };
    MeshBuilder::addLatheProfile(spire, spireProfile, 8, {0.0f, 0.0f}, {2.0f, 8.0f}, kColorDistantTower);
    silhouettes.append(spire, Mat4::translation({0.0f, -4.0f, -310.0f}));

    MeshBuilder::addBoxBounds(silhouettes, {26.0f, -6.0f, -306.0f}, {40.0f, 32.0f, -292.0f}, 6.0f, kColorDistantTower);
}

}  // namespace psx
