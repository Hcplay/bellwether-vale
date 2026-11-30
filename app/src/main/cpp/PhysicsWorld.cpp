#include "PhysicsWorld.h"
#include "Terrain.h"

#include <cmath>

namespace psx {

namespace {

constexpr int kXzSolverIterations = 4;
constexpr float kMinFloorY = -4.0f;
constexpr float kArenaSafetyFloorY = 0.0f;

inline bool segmentIntersectsAabbXZ(float ax, float az,
                                    float bx, float bz,
                                    const Aabb& box) {
    float tMin = 0.0f;
    float tMax = 1.0f;
    const float dx = bx - ax;
    const float dz = bz - az;

    auto clipAxis = [&](float p, float q) -> bool {
        if (std::fabs(p) < 1e-6f) {
            return q >= 0.0f;
        }
        const float r = q / p;
        if (p < 0.0f) {
            if (r > tMax) return false;
            if (r > tMin) tMin = r;
        } else {
            if (r < tMin) return false;
            if (r < tMax) tMax = r;
        }
        return true;
    };

    if (!clipAxis(-dx, ax - box.min.x)) return false;
    if (!clipAxis(dx, box.max.x - ax)) return false;
    if (!clipAxis(-dz, az - box.min.z)) return false;
    if (!clipAxis(dz, box.max.z - az)) return false;
    return tMin <= tMax;
}

}  // namespace

void PhysicsWorld::clear() {
    wallBoxes_.clear();
    floorBoxes_.clear();
    customHeight_ = nullptr;
    movableWallEnabled_ = false;
    ramps_.clear();
}

void PhysicsWorld::addWallBox(const Aabb& box) {
    wallBoxes_.push_back(box);
}

void PhysicsWorld::addWallBox(const Vec3& minPt, const Vec3& maxPt) {
    wallBoxes_.push_back({minPt, maxPt});
}

void PhysicsWorld::addPropCollider(const Aabb& bounds, const Mat4& transform) {
    const Vec3 dimensions = bounds.max - bounds.min;
    const bool alongX = dimensions.x >= dimensions.z;
    // Short overlapping boxes follow thin rotated fences, benches, and logs.
    const float length = std::max(dimensions.x, dimensions.z);
    const float width = std::max(0.02f, std::min(dimensions.x, dimensions.z));
    const int slices = std::max(1, std::min(6, static_cast<int>(std::ceil(length / width * 0.5f))));
    for (int slice = 0; slice < slices; ++slice) {
        Vec3 lo = bounds.min;
        Vec3 hi = bounds.max;
        if (alongX) {
            lo.x += dimensions.x * slice / slices;
            hi.x = bounds.min.x + dimensions.x * (slice + 1) / slices;
        } else {
            lo.z += dimensions.z * slice / slices;
            hi.z = bounds.min.z + dimensions.z * (slice + 1) / slices;
        }
        Aabb world{transform.transformPoint(lo), transform.transformPoint(lo)};
        for (float x : {lo.x, hi.x}) {
            for (float y : {lo.y, hi.y}) {
                for (float z : {lo.z, hi.z}) {
                    const Vec3 p = transform.transformPoint({x, y, z});
                    world.min = {std::min(world.min.x, p.x), std::min(world.min.y, p.y), std::min(world.min.z, p.z)};
                    world.max = {std::max(world.max.x, p.x), std::max(world.max.y, p.y), std::max(world.max.z, p.z)};
                }
            }
        }
        world.min.y -= 0.07f;
        addWallBox(world);
    }
}

void PhysicsWorld::addFloorBox(const Aabb& box) {
    floorBoxes_.push_back(box);
}

void PhysicsWorld::addFloorBox(const Vec3& minPt, const Vec3& maxPt) {
    floorBoxes_.push_back({minPt, maxPt});
}

void PhysicsWorld::addRamp(const RampCollider& ramp) {
    ramps_.push_back(ramp);
}

void PhysicsWorld::setTerrain(float (*height)(float, float), const Vec3& min,
                              const Vec3& max) {
    customHeight_ = height;
    customBounds_ = {min, max};
}

void PhysicsWorld::setMovableWall(const Aabb& box, bool enabled) {
    movableWall_[0] = box;
    movableWallEnabled_ = enabled;
}

float PhysicsWorld::sampleFloorHeight(float x, float z, float radius, float maxProbeY,
                                      bool allowSafetyFloor) const {
    float bestY = kMinFloorY;
    const float probeR = radius * 0.65f;

    for (const RampCollider& ramp : ramps_) {
        if (x >= ramp.minX - probeR && x <= ramp.maxX + probeR &&
            z >= ramp.minZ - probeR && z <= ramp.maxZ + probeR) {
            const float clampedZ = clampf(z, ramp.minZ, ramp.maxZ);
            const float ry = ramp.sampleY(clampedZ);
            if (ry <= maxProbeY && ry > bestY) {
                bestY = ry;
            }
        }
    }

    for (const Aabb& floor : floorBoxes_) {
        if (x >= floor.min.x - probeR && x <= floor.max.x + probeR &&
            z >= floor.min.z - probeR && z <= floor.max.z + probeR) {
            if (floor.max.y <= maxProbeY && floor.max.y > bestY) {
                bestY = floor.max.y;
            }
        }
    }

    const auto solidTop = [&](const Aabb& box) {
        if (x >= box.min.x && x <= box.max.x && z >= box.min.z && z <= box.max.z &&
            box.max.y <= maxProbeY) {
            bestY = std::max(bestY, box.max.y);
        }
    };
    for (const auto& wall : wallBoxes_) solidTop(wall);
    if (movableWallEnabled_) solidTop(movableWall_[0]);

    if (customHeight_) return std::max(bestY, customHeight_(x, z));

    if (z <= Terrain::kMaxZ) {
        const float th = Terrain::sampleHeight(x, z);
        if (th > bestY) {
            bestY = th;
        }
    } else if (allowSafetyFloor && bestY < kArenaSafetyFloorY) {
        bestY = kArenaSafetyFloorY;
    }
    return bestY;
}

float PhysicsWorld::findCeilingHeight(float x, float z, float radius, float minHeadY) const {
    float bestCeiling = 1000.0f;
    const float probeR = radius * 0.75f;

    const auto checkUnderside = [&](const Aabb& wall) {
        if (x + probeR > wall.min.x && x - probeR < wall.max.x &&
            z + probeR > wall.min.z && z - probeR < wall.max.z) {
            if (wall.min.y >= minHeadY - 0.15f && wall.min.y < bestCeiling) {
                bestCeiling = wall.min.y;
            }
        }
    };
    for (const auto& wall : wallBoxes_) checkUnderside(wall);
    for (const auto& floor : floorBoxes_) checkUnderside(floor);
    if (movableWallEnabled_) checkUnderside(movableWall_[0]);
    return bestCeiling;
}

void PhysicsWorld::resolveHorizontalCollisions(Vec3& pos,
                                               float radius,
                                               float height,
                                               float stepIgnoreHeight,
                                               bool& outHitWall) const {
    const float yMin = pos.y + stepIgnoreHeight;
    const float yMax = pos.y + height - 0.05f;
    const float rSq = radius * radius;

    auto pushOutFromBoxes = [&](const auto& boxes, bool markWall) {
        for (const Aabb& box : boxes) {
            if (box.max.y <= yMin || box.min.y >= yMax) {
                continue;
            }

            const float qx = clampf(pos.x, box.min.x, box.max.x);
            const float qz = clampf(pos.z, box.min.z, box.max.z);
            const float dx = pos.x - qx;
            const float dz = pos.z - qz;
            const float distSq = dx * dx + dz * dz;

            if (distSq >= rSq) {
                continue;
            }

            if (markWall) {
                outHitWall = true;
            }

            if (distSq > 1e-8f) {
                const float dist = std::sqrt(distSq);
                const float pen = radius - dist;
                pos.x += (dx / dist) * pen;
                pos.z += (dz / dist) * pen;
            } else {
                // Center is inside AABB XZ bounds: push out along nearest face
                const float leftPen = pos.x - box.min.x;
                const float rightPen = box.max.x - pos.x;
                const float backPen = pos.z - box.min.z;
                const float frontPen = box.max.z - pos.z;

                float minPen = leftPen;
                int axis = 0;
                if (rightPen < minPen) { minPen = rightPen; axis = 1; }
                if (backPen < minPen)  { minPen = backPen;  axis = 2; }
                if (frontPen < minPen) { minPen = frontPen; axis = 3; }

                switch (axis) {
                    case 0: pos.x = box.min.x - radius; break;
                    case 1: pos.x = box.max.x + radius; break;
                    case 2: pos.z = box.min.z - radius; break;
                    default: pos.z = box.max.z + radius; break;
                }
            }
        }
    };

    for (int iter = 0; iter < kXzSolverIterations; ++iter) {
        pushOutFromBoxes(wallBoxes_, true);
        if (movableWallEnabled_) pushOutFromBoxes(movableWall_, true);
        pushOutFromBoxes(floorBoxes_, false);
    }
}

bool PhysicsWorld::hasAuthoredFooting(const Vec3& position) const {
    const float support = sampleFloorHeight(position.x, position.z, 0.30f, position.y + 0.19f, false);
    return support > kMinFloorY && std::fabs(position.y - support) <= 0.19f;
}

bool PhysicsWorld::isPlayablePosition(const Vec3& p) const {
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) ||
        p.y < -9.0f || p.y > 100.0f) return false;

    if (customHeight_) {
        return p.x >= customBounds_.min.x - 0.08f && p.x <= customBounds_.max.x + 0.08f &&
               p.z >= customBounds_.min.z - 0.08f && p.z <= customBounds_.max.z + 0.08f &&
               p.y >= customHeight_(p.x, p.z) - 0.85f;
    }
    if (p.z <= Terrain::kMaxZ) {
        return p.x >= Terrain::kMinX && p.x <= Terrain::kMaxX && p.z >= Terrain::kMinZ &&
               p.y >= Terrain::sampleHeight(p.x, p.z) - 0.85f;
    }

    // The arena has a physics-only safety floor under the bridge and gatehouse.
    return std::fabs(p.x) <= 13.25f && p.z <= 18.3f &&
           (p.y > kArenaSafetyFloorY + 0.08f || hasAuthoredFooting(p));
}

Vec3 PhysicsWorld::moveAlongWalls(const Vec3& from, const Vec3& delta, float radius, float height,
                                 float stepHeight, bool& hitWall) const {
    Vec3 position = from;
    // Keep each move below half a capsule radius so even a thin barrier cannot be skipped.
    const float length = std::hypot(delta.x, delta.z);
    const int count = std::max(1, static_cast<int>(std::ceil(length / std::max(0.015f, radius * 0.42f))));
    const float dx = delta.x / static_cast<float>(count);
    const float dz = delta.z / static_cast<float>(count);
    for (int i = 0; i < count; ++i) {
        position.x += dx;
        position.z += dz;

        const float minX = customHeight_ ? customBounds_.min.x
                            : (position.z > Terrain::kMaxZ ? -12.6f : Terrain::kMinX + 4.0f);
        const float maxX = customHeight_ ? customBounds_.max.x
                            : (position.z > Terrain::kMaxZ ? 12.6f : Terrain::kMaxX - 4.0f);
        const float minZ = customHeight_ ? customBounds_.min.z : Terrain::kMinZ + 4.0f;
        const float maxZ = customHeight_ ? customBounds_.max.z : 17.6f;
        position.x = clampf(position.x, minX, maxX);
        position.z = clampf(position.z, minZ, maxZ);
        resolveHorizontalCollisions(position, radius, height, stepHeight, hitWall);
    }
    return position;
}

MoveResult PhysicsWorld::moveCapsule(const Vec3& currentPos,
                                     const Vec3& currentVel,
                                     float radius,
                                     float height,
                                     float dt,
                                     bool wasGrounded,
                                     float gravity,
                                     float stairStepSnapHeight) const {
    MoveResult result;
    result.position = currentPos;
    result.velocity = currentVel;

    const float stepIgnore = wasGrounded ? stairStepSnapHeight : 0.12f;
    result.position = moveAlongWalls(currentPos, currentVel * dt, radius, height,
                                     stepIgnore, result.hitWall);

    // 2. Vertical resolution (smooth stair snap + jump gravity)
    const float maxProbeY = result.position.y + stairStepSnapHeight + 0.08f;
    const float supportY = sampleFloorHeight(result.position.x, result.position.z, radius, maxProbeY);

    if (wasGrounded && result.velocity.y <= 0.01f) {
        const float deltaY = supportY - result.position.y;
        if (deltaY >= -stairStepSnapHeight && deltaY <= stairStepSnapHeight + 0.05f) {
            result.position.y = supportY;
            result.velocity.y = 0.0f;
            result.grounded = true;
        } else if (result.position.y <= supportY + 0.02f) {
            result.position.y = supportY;
            result.velocity.y = 0.0f;
            result.grounded = true;
        } else {
            // Stepped off a ledge (e.g. jump or drop)
            result.velocity.y -= gravity * dt;
            result.position.y += result.velocity.y * dt;
            if (result.position.y <= supportY) {
                result.position.y = supportY;
                result.velocity.y = 0.0f;
                result.grounded = true;
                result.justLanded = true;
            }
        }
    } else {
        result.velocity.y -= gravity * dt;
        result.position.y += result.velocity.y * dt;

        // Ceiling bump check (gatehouse archway soffit)
        if (result.velocity.y > 0.0f) {
            const float ceilY = findCeilingHeight(result.position.x, result.position.z,
                                                  radius, currentPos.y + height);
            if (result.position.y + height > ceilY) {
                result.position.y = ceilY - height;
                result.velocity.y = 0.0f;
            }
        }

        if (result.velocity.y <= 0.0f && result.position.y <= supportY + 0.01f) {
            result.position.y = supportY;
            result.velocity.y = 0.0f;
            result.grounded = true;
            result.justLanded = !wasGrounded;
        }
    }

    // 3. Final safety clamp: player can never fall below continuous terrain or courtyard floor
    const float minGroundY = customHeight_ ? customHeight_(result.position.x, result.position.z)
                                 : (result.position.z <= Terrain::kMaxZ)
                                 ? Terrain::sampleHeight(result.position.x, result.position.z)
                                 : kArenaSafetyFloorY;
    if (result.position.y < minGroundY) {
        result.position.y = minGroundY;
        result.velocity.y = std::max(0.0f, result.velocity.y);
        result.grounded = true;
    }

    return result;
}

bool PhysicsWorld::blocksProjectile(const Vec3& from, const Vec3& to, float radius) const {
    const Vec3 direction = to - from;
    const auto blocks = [&](const Aabb& box) {
        float first = 0.0f;
        float last = 1.0f;
        const auto crossSlab = [&](float origin, float delta, float lo, float hi) {
            lo -= radius;
            hi += radius;
            if (std::fabs(delta) < 0.00001f) return origin >= lo && origin <= hi;
            const float a = (lo - origin) / delta;
            const float b = (hi - origin) / delta;
            first = std::max(first, std::min(a, b));
            last = std::min(last, std::max(a, b));
            return last >= first;
        };
        return crossSlab(from.x, direction.x, box.min.x, box.max.x) &&
               crossSlab(from.y, direction.y, box.min.y, box.max.y) &&
               crossSlab(from.z, direction.z, box.min.z, box.max.z);
    };
    return std::any_of(wallBoxes_.begin(), wallBoxes_.end(), blocks) ||
           std::any_of(floorBoxes_.begin(), floorBoxes_.end(), blocks) ||
           (movableWallEnabled_ && blocks(movableWall_[0]));
}

bool PhysicsWorld::hasLineOfSightXZ(const Vec3& from, const Vec3& to, float probeY) const {
    const float yMin = probeY + 0.25f;
    const float yMax = probeY + 1.65f;

    for (const Aabb& wall : wallBoxes_) {
        if (wall.max.y <= yMin || wall.min.y >= yMax) {
            continue;
        }
        if (segmentIntersectsAabbXZ(from.x, from.z, to.x, to.z, wall)) {
            return false;
        }
    }
    return !movableWallEnabled_ || movableWall_[0].max.y <= yMin ||
           movableWall_[0].min.y >= yMax ||
           !segmentIntersectsAabbXZ(from.x, from.z, to.x, to.z, movableWall_[0]);
}

void PhysicsWorld::separateAlongWalls(Vec3& a, float radiusA, float heightA,
                                      Vec3& b, float radiusB, float heightB, float weightA) const {
    Vec3 targetA = a;
    Vec3 targetB = b;
    resolveEntitySeparation(targetA, radiusA, targetB, radiusB, weightA);
    bool hitWall = false;
    if ((targetA - a).lengthSq() > 1e-8f) {
        a = moveAlongWalls(a, targetA - a, radiusA, heightA, 0.08f, hitWall);
    }
    if ((targetB - b).lengthSq() > 1e-8f) {
        b = moveAlongWalls(b, targetB - b, radiusB, heightB, 0.08f, hitWall);
    }
}

void PhysicsWorld::resolveEntitySeparation(Vec3& posA, float radiusA,
                                           Vec3& posB, float radiusB,
                                           float weightA) {
    // Only separate entities sharing roughly the same vertical tier
    if (std::fabs(posA.y - posB.y) > 1.75f) {
        return;
    }

    const float dx = posA.x - posB.x;
    const float dz = posA.z - posB.z;
    const float minDist = radiusA + radiusB;
    const float distSq = dx * dx + dz * dz;

    if (distSq >= minDist * minDist) {
        return;
    }

    float nx = 1.0f;
    float nz = 0.0f;
    float dist = 0.0f;
    if (distSq > 1e-6f) {
        dist = std::sqrt(distSq);
        nx = dx / dist;
        nz = dz / dist;
    }

    const float overlap = minDist - dist;
    const float wA = clampf(weightA, 0.0f, 1.0f);
    const float wB = 1.0f - wA;

    posA.x += nx * overlap * wA;
    posA.z += nz * overlap * wA;
    posB.x -= nx * overlap * wB;
    posB.z -= nz * overlap * wB;
}

}  // namespace psx
