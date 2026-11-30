#pragma once

#include <array>
#include <vector>

#include "GameTypes.h"

namespace psx {

/**
 * Result of a capsule physics movement step against castle AABBs and staircase ramps.
 */
struct MoveResult {
    Vec3 position;
    Vec3 velocity;
    bool grounded = false;
    bool justLanded = false;
    bool hitWall = false;
};

/**
 * Lightweight 3D arcade physics & collision world:
 *   - Multi-pass capsule-vs-AABB XZ sliding (smooth doorway & corner traversal)
 *   - Analytical RampCollider sampling for jitter-free 60fps stair climbing/descending
 *   - Smooth stair step snapping & jump gravity
 *   - 2D line-of-sight query for AI gatehouse/staircase navigation
 */
class PhysicsWorld {
public:
    void clear();
    void setTerrain(float (*height)(float, float), const Vec3& min,
                    const Vec3& max);
    void setMovableWall(const Aabb& box, bool enabled);

    void addWallBox(const Aabb& box);
    void addPropCollider(const Aabb& localBounds, const Mat4& transform);
    void separateAlongWalls(Vec3& a, float radiusA, float heightA,
                            Vec3& b, float radiusB, float heightB, float weightA) const;
    void addWallBox(const Vec3& minPt, const Vec3& maxPt);
    void addFloorBox(const Aabb& box);
    void addFloorBox(const Vec3& minPt, const Vec3& maxPt);
    void addRamp(const RampCollider& ramp);

    MoveResult moveCapsule(const Vec3& currentPos,
                           const Vec3& currentVel,
                           float radius,
                           float height,
                           float dt,
                           bool wasGrounded,
                           float gravity,
                           float stairStepSnapHeight) const;

    Vec3 moveAlongWalls(const Vec3& from, const Vec3& delta, float radius, float height,
                        float stepHeight, bool& hitWall) const;

    float sampleFloorHeight(float x, float z, float radius, float maxProbeY,
                            bool allowSafetyFloor = true) const;
    bool isPlayablePosition(const Vec3& position) const;
    bool hasAuthoredFooting(const Vec3& position) const;

    bool blocksProjectile(const Vec3& from, const Vec3& to, float radius) const;
    bool hasLineOfSightXZ(const Vec3& from, const Vec3& to, float probeY) const;

    static void resolveEntitySeparation(Vec3& posA, float radiusA,
                                        Vec3& posB, float radiusB,
                                        float weightA = 0.5f);

    const std::vector<Aabb>& getWallBoxes() const { return wallBoxes_; }
    const std::vector<Aabb>& getFloorBoxes() const { return floorBoxes_; }
    const std::vector<RampCollider>& getRamps() const { return ramps_; }

private:
    void resolveHorizontalCollisions(Vec3& pos,
                                     float radius,
                                     float height,
                                     float stepIgnoreHeight,
                                     bool& outHitWall) const;

    float findCeilingHeight(float x, float z, float radius, float minHeadY) const;

    float (*customHeight_)(float, float) = nullptr;
    Aabb customBounds_{};
    std::array<Aabb, 1> movableWall_{};
    bool movableWallEnabled_ = false;
    std::vector<Aabb> wallBoxes_;
    std::vector<Aabb> floorBoxes_;
    std::vector<RampCollider> ramps_;
};

}  // namespace psx
