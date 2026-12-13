#include "ValeLevel.h"

#include "MeshAssetLoader.h"
#include "ValeLayout.h"
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>

namespace psx {

namespace {

constexpr float kMinX = -106.0f, kMaxX = 106.0f, kMinZ = -128.0f, kMaxZ = 24.0f;
constexpr int kForestColumns = 4;
constexpr int kForestRows = 3;
constexpr float kForestWidth = (kMaxX - kMinX) / kForestColumns;
constexpr float kForestDepth = (kMaxZ - kMinZ) / kForestRows;
constexpr Vec3 kWheel{-81.10f, 2.45f, -21.3f};
constexpr uint32_t kWeathered = packRgba8(172, 177, 170);
constexpr uint32_t kDark = packRgba8(102, 113, 110);
constexpr uint32_t kStone = packRgba8(178, 177, 162);
constexpr uint32_t kGold = packRgba8(237, 193, 112);
constexpr uint32_t kGhost = packRgba8(137, 203, 207);
constexpr Vec3 kBells[] = {{-32.5f, 1.62f, -24.7f}, {-27.0f, 1.62f, -27.7f},
                           {-21.5f, 1.62f, -24.7f}};
constexpr Vec3 kKeeper{0.0f, 0.0f, -0.5f};
constexpr Vec3 kFerryman{26.0f, 0.0f, -20.0f};
float riverCenter(float z) {
    return 33.0f + 3.2f * std::sin((z + 30.0f) * 0.099f);
}

float laneEdge(float x, float z, bool cobbledOnly = false) {
    float closest = 7.0f;
    for (const vale::Lane& lane : vale::lanes) {
        if (cobbledOnly && !lane.cobbled) continue;
        const float dx = lane.to.x - lane.from.x;
        const float dz = lane.to.y - lane.from.y;
        const float t = clampf(((x - lane.from.x) * dx + (z - lane.from.y) * dz) /
                                (dx * dx + dz * dz), 0.0f, 1.0f);
        const float px = x - lane.from.x - t * dx;
        const float pz = z - lane.from.y - t * dz;
        const float reach = closest + lane.halfWidth;
        const float distanceSquared = px * px + pz * pz;
        if (reach > 0.0f && distanceSquared < reach * reach) {
            closest = std::sqrt(distanceSquared) - lane.halfWidth;
        }
    }
    return closest;
}

void lowerKeeperArms(MeshData& mesh) {
    for (Vertex& vertex : mesh.vertices) {
        const Vec3 position = vertex.pos;
        const float width = std::fabs(position.x);
        if (width < 0.19f || position.y < 1.19f || position.y > 1.42f) continue;

        const float side = position.x < 0.0f ? -1.0f : 1.0f;
        const float blend = clampf((width - 0.19f) / 0.18f, 0.0f, 1.0f);
        const Vec3 shoulder{side * 0.19f, 1.31f, 0.0f};
        const Mat4 pose = Mat4::rotationZ(-side * blend * 1.05f);
        vertex.pos = shoulder + pose.transformDir(position - shoulder);
        vertex.normal = pose.transformDir(vertex.normal);
    }
}

Vec3 surface(float x, float z) {
    return {x, ValeLevel::height(x, z), z};
}

}  // namespace

float ValeLevel::height(float x, float z) {
    const float edge = std::max(smoothstepf(89, 106, std::fabs(x)), smoothstepf(-113, -128, z));
    const float outer = std::max(smoothstepf(44, 66, std::fabs(x)), smoothstepf(-72, -98, z));
    const float road = smoothstepf(0.0f, 5.2f, laneEdge(x, z));
    const float hills = (1.3f * std::sin(x * 0.13f + z * 0.019f) +
                         1.15f * std::cos(z * 0.12f - x * 0.04f)) * outer * road;
    const float river = clampf((4.0f - std::fabs(x - riverCenter(z))) / 4.0f, 0.0f, 1.0f);
    const float bank = 0.95f * std::exp(-((x + 12.0f) * (x + 12.0f) * 0.016f +
                                         (z + 20.0f) * (z + 20.0f) * 0.0045f)) * road;
    const float ridges = (0.40f + 0.28f * std::cos(x * 0.18f + z * 0.11f)) *
                         std::sin(z * 0.17f) * road;
    const float northView = std::exp(-std::pow((x + 46.0f) / 9.5f, 2.0f)) *
                            smoothstepf(-110.0f, -125.0f, z);
    const float eastView = std::exp(-std::pow((z + 69.0f) / 12.5f, 2.0f)) *
                           smoothstepf(93.0f, 104.0f, x);
    const float rim = edge * (1.0f - 0.69f * std::max(northView, eastView));
    return 0.17f * std::sin(x * 0.26f) * std::sin(z * 0.23f) - river * 0.67f +
           hills + bank + ridges + rim * (5.6f + 1.8f * std::cos(z * 0.16f + x * 0.18f));
}

Vec3 ValeLevel::nearestWater(Vec3 position) {
    return {riverCenter(position.z), -0.26f, position.z};
}

bool ValeLevel::onRoad(Vec3 position) {
    return laneEdge(position.x, position.z, true) < 0.12f;
}

bool ValeLevel::onTimber(Vec3 position) {
    if (position.y < -0.13f) return false;
    for (const float crossing : vale::riverCrossings) {
        if (std::fabs(position.z - crossing) < 1.62f &&
            std::fabs(position.x - riverCenter(crossing)) < 3.62f) return true;
    }
    return position.x > 27.2f && position.x < 33.35f && position.z > -21.8f && position.z < -18.6f;
}

int ValeLevel::district(Vec3 position) {
    if (position.z < -84.0f && position.x < -23.0f) return 14;
    if (position.x < -55.0f && position.z > -76.0f) return 12;
    if (position.x > 53.0f) return 13;
    if (position.z < -64.0f && std::fabs(position.x) < 19.0f) return 11;
    if (position.z < -46.0f && position.x < -17.0f) return 10;
    if (position.x < -15.0f && position.z < -9.0f) return 8;
    if (position.x > 15.0f) return 9;
    return 7;
}

Aabb ValeLevel::shortcutCollider() {
    return {{-18.0f, -1.0f, -40.4f}, {-14.0f, 3.2f, -39.6f}};
}

void ValeLevel::build(PhysicsWorld& physics, AAssetManager* assets, bool shortcutOpen) {
    destroy();
    physics.clear();
    physics.setTerrain(height, {kMinX + 2, -10, kMinZ + 2}, {kMaxX - 2, 10, kMaxZ - 2});
    physics.setMovableWall(shortcutCollider(), !shortcutOpen);

    MeshData ground, creek, masonry, timber, props, gate, locket, lantern, reeds, ferryBoat;
    MeshData chapelBeacon, riverBeacon, ghost, realmProps, hearth, keeper, ferryman;
    MeshData northGate, emblems, ember, millWheel, lostSeal, monasteryLight;
    std::array<MeshData, 3> bells;
    std::array<MeshData, kForestColumns * kForestRows> forest;
    MeshBuilder::addCylinder(ember, 0.45f, 0.10f, 1.0f, 4);
    // A shared grid lets the fragment shader fade the road into the verge.
    // The vertex channels store cobble weight, trail weight and ground shade.
    constexpr float kGroundStep = 1.0f;
    constexpr int columns = int((kMaxX-kMinX)/kGroundStep)+1;
    constexpr int rows = int((kMaxZ-kMinZ)/kGroundStep)+1;
    ground.vertices.reserve(columns*rows);
    ground.indices.reserve((columns-1)*(rows-1)*6);
    for (int row=0; row<rows; ++row) {
        const float z=kMinZ+row*kGroundStep;
        for (int col=0; col<columns; ++col) {
            const float x=kMinX+col*kGroundStep;
            const float stone=1-smoothstepf(-.66f,.92f,laneEdge(x,z,true));
            const float trail=1-smoothstepf(-.68f,1.0f,laneEdge(x,z));
            const float silt=std::fabs(x-riverCenter(z)) < 4.6f ? .83f : 1.0f;
            const float shade=.87f+.075f*std::sin(x*.44f+z*.29f)+.055f*std::cos(x*.83f-z*.62f);
            const uint32_t color=packRgba8(255*stone,255*trail,255*shade*silt);
            const uint32_t i=ground.vertices.size();
            ground.vertices.push_back({surface(x,z),{}, {x*.4f,z*.4f},color});
            if(row==0 || col==0) continue;
            const uint32_t a=i-columns-1, b=i-1, d=i-columns;
            ground.indices.insert(ground.indices.end(),{a,b,i,a,i,d});
            const Vec3 normal=Vec3::cross(ground.vertices[b].pos-ground.vertices[a].pos,
                                         ground.vertices[d].pos-ground.vertices[a].pos);
            for(uint32_t corner : {a,b,i,d}) ground.vertices[corner].normal+=normal;
        }
        if(row+1==rows) continue;
        const float nextZ=z+kGroundStep;
        const Vec3 a{riverCenter(z) - 1.7f, -0.26f, z};
        const Vec3 b{riverCenter(nextZ) - 1.7f, -0.26f, nextZ};
        const Vec3 c{b.x + 3.4f, b.y, b.z};
        const Vec3 d{a.x + 3.4f, a.y, a.z};
        MeshBuilder::addQuad(creek, a, b, c, d, {0, 1, 0}, {0, z * 0.1f}, {0, nextZ * 0.1f},
                             {1, nextZ * 0.1f}, {1, z * 0.1f}, packRgba8(79, 129, 152));
    }

    for(auto& v : ground.vertices) v.normal=v.normal.normalized();
    std::unordered_map<std::string, LoadedMeshAsset> models;
    auto place = [&](MeshData& into, const char* name, Vec3 at, Vec3 scale, float yaw,
                     uint32_t tint, float roll = 0.0f, bool useRealmAsset = false,
                     bool solid = false) {
        auto [it, added] = models.try_emplace(name);
        if (added) {
            const std::string assetPath = std::string(useRealmAsset ? "meshes/" : "meshes/vale/") + name + ".msh";
            it->second = MeshAssetLoader::loadFromAssets(assets, assetPath.c_str());
            if (it->first == "witch") lowerKeeperArms(it->second.mesh);
        }
        const LoadedMeshAsset& model = it->second;
        if (!model.valid) return;
        const Vec3 center = (model.boundsMin + model.boundsMax) * 0.5f;
        const Vec3 offset{-center.x, -model.boundsMin.y, -center.z};
        const Mat4 modelMatrix = Mat4::translation(at) * Mat4::rotationY(yaw) *
                                 Mat4::rotationZ(roll) * Mat4::scale(scale) * Mat4::translation(offset);
        into.append(model.mesh, modelMatrix, tint);
        if (!solid) return;

        const std::string_view modelName{name};
        Aabb bounds{model.boundsMin, model.boundsMax};
        if (modelName.find("tree") != std::string_view::npos || modelName == "pine-crooked" ||
            modelName == "lightpost-single") {
            const bool lamp = modelName == "lightpost-single";
            const float radius = lamp ? 0.075f : (useRealmAsset ? 0.32f : 0.15f);
            const Vec3 base = lamp ? Vec3{} : Vec3{center.x, 0, center.z};
            bounds.min = {base.x - radius, bounds.min.y, base.z - radius};
            bounds.max = {base.x + radius, std::min(bounds.max.y, lamp ? 0.9f : 2.8f), base.z + radius};
        }
        physics.addPropCollider(bounds, modelMatrix);
    };
    auto prop = [&](const char* name, float x, float z, float scale, float yaw,
                    uint32_t tint = kWeathered) {
        place(props, name, surface(x, z), {scale, scale, scale}, yaw, tint, 0.0f, false, true);
    };
    auto realmProp = [&](const char* name, float x, float z, float scale, float yaw,
                         uint32_t tint = 0xFFFFFFFFu) {
        place(realmProps, name, surface(x, z), {scale, scale, scale}, yaw, tint, 0.0f, true, true);
    };
    auto wall = [&](Vec3 min, Vec3 max) {
        MeshBuilder::addBoxBounds(masonry, min, max, 1.7f, kStone);
        physics.addWallBox(min, max);
    };
    auto bridge = [&](float x, float z) {
        for (int board = -5; board <= 5; ++board) {
            const float px = x + board * 0.65f;
            MeshBuilder::addBoxBounds(timber, {px - 0.32f, -0.31f, z - 1.65f},
                                     {px + 0.31f, 0.03f, z + 1.65f}, 1.4f, kWeathered);
        }
        physics.addFloorBox({x - 3.6f, -0.31f, z - 1.65f}, {x + 3.6f, 0.03f, z + 1.65f});
    };

    // The escarpment falls away beyond the walkable Vale. Separate silhouettes
    // give the lowlands a middle distance and a skyline as the player turns.
    MeshData lowlands, skyline;
    const auto distantHeight = [](float x, float z) {
        return -9.0f + 5.8f * std::sin(x * 0.035f) * std::cos(z * 0.028f) +
               3.7f * std::sin(x * 0.016f + z * 0.038f);
    };
    const auto lowlandPoint = [&](float x, float z) {
        const float edge = std::max({kMinX - x, x - kMaxX, kMinZ - z, z - kMaxZ});
        return Vec3{x, lerpf(height(x, z) - 0.025f, distantHeight(x, z),
                             smoothstepf(0.0f, 19.0f, edge)), z};
    };
    constexpr float ringX[] = {-234, -194, -156, -130, -116, -106, -66, -26, 14, 54, 94, 106, 116, 137, 165, 205, 245};
    constexpr float ringZ[] = {-270, -231, -198, -172, -151, -139, -128, -90, -50, -11, 24, 35, 49, 73, 108, 149};
    for (size_t j = 1; j < std::size(ringZ); ++j) {
        for (size_t i = 1; i < std::size(ringX); ++i) {
            const float x = ringX[i - 1], z = ringZ[j - 1];
            const float xx = ringX[i], zz = ringZ[j];
            if (x >= kMinX && xx <= kMaxX && z >= kMinZ && zz <= kMaxZ) continue;
            const Vec3 a = lowlandPoint(x, z), b = lowlandPoint(x, zz);
            const Vec3 c = lowlandPoint(xx, zz), d = lowlandPoint(xx, z);
            const uint32_t shade = (i + j) % 3 == 0 ? packRgba8(95, 101, 84) : packRgba8(107, 111, 96);
            MeshBuilder::addQuad(lowlands, a, b, c, d, Vec3::cross(b - a, d - a).normalized(),
                                 {0, 0}, {0, 2}, {2, 2}, {2, 0}, shade);
        }
    }

    struct DistantKeep { float x, z, size; };
    constexpr DistantKeep keeps[] = {
        {-68, -176, 0.83f}, {55, -171, 0.94f}, {168, -74, 0.98f},
        {-158, -40, 0.85f}, {-34, 64, 0.72f}, {98, 66, 0.82f}, {18, -221, 1.17f}
    };
    for (const auto& keep : keeps) {
        const float y = distantHeight(keep.x, keep.z) - 1.1f;
        const Vec3 base{keep.x, y, keep.z};
        const float scale = keep.size;
        const uint32_t tone = packRgba8(100, 102, 105);
        const auto block = [&](Vec3 lo, Vec3 hi) {
            MeshBuilder::addBoxBounds(skyline, base + lo * scale, base + hi * scale, 4.0f, tone);
        };
        block({-13, 0, -5}, {13, 13, 5});
        block({-19, 0, -7}, {-11, 21, 7});
        block({10, 0, -7}, {17, 18, 7});
        MeshBuilder::addGabledMerlon(skyline, base + Vec3{0, 0, -1.0f} * scale,
                                     9.0f * scale, 24.5f * scale, 7.4f * scale, 8.5f * scale,
                                     4.0f, tone);
        block({-7.5f, 0, -5.8f}, {-6.1f, 11.3f, -4.2f});
        block({5.8f, 0, -5.8f}, {7.4f, 12.6f, -4.2f});
        for (float x : {-18.0f, -14.0f, 11.0f, 15.0f}) {
            const float top = x < 0 ? 21.0f : 18.0f;
            block({x, top, -6}, {x + 1.6f, top + 2.7f, 7});
        }
        for (int i = 0; i < 8; ++i) {
            const float x = -34.0f + i * 8.7f;
            const float z = 16.0f + 4.0f * std::sin(i * 2.4f);
            const Vec3 house{keep.x + x * scale, 0, keep.z + z * scale};
            place(skyline, "cottage_ruin",
                  {house.x, distantHeight(house.x, house.z) - 0.45f, house.z},
                  {1.65f * scale, 1.65f * scale, 1.65f * scale}, i * 0.57f, tone, 0, true);
        }
    }

    // Weathered pairs of stones trace the escarpment from the near side.
    const auto edgeStone = [&](float x, float z, float angle) {
        prop("rocks-tall", x, z, 3.1f, angle, kDark);
        prop("border-pillar", x + std::cos(angle) * 1.2f, z + std::sin(angle) * 1.2f, 2.0f, angle);
    };
    for (int i = 0; i < 14; ++i) {
        const float x = -99.0f + i * 15.3f;
        edgeStone(x, -122.1f + std::sin(i * 1.17f), 0.6f + i * 0.45f);
        edgeStone(x, 20.1f + std::cos(i * 0.83f), -0.44f + i * 0.38f);
    }
    for (int i = 0; i < 9; ++i) {
        const float z = -112.0f + i * 15.2f;
        edgeStone(-101.4f, z, i * 0.72f);
        edgeStone(101.6f, z + 2.15f, -i * 0.59f);
    }

    // Pilgrims enter through a low, broken arch before the crossroads opens out.
    MeshBuilder::addSteppedArchway(masonry, {0, -0.25f, 7}, 4.8f, 2.1f, 2.4f,
                                  1.42f, 11.8f, 5.1f, 10, 1.45f, packRgba8(147, 140, 125));
    physics.addWallBox({-5.9f, -0.5f, 6.27f}, {-2.4f, 5.0f, 7.73f});
    physics.addWallBox({ 2.4f, -0.5f, 6.27f}, { 5.9f, 5.0f, 7.73f});
    physics.addWallBox({-2.4f, 4.0f, 6.28f}, {2.4f, 5.1f, 7.72f});
    wall({-10.5f, -0.35f, 6.35f}, {-5.7f, 1.55f, 7.65f});
    wall({5.7f, -0.35f, 6.35f}, {10.4f, 0.92f, 7.65f});
    prop("debris", -4.3f, 9.25f, 1.9f, 0.4f, kDark);
    prop("lantern-glass", -2.92f, 8.6f, 1.75f, -0.60f, kGold);
    realmProp("dead_tree_1", 7.8f, 4.2f, 1.44f, -1.25f);

    // Broken order banners, brass ornamentation and a stone surround on the arch.
    MeshBuilder::addArchTrimRing(masonry,{0,1.85f,7.72f},2.39f,2.75f,.26f,15,1.4f,kStone);
    for(float side : {-1.f,1.f}) {
        const float x=3.94f*side;
        MeshBuilder::addBoxBounds(timber,{x-.83f,4.46f,7.73f},{x+.83f,4.56f,7.96f},.7f,kGold);
        for(int i=0;i<12;i++) {
            auto edge=[&](int j,float y) {
                const float u=(j-6)/6.f;
                return Vec3{x+.64f*u,y+(y<2 ? .66f*std::fabs(u) : 0),7.925f+.05f*std::cos(j*1.57f)};
            };
            uint32_t dye=i==0||i==11 ? kGold : packRgba8(145-13*(i%3),27,30);
            MeshBuilder::addQuad(realmProps,edge(i,1.10f),edge(i+1,1.10f),edge(i+1,4.47f),
                                 edge(i,4.47f),{0,0,1},{},{},{},{},dye);
        }
        MeshData ornament;
        MeshBuilder::addBoxUvRect(ornament,{},{.205f,.205f,.015f},{},{1,1},kGold);
        emblems.append(ornament,Mat4::translation({x,3.09f,8.01f})*Mat4::rotationZ(.7854f));
        MeshBuilder::addBoxUvRect(emblems,{x,2.78f,8.013f},{.026f,.75f,.018f},{},{1,1},kGold);
        MeshBuilder::addBoxUvRect(emblems,{x,3.09f,8.013f},{.37f,.024f,.018f},{},{1,1},kGold);
        for (int i=0;i<4;i++) {
            const float y=-.1f+i*.5f;
            MeshBuilder::addBoxBounds(masonry,{2.42f*side-.2f,y,7.68f},{2.42f*side+.2f,y+.48f,7.98f},.89f,kStone);
        }
    }
    // The crossroads stays clear so the first view reads as three distinct roads.
    place(keeper, "witch", {}, {1.04f, 1.04f, 1.04f}, 0, 0xFFFFFFFFu, 0, true);
    place(hearth, "bonfire", surface(-5, 2), {1.05f, 1.22f, 1.05f}, 0.08f,
          0xFFFFFFFFu, 0.0f, true, true);
    prop("bench", -6, 4, 1.7f, 0.8f);
    prop("lightpost-single", -8, -6, 2.4f, 0.8f, kGold);
    prop("lightpost-single", 8, -6, 2.4f, -0.8f, kGold);
    prop("border-pillar", -2, -12, 2.2f, 0.0f);
    prop("border-pillar", 2, -12, 2.2f, 0.0f);
    realmProp("cottage_ruin", -9.8f, -1.5f, 1.0f, 0.4f);
    realmProp("dead_tree_1", 5.3f, -2.6f, 1.28f, -0.2f);
    realmProp("dead_tree_2", -7.8f, -8.1f, 1.28f, 0.75f);

    // Chapel yard and side cemetery.
    MeshBuilder::addSteppedArchway(masonry, {-27, -0.3f, -17}, 4.2f, 2.0f, 2.1f,
                                  1.25f, 12.0f, 5.4f, 8, 1.6f, kStone);
    physics.addWallBox({-33, -0.5f, -17.65f}, {-29.1f, 5.0f, -16.35f});
    physics.addWallBox({-24.9f, -0.5f, -17.65f}, {-21, 5.0f, -16.35f});
    wall({-36, -0.5f, -30}, {-32, 6.5f, -29});
    wall({-32, -0.5f, -30}, {-22, 4.8f, -29});
    wall({-22, -0.5f, -30}, {-18, 3.1f, -29});
    wall({-34.8f, -0.5f, -27.5f}, {-34.05f, 3.8f, -19.3f});
    wall({-19.5f, -0.5f, -28.6f}, {-18.8f, 2.0f, -23.0f});
    for (const float z : {-21.4f, -25.15f}) {
        const uint32_t wornOak = packRgba8(132, 108, 82);
        MeshBuilder::addBoxBounds(timber, {-34.7f, 3.35f, z - 0.13f},
                                 {-29.2f, 3.68f, z + 0.13f}, 1.12f, wornOak);
        MeshBuilder::addBoxBounds(timber, {-21.5f, 2.7f, z - 0.19f},
                                 {-19.1f, 2.97f, z + 0.19f}, 1.12f, wornOak);
    }
    prop("bench", -31.7f, -22.0f, 1.32f, kPi * 0.47f, kDark);
    prop("lantern-glass", -29.9f, -19.9f, 2.0f, 0.0f, kGold);
    prop("altar-stone", -27, -20, 2.0f, 0.0f);
    physics.addWallBox({-27.75f, -0.15f, -20.45f}, {-26.25f, 0.9f, -19.55f});
    for (size_t i = 0; i < bells.size(); ++i) {
        const Vec3 pivot = kBells[i];
        prop("column-large", pivot.x, pivot.z - 0.58f, 2.3f, 0.0f);
        place(bells[i], "detail-chalice", {}, {3.5f, 3.5f, 3.5f}, 0, kGold, kPi);
        const uint32_t rune = i == 0 ? packRgba8(171, 208, 242)
                                  : i == 1 ? packRgba8(255, 185, 110) : packRgba8(152, 217, 158);
        MeshData mark;
        MeshBuilder::addBoxUvRect(mark, {0, 0, 0}, {0.12f, 0.12f, 0.025f}, {}, {1, 1}, rune);
        emblems.append(mark, Mat4::translation(pivot + Vec3{0, 0.26f, 0.09f}) * Mat4::rotationZ(kPi * 0.25f));
    }
    place(chapelBeacon, "fire-basket", {-27, 2.0f, -28}, {4, 4, 4}, 0, kGold);
    for (const vale::Grave& grave : vale::graves) {
        prop(grave.broken ? "gravestone-broken" : "gravestone-round",
             grave.x, grave.z, grave.scale, grave.turn, kWeathered);

    }
    prop("crypt", -46, -34, 3.4f, 0.0f);
    prop("pumpkin-carved", -43.8f, -32.8f, 1.65f, 0.0f, kGold);
    place(lantern, "lantern-glass", {-45, 0.37f, -32}, {2.1f, 2.1f, 2.1f}, 0, kGold);

    // Broken wall with a functional gate between chapel and watchtower.
    wall({-38, -0.6f, -40.5f}, {-18, 2.1f, -39.5f});
    wall({-14, -0.6f, -40.5f}, {-8, 2.1f, -39.5f});
    place(gate, "iron-fence", {-16, -0.25f, -40}, {4.0f, 3.0f, 4.0f}, 0, kWeathered);
    prop("lightpost-single", -13, -39, 2.2f, 0.0f, kGold);

    wall({-38, -0.5f, -65}, {-34, 8.5f, -58});
    wall({-34, -0.5f, -65}, {-25, 4.4f, -63});
    wall({-25, -0.5f, -65}, {-23, 6.5f, -57});
    prop("coffin", -30, -61, 2.9f, 0.4f, kGold);
    prop("stone-wall-damaged", -34, -55, 2.4f, 1.0f);
    prop("debris", -27, -57, 1.8f, 0.5f);

    // Reeds, two safe bridges, and abandoned ferry cargo.
    for (const float crossing : vale::riverCrossings) bridge(riverCenter(crossing), crossing);
    const uint32_t dockWood = packRgba8(151, 126, 96);
    for (int plank = 0; plank < 10; ++plank) {
        const float z = -21.75f + plank * 0.315f;
        MeshBuilder::addBoxBounds(timber, {27.2f, -0.26f, z}, {33.35f, 0.04f, z + 0.29f}, 1.4f, dockWood);
    }
    physics.addFloorBox({27.2f, -0.26f, -21.75f}, {33.35f, 0.04f, -18.62f});
    for (const float z : {-21.65f, -18.75f}) {
        MeshBuilder::addBoxBounds(timber, {32.98f, -0.64f, z - 0.11f},
                                 {33.23f, 1.0f, z + 0.12f}, 1.0f, dockWood);
        physics.addWallBox({32.98f, -0.64f, z - 0.11f}, {33.23f, 1.0f, z + 0.12f});
    }
    place(ferryBoat, "river-rowboat", {}, {1.32f, 1.32f, 1.32f}, 0, packRgba8(193, 171, 145));
    physics.addWallBox({33.85f, -0.6f, -20.4f}, {35.02f, 0.56f, -18.22f});
    const float wreckY = height(40.6f, -39.7f);
    physics.addWallBox({39.9f, wreckY - 0.12f, -40.75f}, {41.35f, wreckY + 0.79f, -38.65f});
    place(ferryman, "wizard", {}, {1, 1, 1}, 0, packRgba8(148, 177, 204), 0, true);
    prop("lightpost-single", 28, -21, 2.8f, 0.2f, kGold);
    prop("lightpost-single", 37, -23, 2.5f, -0.6f, kGold);
    prop("lightpost-single", 30, -46, 2.1f, 0.8f, kGold);
    prop("trunk-long", 39, -38, 4.6f, 1.1f, kWeathered);
    prop("trunk-long", 42, -36, 3.4f, 2.15f, kWeathered);
    prop("debris", 42, -39.7f, 2.45f, 0.3f);
    place(locket, "detail-chalice", {40, 0.68f, -38}, {2.3f, 2.3f, 2.3f}, 0, kGold);
    place(riverBeacon, "fire-basket", {27.7f, 2.25f, -21.1f}, {1.7f, 1.7f, 1.7f}, 0, kGold);
    prop("altar-stone", 43, -61, 2.2f, 0.0f);
    prop("rocks-tall", 45, -63, 3.9f, 1.2f, kDark);
    place(ghost, "character-ghost", {43, 1.0f, -61}, {2.4f, 2.4f, 2.4f}, 0, kGhost);

    // Final gate is a silhouette visible from the central road.
    MeshBuilder::addSteppedArchway(masonry, {0, -0.3f, -74}, 5.2f, 3.5f, 2.6f,
                                  1.95f, 17.0f, 8.5f, 10, 1.6f, kStone);
    wall({-10, -0.7f, -77}, {-6, 11.4f, -72});
    wall({6, -0.7f, -77}, {10, 12.5f, -72});
    physics.addWallBox({-8, -0.7f, -75.4f}, {8, 6.2f, -74.8f});
    for (int plank = -4; plank <= 4; ++plank) {
        const float x = 0.61f * plank;
        const float h = 3.5f + std::sqrt(2.6f * 2.6f - x * x);
        const uint32_t color = plank % 2 ? kWeathered : kStone;
        MeshBuilder::addBoxBounds(northGate, {x - 0.30f, -0.36f, -75.20f},
                                 {x + 0.30f, h, -75.02f}, 1.7f, color);
    }
    for (const float y : {0.95f, 2.65f, 4.2f}) {
        MeshBuilder::addBoxBounds(northGate, {-2.72f, y, -75.03f},
                                 {2.72f, y + 0.23f, -74.75f}, 1.25f, kStone);
    }
    for (float x : {-4.5f, 4.5f}) {
        prop("lightpost-single", x, -71, 4.0f, 0.0f, kGold);
    }

    // A second loop joins the mill, orchard and monastery from different directions.
    realmProp("cottage_ruin", -81, -24.6f, 1.45f, 0.05f);
    for (int arm = 0; arm < 8; ++arm) {
        MeshData spoke;
        MeshBuilder::addBoxBounds(spoke, {-0.09f, 0.1f, -0.14f}, {0.09f, 1.88f, 0.14f}, 0.8f, kWeathered);
        MeshBuilder::addBoxBounds(spoke, {-0.38f, 1.67f, -0.27f}, {0.38f, 2.02f, 0.27f}, 0.8f, kStone);
        millWheel.append(spoke, Mat4::rotationZ(arm * kTwoPi / 8.0f));
    }
    physics.addWallBox({-83.2f, 0, -21.65f}, {-79.0f, 4.25f, -20.98f});
    prop("altar-stone", -77.0f, -19.0f, 1.5f, 0);
    prop("lightpost-single", -73, -17, 3.2f, 0.4f, kGold);
    for (int i = 0; i < 6; ++i) {
        prop("stone-wall-damaged", -90 + i * 2.5f, -28.0f, 2.2f, 0.3f);
    }

    const Vec3 orchard = surface(ValeQuest::kOrchard.x, ValeQuest::kOrchard.z);
    realmProp("dead_tree_1", 73, -53, 2.4f, 0.72f, packRgba8(182, 181, 196));
    for (int i = 0; i < 14; ++i) {
        const float angle = i * kTwoPi / 14.0f;
        const float x = 73.0f + std::cos(angle) * 8.3f;
        const float z = -53.0f + std::sin(angle) * 8.3f;
        prop((i % 2 == 0) ? "gravestone-round" : "gravestone-broken", x, z, 1.75f, angle);
        if (i % 3 == 0) realmProp("dead_tree_2", x, z - 1.5f, 1.0f, angle);
    }
    prop("altar-stone", orchard.x, orchard.z, 1.5f, 1.1f);
    place(lostSeal, "lantern-glass", {0, 0, 0}, {1.8f, 1.8f, 1.8f}, 0, kGold);

    const float my = height(-51, -103);
    wall({-59, my - 0.5f, -108}, {-54, my + 9.0f, -105.8f});
    wall({-48, my - 0.5f, -108}, {-43, my + 6.5f, -105.8f});
    wall({-59, my - 0.5f, -112}, {-43, my + 4.8f, -111});
    MeshBuilder::addSteppedArchway(masonry, {-51, my - 0.2f, -105.8f}, 5.9f, 2.8f,
                                  2.95f, 1.0f, 13.0f, 6.8f, 9, 2.0f, kStone);
    physics.addWallBox({-54.15f, my + 4.95f, -106.3f}, {-47.85f, my + 7.0f, -105.3f});
    prop("altar-stone", -51, -103, 2.8f, 0);
    prop("lightpost-single", -46, -98, 3.2f, 0, kGold);
    prop("lightpost-single", -56, -98, 3.2f, 0, kGold);
    place(monasteryLight, "fire-basket", {-51, my + 3.4f, -105.1f}, {3.0f, 3.0f, 3.0f}, 0, kGold);

    uint32_t random = 47;
    auto roll = [&]() {
        random = random * 1664525u + 1013904223u;
        return static_cast<float>(random >> 8) / 16777216.0f;
    };
    for (int i = 0; i < 310; ++i) {
        const float x = -102 + roll() * 204;
        const float z = -121 + roll() * 141;
        if (std::fabs(x) < 5.8f && ((z < -67 && z > -82) || (z > -8 && z < 17))) continue;
        if (laneEdge(x, z) < 1.72f || std::fabs(x - riverCenter(z)) < 3.8f) continue;
        bool clear = true;
        for (const ValePoint& point : ValeQuest::kPoints) {
            if (std::hypot(x - point.position.x, z - point.position.z) < 4.5f) clear = false;
        }
        if (!clear || (std::fabs(x + 27) < 9 && z > -31 && z < -16) ||
            (std::fabs(x + 51) < 10 && z > -114 && z < -96) ||
            (std::fabs(x - 73) < 12 && z > -65 && z < -41)) continue;
        const float scale = 1.7f + roll() * 2.4f;
        const float yaw = roll() * kTwoPi;
        if (i % 5 == 0) {
            prop("rocks-tall", x, z, scale * 0.69f, yaw, kDark);
        } else if (i % 9 == 0) {
            prop("pine-crooked", x, z, scale * 0.89f, yaw, kDark);
        } else {
            const int row = static_cast<int>((z - kMinZ) / kForestDepth);
            const int column = static_cast<int>((x - kMinX) / kForestWidth);
            const float treeScale = scale * 0.24f;
            place(forest[row * kForestColumns + column], i % 3 == 0 ? "dead_tree_1" : "dead_tree_2",
                  surface(x, z), {treeScale, treeScale, treeScale}, yaw, packRgba8(181, 175, 167), 0, true, true);
        }

    }

    const auto plantRushes = [&](float x, float z, float angle, float scale) {
        const float y = height(x, z);
        const Vec3 side{0.35f * scale * std::cos(angle), 0, 0.35f * scale * std::sin(angle)};
        const Vec3 base{x, y - 0.04f, z};
        const Vec3 tips{0.11f * scale, 0.90f * scale, -0.06f * scale};
        const uint32_t grass = packRgba8(146, 128, 86);
        MeshBuilder::addQuad(reeds, base - side, base + side, base + side + tips, base - side + tips,
                             {0, 0, 1}, {0, 0}, {1, 0}, {1, 1}, {0, 1}, grass);
    };
    for (float z : {-13.0f, -31.5f, -36.0f, -54.0f, -69.0f, -91.0f, -100.5f}) {
        for (int clump = 0; clump < 7; ++clump) {
            const float offset = static_cast<float>(clump) * 0.45f;
            const float bank = clump % 2 == 0 ? 1.0f : -1.0f;
            const float atZ = z + offset;
            const float atX = riverCenter(atZ) + bank * (1.9f + 0.17f * (clump % 3));
            plantRushes(atX, atZ, clump * 0.97f, 0.88f + 0.13f * (clump % 3));
        }
    }
    reeds_ = reeds.uploadToGpu();
    ferryBoat_ = ferryBoat.uploadToGpu();
    lowlands_ = lowlands.uploadToGpu();
    skyline_ = skyline.uploadToGpu();
    // Clustered sedge, grasses and amber flower tips along either side of trails.
    for(int i=0;i<2400;++i) {
        const auto& lane=vale::lanes[i%(sizeof(vale::lanes)/sizeof(vale::lanes[0]))];
        float t=std::fmod(i*.618034f,1.f);
        Vec2 d=lane.to-lane.from;
        Vec2 at=lane.from+d*t+Vec2{-d.y,d.x}*((i%2?1.f:-1.f)*(lane.halfWidth+.3f+
            .84f*std::fabs(std::sin(i*321.f)))/std::hypot(d.x,d.y));
        if(laneEdge(at.x,at.y)<.12f || std::fabs(at.x-riverCenter(at.y))<1.9f) continue;
        const Vec3 base=surface(at.x,at.y)-Vec3{0,.045f,0};
        for(int k=0;k<5;k++) {
            float a=i*31.73f+k*2.4f;
            Vec3 root=base+Vec3{std::sin(a)*.11f,0,std::cos(a)*.11f};
            Vec3 top=root+Vec3{.12f*std::sin(a),.19f+.16f*std::fabs(std::cos(a*4)),.08f*std::cos(a)};
            Vec3 w{.032f*std::cos(a),0,.032f*std::sin(a)};
            MeshBuilder::addQuad(realmProps,root-w,root+w,top+w*.04f,top-w*.04f,{0,1,0},{},{},{},{},
                i%5 ? packRgba8(84,89+k*6,53) : packRgba8(151,109+k*8,53));
            if(i%14==0 && k<2) MeshBuilder::addBoxUvRect(emblems,top,{.026f,.035f,.025f},{},{1,1},kGold);
        }
    }
    ground_ = ground.uploadToGpu();
    creek_ = creek.uploadToGpu();
    masonry_ = masonry.uploadToGpu();
    timber_ = timber.uploadToGpu();
    props_ = props.uploadToGpu();
    gate_ = gate.uploadToGpu();
    locket_ = locket.uploadToGpu();
    lantern_ = lantern.uploadToGpu();
    chapelBeacon_ = chapelBeacon.uploadToGpu();
    riverBeacon_ = riverBeacon.uploadToGpu();
    ghost_ = ghost.uploadToGpu();
    realmProps_ = realmProps.uploadToGpu();
    hearth_ = hearth.uploadToGpu();
    keeper_ = keeper.uploadToGpu();
    ferryman_ = ferryman.uploadToGpu();
    northGate_ = northGate.uploadToGpu();
    emblems_ = emblems.uploadToGpu();
    ember_ = ember.uploadToGpu();
    millWheel_ = millWheel.uploadToGpu();
    lostSeal_ = lostSeal.uploadToGpu();
    monasteryLight_ = monasteryLight.uploadToGpu();
    for (size_t i = 0; i < bells.size(); ++i) bells_[i] = bells[i].uploadToGpu();
    for (size_t i = 0; i < forest.size(); ++i) forest_[i] = forest[i].uploadToGpu();
}

void ValeLevel::draw(Renderer& renderer, const ValeQuest& quest, float time, Vec3 visitor,
                     float gateOpening) const {
    auto draw = [&](const GpuMesh& mesh, TextureId texture, Vec4 tint = {1, 1, 1, 1},
                    Mat4 model = Mat4::identity(), float emission = 0.0f, Vec2 scroll = {}) {
        if (!mesh.isValid()) return;
        RenderBatch batch;
        batch.mesh = &mesh;
        batch.textureId = renderer.getTexture(texture);
        batch.tint = tint;
        batch.model = model;
        batch.emission = emission;
        batch.textureScroll = scroll;
        renderer.drawWorldBatch(batch);
    };
    const float flicker = 0.91f + 0.085f * std::sin(time * 5.0f);
    const Vec4 amber{1.0f, flicker, 0.65f, 1.0f};
    RenderBatch horizon;
    horizon.mesh = &lowlands_;
    horizon.textureId = renderer.getTexture(TextureId::TerrainMoss);
    horizon.fogFactor = 0.87f;
    renderer.drawWorldBatch(horizon);
    horizon.mesh = &skyline_;
    horizon.textureId = renderer.getTexture(TextureId::VertexColor);
    horizon.fogFactor = 0.82f;
    renderer.drawWorldBatch(horizon);
    draw(ground_, TextureId::TerrainMoss, {1, 1, 1, 3});
    draw(creek_, TextureId::ObsidianStone, {0.78f, 0.92f, 1.0f, 1.0f},
         Mat4::translation({0, 0.014f * std::sin(time * 0.8f), 0}), 0.16f, {0.0f, time * 0.10f});
    RenderBatch plants;
    plants.mesh = &reeds_;
    plants.textureId = renderer.getTexture(TextureId::FoliageLeaves);
    plants.doubleSided = true;
    renderer.drawWorldBatch(plants);
    draw(ferryBoat_, TextureId::FerryPalette, {1.0f, 0.89f, 0.77f, 1},
         Mat4::translation({34.4f, -0.24f + 0.043f * std::sin(time * 1.45f), -19.2f}) *
         Mat4::rotationY(-0.35f) * Mat4::rotationZ(0.055f * std::sin(time * 1.1f)));
    draw(ferryBoat_, TextureId::FerryPalette, {0.78f, 0.67f, 0.53f, 1},
         Mat4::translation({40.6f, height(40.6f, -39.7f), -39.7f}) *
         Mat4::rotationY(0.94f) * Mat4::rotationZ(0.26f));
    draw(masonry_, TextureId::CastleWall);
    draw(timber_, TextureId::DarkWood);
    draw(northGate_, TextureId::DarkWood, {1, 1, 1, 1},
         Mat4::translation({0, 5.4f * smoothstepf(0, 0.94f, gateOpening), 0}));
    if (gateOpening > 0.0f) {
        const float light = smoothstepf(0.10f, 0.68f, gateOpening);
        RenderBatch mist;
        mist.mesh = &renderer.unitQuad();
        mist.textureId = renderer.getTexture(TextureId::SkyEmerald);
        mist.model = Mat4::translation({0, 2.92f, -75.42f}) * Mat4::scale({2.76f, 3.28f, 1});
        mist.tint = {0.45f + light * 0.52f, 0.53f + light * 0.39f, 0.66f + light * 0.33f, 1};
        mist.textureScroll = {time * 0.035f, -time * 0.11f};
        mist.emission = 0.55f + light * 0.45f;
        mist.fogFactor = 0.0f;
        renderer.drawWorldBatch(mist);
    }
    draw(emblems_, TextureId::VertexColor, {1, 1, 1, 1}, Mat4::identity(), 0.52f);
    draw(props_, TextureId::ValePalette);
    draw(realmProps_, TextureId::VertexColor);
    for (int row = 0; row < kForestRows; ++row) {
        for (int column = 0; column < kForestColumns; ++column) {
            const float x = kMinX + column * kForestWidth;
            const float z = kMinZ + row * kForestDepth;
            const float dx = visitor.x - clampf(visitor.x, x, x + kForestWidth);
            const float dz = visitor.z - clampf(visitor.z, z, z + kForestDepth);
            if (dx * dx + dz * dz < 92.0f * 92.0f) {
                draw(forest_[row * kForestColumns + column], TextureId::VertexColor);
            }
        }
    }
    draw(millWheel_, TextureId::DarkWood, {1, 1, 1, 1},
         Mat4::translation(kWheel) * Mat4::rotationZ(-time * 0.33f));
    auto showSeal = [&](Vec3 position) {
        position.y = height(position.x, position.z) + 0.76f + 0.075f * std::sin(time * 2.0f);
        draw(lostSeal_, TextureId::ValePalette, amber, Mat4::translation(position) *
             Mat4::rotationY(time * 0.77f), 0.56f);
    };
    if (!quest.millFound()) showSeal(ValeQuest::kMill);
    if (!quest.orchardFound()) showSeal(ValeQuest::kOrchard);
    if (quest.monasteryBlessed()) draw(monasteryLight_, TextureId::ValePalette, amber,
                                       Mat4::identity(), 0.55f);
    draw(hearth_, TextureId::VertexColor, {1.0f, flicker, 0.8f, 1.0f}, Mat4::identity(), 0.12f);
    const float poseTime = samplePoseTime(time);
    const auto person = [&](const GpuMesh& mesh, Vec3 position, float restYaw, float hover) {
        const Vec3 toward = visitor - position;
        const float attention = 1.0f - smoothstepf(4.0f, 11.0f, std::hypot(toward.x, toward.z));
        const float look = std::atan2(toward.x, toward.z);
        const float yaw = restYaw + wrapAngleRad(look - restYaw) * attention;
        position.y = height(position.x, position.z) + hover;
        draw(mesh, TextureId::VertexColor, {1, 1, 1, 1},
             Mat4::translation(position) * Mat4::rotationY(yaw) *
             Mat4::rotationZ(0.018f * std::sin(poseTime * 1.6f)));
    };
    // A brazier, a burning guiding flame and its rotating oath seal.
    auto brazier = [&](Vec3 at,bool lit,bool active) {
        at.y=height(at.x,at.z);
        if(!renderer.visible(at,3,66)) return;
        draw(hearth_,TextureId::VertexColor,lit ? amber : Vec4{.49f,.68f,.84f,1},
            Mat4::translation(at-surface(-5,2)),lit ? .7f : .12f);
        Vec4 light=lit ? Vec4{1,.62f,.18f,1} : Vec4{.25f,.83f,1,1};
        if(active || lit) {
            renderer.drawHalo(at+Vec3{0,.14f,0},1.24f,light,time);
            draw(lostSeal_,TextureId::ValePalette,light,Mat4::translation(at+Vec3{0,1.65f+.09f*std::sin(time*3),0})*
                 Mat4::rotationY(time),.91f);
        }
    };
    brazier(quest.basin(),quest.lit(),!quest.lit());
    brazier(quest.beacon(),quest.rekindled(),quest.silenced());
    renderer.drawShadow(surface(0,-.5f),.65f);
    renderer.drawShadow(surface(26,-20),.55f);
    person(keeper_, kKeeper, 0.1f, 0.0f);
    person(ferryman_, kFerryman, 0.3f, 0.12f + 0.075f * std::sin(poseTime * 2.15f));
    if (quest.shortcutLift() < 1.0f) {
        draw(gate_, TextureId::ValePalette, {1, 1, 1, 1},
             Mat4::translation({0, 3.4f * smoothstepf(0, 1, quest.shortcutLift()), 0}));
    }
    for (size_t i = 0; i < bells_.size(); ++i) {
        const float ring = quest.bellRingTime(static_cast<int>(i));
        const float swing = ring / 1.25f * std::sin((1.25f - ring) * 22.0f) * 0.58f;
        draw(bells_[i], TextureId::ValePalette, amber, Mat4::translation(kBells[i]) *
             Mat4::rotationZ(swing), ring * 0.35f);
    }
    if ((ValeQuest::kHearth - visitor).lengthSq() < 340.0f) {
        for (int i = 0; i < 9; ++i) {
            const float phase = std::fmod(time * (0.39f + (i % 3) * 0.075f) + i * 0.29f, 1.0f);
            const float a = time * 1.7f + i * 2.4f;
            const Vec3 pos = ValeQuest::kHearth + Vec3{std::cos(a) * (0.18f + phase * 0.8f),
                                                      0.55f + phase * 2.7f,
                                                      std::sin(a) * phase * 0.75f};
            const float size = (1.0f - phase) * 0.10f + 0.015f;
            draw(ember_, TextureId::VertexColor, {1, 0.36f + 0.51f * (1.0f - phase), 0.14f, 1},
                 Mat4::translation(pos) * Mat4::scale({size, 1.6f * size, size}), 1.0f);
        }
    }
    if (!quest.locketFound()) draw(locket_, TextureId::ValePalette, amber,
                                   Mat4::translation({0, 0.10f * std::sin(time * 2.0f), 0}), 0.34f);
    if (!quest.healthReward()) draw(lantern_, TextureId::ValePalette, amber);
    if (quest.chapelComplete()) draw(chapelBeacon_, TextureId::ValePalette, amber);
    if (quest.riverComplete()) draw(riverBeacon_, TextureId::ValePalette, amber);
    if (!quest.echoFound()) {
        draw(ghost_, TextureId::ValePalette, {0.72f, 1.0f, 1.0f, 1.0f},
             Mat4::translation({0, 0.17f * std::sin(poseTime * 1.8f), 0}));
    }
}

void ValeLevel::destroy() {
    for (GpuMesh* mesh : {&lowlands_, &skyline_, &ground_, &creek_, &masonry_, &timber_, &props_, &gate_,
                          &locket_, &lantern_, &chapelBeacon_, &riverBeacon_, &ghost_, &realmProps_, &hearth_,
                          &keeper_, &ferryman_, &northGate_, &emblems_, &ember_, &millWheel_, &lostSeal_, &monasteryLight_, &reeds_, &ferryBoat_}) {
        mesh->destroy();
    }
    for (auto& bell : bells_) bell.destroy();
    for (auto& patch : forest_) patch.destroy();
}

}  // namespace psx
