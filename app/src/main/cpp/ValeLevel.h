#pragma once

#include <android/asset_manager.h>
#include "PhysicsWorld.h"
#include "Renderer.h"
#include "ValeQuest.h"

namespace psx {

class ValeLevel {
public:
    static bool inHearthSanctuary(const Vec3& position) {
        return position.z >= -5.5f && position.x >= -13.0f && position.x <= 13.0f;
    }
    void build(PhysicsWorld& physics, AAssetManager* assets, bool shortcutOpen);
    void draw(Renderer& renderer, const ValeQuest& quest, float time, Vec3 visitor, float gateOpening) const;
    void destroy();

    static float height(float x, float z);
    static int district(Vec3 position);
    static bool onRoad(Vec3 position);
    static bool onTimber(Vec3 position);
    static Vec3 nearestWater(Vec3 position);
    static Aabb shortcutCollider();

private:
    GpuMesh lowlands_, skyline_;
    GpuMesh ground_, road_, trail_, creek_, masonry_, timber_, props_, gate_, locket_, lantern_;
    GpuMesh chapelBeacon_, riverBeacon_, ghost_, realmProps_, hearth_;
    GpuMesh keeper_, ferryman_, northGate_, emblems_, ember_, millWheel_, lostSeal_, monasteryLight_;
    GpuMesh reeds_, ferryBoat_;
    std::array<GpuMesh, 3> bells_;
    std::array<GpuMesh, 12> forest_;
};

}  // namespace psx
