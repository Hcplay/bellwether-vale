#pragma once

#include <array>

#include "GameTypes.h"
#include "MeshBuilder.h"
#include "Renderer.h"

namespace psx {

enum KnightBone : int {
    BONE_PELVIS = 0,
    BONE_TORSO,
    BONE_HEAD,
    BONE_UPPER_ARM_L,
    BONE_FOREARM_L,
    BONE_UPPER_ARM_R,
    BONE_FOREARM_R,
    BONE_SWORD,
    BONE_THIGH_L,
    BONE_SHIN_L,
    BONE_FOOT_L,
    BONE_THIGH_R,
    BONE_SHIN_R,
    BONE_FOOT_R,
    BONE_COUNT
};

struct BonePose {
    Vec3 eulerYXZ;  // (yaw, pitch, roll) -> (rotY, rotX, rotZ) in radians
    Vec3 offset;    // Extra local translation offset (used on root Pelvis)
};

using KnightPose = std::array<BonePose, BONE_COUNT>;

/**
 * 14-bone hierarchical sculpted PSX Dark Knight mesh & animation evaluator.
 * Uses a generated armor atlas regions (steel plate, chainmail joints, segmented tassets/greaves)
 * and sword_steel.tga for the dark longsword.
 */
class KnightModel {
public:
    KnightModel() = default;
    ~KnightModel() = default;

    KnightModel(const KnightModel&) = delete;
    KnightModel& operator=(const KnightModel&) = delete;

    void build();
    void destroy();

    KnightPose evaluatePose(KnightAnimState state,
                            float stateTimeSec,
                            float stateDurationSec,
                            float runPhaseRad) const;

    void draw(Renderer& renderer,
              const Vec3& worldPos,
              float yawRad,
              const KnightPose& pose,
              const Vec4& tint = {1.0f, 1.0f, 1.0f, 1.0f}) const;

private:
    void computeBoneMatrices(const Vec3& worldPos,
                             float yawRad,
                             const KnightPose& pose,
                             std::array<Mat4, BONE_COUNT>& outWorld) const;

    std::array<GpuMesh, BONE_COUNT> boneMeshes_{};
    GpuMesh regalia_, crest_, eyes_;
    std::array<Vec3, BONE_COUNT> restOffsets_{};
    std::array<int, BONE_COUNT> parentBone_{};
    bool built_ = false;
};

}  // namespace psx
