#include "KnightModel.h"

#include <cmath>
#include <vector>

namespace psx {

namespace {

// OpenGL UV rectangles matching tools/generate_psx_textures.py -> knight_armor.tga
constexpr Vec2 kUvPlateMin{0.02f, 0.52f};
constexpr Vec2 kUvPlateMax{0.98f, 0.98f};

constexpr Vec2 kUvMailMin{0.02f, 0.02f};
constexpr Vec2 kUvMailMax{0.48f, 0.48f};

constexpr Vec2 kUvSegMin{0.52f, 0.02f};
constexpr Vec2 kUvSegMax{0.98f, 0.48f};

// UV rectangles matching sword_steel.tga
constexpr Vec2 kUvBladeMin{0.04f, 0.02f};
constexpr Vec2 kUvBladeMax{0.46f, 0.98f};

constexpr Vec2 kUvHiltMin{0.52f, 0.52f};
constexpr Vec2 kUvHiltMax{0.98f, 0.98f};

constexpr Vec2 kUvGripMin{0.52f, 0.27f};
constexpr Vec2 kUvGripMax{0.98f, 0.48f};

inline KnightPose makeZeroPose() {
    KnightPose p{};
    for (auto& b : p) {
        b.eulerYXZ = {0.0f, 0.0f, 0.0f};
        b.offset = {0.0f, 0.0f, 0.0f};
    }
    return p;
}

inline KnightPose lerpPose(const KnightPose& a, const KnightPose& b, float t) {
    const float ct = clampf(t, 0.0f, 1.0f);
    KnightPose out{};
    for (int i = 0; i < BONE_COUNT; ++i) {
        out[i].eulerYXZ = Vec3::lerp(a[i].eulerYXZ, b[i].eulerYXZ, ct);
        out[i].offset = Vec3::lerp(a[i].offset, b[i].offset, ct);
    }
    return out;
}

inline Mat4 rotationYXZ(const Vec3& euler) {
    // euler.x = rotY (yaw), euler.y = rotX (pitch), euler.z = rotZ (roll)
    return Mat4::rotationY(euler.x) * Mat4::rotationX(euler.y) * Mat4::rotationZ(euler.z);
}

void buildLimbDownCylinder(MeshData& out,
                           float rTop,
                           float rBot,
                           float length,
                           const Vec2& uvMin,
                           const Vec2& uvMax,
                           int radialSegs = 8) {
    std::vector<Vec2> prof = {
        {rBot, -length},
        {lerpf(rBot, rTop, 0.55f), -length * 0.45f},
        {rTop, 0.0f}
    };
    MeshBuilder::addLatheProfile(out, prof, radialSegs, uvMin, uvMax);
}

}  // namespace

void KnightModel::build() {
    destroy();

    parentBone_ = {{
        -1,                 // BONE_PELVIS
        BONE_PELVIS,        // BONE_TORSO
        BONE_TORSO,         // BONE_HEAD
        BONE_TORSO,         // BONE_UPPER_ARM_L
        BONE_UPPER_ARM_L,   // BONE_FOREARM_L
        BONE_TORSO,         // BONE_UPPER_ARM_R
        BONE_UPPER_ARM_R,   // BONE_FOREARM_R
        BONE_FOREARM_R,     // BONE_SWORD
        BONE_PELVIS,        // BONE_THIGH_L
        BONE_THIGH_L,       // BONE_SHIN_L
        BONE_SHIN_L,        // BONE_FOOT_L
        BONE_PELVIS,        // BONE_THIGH_R
        BONE_THIGH_R,       // BONE_SHIN_R
        BONE_SHIN_R         // BONE_FOOT_R
    }};

    restOffsets_ = {{
        {0.0f, 0.96f, 0.0f},     // BONE_PELVIS
        {0.0f, 0.08f, 0.0f},     // BONE_TORSO
        {0.0f, 0.49f, 0.0f},     // BONE_HEAD
        {-0.26f, 0.40f, 0.0f},   // BONE_UPPER_ARM_L
        {0.0f, -0.27f, 0.0f},    // BONE_FOREARM_L
        {0.26f, 0.40f, 0.0f},    // BONE_UPPER_ARM_R
        {0.0f, -0.27f, 0.0f},    // BONE_FOREARM_R
        {0.0f, -0.23f, -0.02f},  // BONE_SWORD
        {-0.115f, -0.02f, 0.0f}, // BONE_THIGH_L
        {0.0f, -0.43f, 0.0f},    // BONE_SHIN_L
        {0.0f, -0.42f, 0.0f},    // BONE_FOOT_L
        {0.115f, -0.02f, 0.0f},  // BONE_THIGH_R
        {0.0f, -0.43f, 0.0f},    // BONE_SHIN_R
        {0.0f, -0.42f, 0.0f}     // BONE_FOOT_R
    }};

    // 1. Pelvis (mail hip core + front armored fauld / codpiece + belt)
    {
        MeshData m;
        MeshData core;
        MeshBuilder::addCylinder(core, 0.135f, 0.155f, 0.17f, 8, 1, true, kUvMailMin, kUvMailMax, 0xFFFFFFFFu, true);
        m.append(core, Mat4::scale({1.16f, 1.0f, 0.85f}));
        MeshBuilder::addBoxUvRect(m, {0.0f, -0.02f, -0.105f}, {0.075f, 0.07f, 0.045f}, kUvSegMin, kUvSegMax);
        MeshBuilder::addBoxUvRect(m, {0.0f, 0.055f, 0.0f}, {0.175f, 0.028f, 0.138f}, kUvPlateMin, kUvPlateMax);
        boneMeshes_[BONE_PELVIS] = m.uploadToGpu();
    }

    // 2. Torso (broad sculpted steel cuirass + gorget collar + side tassets)
    {
        MeshData m;
        MeshData cuirass;
        std::vector<Vec2> prof = {
            {0.145f, 0.00f},
            {0.155f, 0.12f},
            {0.215f, 0.30f},
            {0.220f, 0.41f},
            {0.145f, 0.47f},
            {0.095f, 0.50f}
        };
        MeshBuilder::addLatheProfile(cuirass, prof, 10, kUvPlateMin, kUvPlateMax);
        m.append(cuirass, Mat4::scale({1.18f, 1.0f, 0.80f}));

        // Gorget neck ring
        MeshData gorget;
        MeshBuilder::addCylinder(gorget, 0.13f, 0.105f, 0.07f, 10, 1, false, kUvPlateMin, kUvPlateMax);
        m.append(gorget, Mat4::translation({0.0f, 0.46f, 0.0f}));

        // Segmented hip tasset flaps
        MeshData tasset;
        MeshBuilder::addBoxUvRect(tasset, {0.0f, 0.0f, 0.0f}, {0.095f, 0.11f, 0.022f}, kUvSegMin, kUvSegMax);
        m.append(tasset, Mat4::translation({-0.14f, -0.05f, -0.11f}) * Mat4::rotationZ(0.14f) * Mat4::rotationY(0.28f));
        m.append(tasset, Mat4::translation({+0.14f, -0.05f, -0.11f}) * Mat4::rotationZ(-0.14f) * Mat4::rotationY(-0.28f));

        boneMeshes_[BONE_TORSO] = m.uploadToGpu();
    }

    // 3. Head (dark mail neck + sallet/barbute steel helmet + dark T-visor)
    {
        MeshData m;
        MeshData neck;
        MeshBuilder::addCylinder(neck, 0.085f, 0.078f, 0.08f, 8, 1, true, kUvMailMin, kUvMailMax);
        m.append(neck, Mat4::translation({0.0f, 0.0f, 0.0f}));

        MeshData crown;
        MeshBuilder::addDome(crown, 0.122f, 5, 10, false, kUvPlateMin, kUvPlateMax);
        m.append(crown, Mat4::translation({0.0f, 0.13f, 0.0f}) * Mat4::scale({0.94f, 1.05f, 1.08f}));

        MeshData visor;
        MeshBuilder::addCylinder(visor, 0.108f, 0.122f, 0.11f, 10, 1, true, kUvPlateMin, kUvPlateMax);
        m.append(visor, Mat4::translation({0.0f, 0.04f, 0.0f}) * Mat4::scale({0.94f, 1.0f, 1.08f}));

        // Dark iron visor face slit
        MeshBuilder::addBoxUvRect(m, {0.0f, 0.10f, -0.122f}, {0.068f, 0.022f, 0.018f}, kUvMailMin, kUvMailMax);
        MeshBuilder::addBoxUvRect(m, {0.0f, 0.065f, -0.118f}, {0.018f, 0.036f, 0.018f}, kUvMailMin, kUvMailMax);

        boneMeshes_[BONE_HEAD] = m.uploadToGpu();
    }

    // 4 & 6. Upper Arms (pauldron dome + dark chainmail bicep + steel rerebrace)
    auto buildUpperArm = [&](float sideSign) -> GpuMesh {
        MeshData m;
        MeshData pauldron;
        MeshBuilder::addDome(pauldron, 0.115f, 4, 8, false, kUvPlateMin, kUvPlateMax);
        m.append(pauldron, Mat4::translation({sideSign * 0.02f, 0.01f, 0.0f}) *
                           Mat4::rotationZ(-sideSign * 0.28f) *
                           Mat4::scale({1.08f, 0.95f, 1.05f}));

        MeshData arm;
        buildLimbDownCylinder(arm, 0.072f, 0.060f, 0.27f, kUvMailMin, kUvMailMax, 8);
        m.append(arm);

        MeshData rerebrace;
        MeshBuilder::addCylinder(rerebrace, 0.066f, 0.074f, 0.15f, 8, 1, false, kUvSegMin, kUvSegMax);
        m.append(rerebrace, Mat4::translation({0.0f, -0.22f, 0.0f}));
        return m.uploadToGpu();
    };
    boneMeshes_[BONE_UPPER_ARM_L] = buildUpperArm(-1.0f);
    boneMeshes_[BONE_UPPER_ARM_R] = buildUpperArm(+1.0f);

    // 5 & 7. Forearms (elbow couter + tapered steel vambrace + dark iron gauntlet fist)
    auto buildForearm = [&]() -> GpuMesh {
        MeshData m;
        MeshData elbow;
        MeshBuilder::addDome(elbow, 0.062f, 4, 8, true, kUvPlateMin, kUvPlateMax);
        m.append(elbow);

        MeshData vambrace;
        buildLimbDownCylinder(vambrace, 0.062f, 0.048f, 0.22f, kUvSegMin, kUvSegMax, 8);
        m.append(vambrace);

        MeshData fist;
        MeshBuilder::addBoxUvRect(fist, {0.0f, -0.24f, -0.01f}, {0.044f, 0.052f, 0.052f}, kUvMailMin, kUvMailMax);
        m.append(fist);
        return m.uploadToGpu();
    };
    boneMeshes_[BONE_FOREARM_L] = buildForearm();
    boneMeshes_[BONE_FOREARM_R] = buildForearm();

    // 8. Knight Dark Longsword (points forward along local -Z from fist)
    {
        MeshData m;
        // Grip
        MeshData grip;
        MeshBuilder::addCylinder(grip, 0.019f, 0.021f, 0.22f, 6, 1, true, kUvGripMin, kUvGripMax, 0xFFFFFFFFu, true);
        m.append(grip, Mat4::rotationX(kHalfPi));
        // Pommel
        MeshData pommel;
        MeshBuilder::addDome(pommel, 0.032f, 4, 6, true, kUvHiltMin, kUvHiltMax);
        m.append(pommel, Mat4::translation({0.0f, 0.0f, 0.12f}) * Mat4::scale({1.0f, 0.9f, 1.25f}));
        // Crossguard
        MeshBuilder::addBoxUvRect(m, {0.0f, 0.0f, -0.115f}, {0.135f, 0.016f, 0.018f}, kUvHiltMin, kUvHiltMax);

        // Tapered double-edged blade along -Z (z from -0.13 to -1.16)
        const uint32_t darkSteel = packRgba8(130, 138, 134, 255);
        const float z0 = -0.13f;
        const float z1 = -1.16f;
        const float w0 = 0.038f;
        const float w1 = 0.005f;
        const float t0 = 0.012f;
        const float t1 = 0.003f;

        // Top ridge (+Y) and Bottom ridge (-Y) diamond bevels
        MeshBuilder::addQuad(m, {-w0, 0, z0}, {0, t0, z0}, {0, t1, z1}, {-w1, 0, z1},
                             {-0.4f, 0.9f, 0}, {kUvBladeMin.x, 0.02f}, {0.25f, 0.02f}, {0.25f, 0.98f}, {kUvBladeMin.x, 0.98f}, darkSteel);
        MeshBuilder::addQuad(m, {0, t0, z0}, {w0, 0, z0}, {w1, 0, z1}, {0, t1, z1},
                             {0.4f, 0.9f, 0}, {0.25f, 0.02f}, {kUvBladeMax.x, 0.02f}, {kUvBladeMax.x, 0.98f}, {0.25f, 0.98f}, darkSteel);
        MeshBuilder::addQuad(m, {0, -t0, z0}, {-w0, 0, z0}, {-w1, 0, z1}, {0, -t1, z1},
                             {-0.4f, -0.9f, 0}, {0.25f, 0.02f}, {kUvBladeMin.x, 0.02f}, {kUvBladeMin.x, 0.98f}, {0.25f, 0.98f}, darkSteel);
        MeshBuilder::addQuad(m, {w0, 0, z0}, {0, -t0, z0}, {0, -t1, z1}, {w1, 0, z1},
                             {0.4f, -0.9f, 0}, {kUvBladeMax.x, 0.02f}, {0.25f, 0.02f}, {0.25f, 0.98f}, {kUvBladeMax.x, 0.98f}, darkSteel);

        boneMeshes_[BONE_SWORD] = m.uploadToGpu();
    }

    // 9 & 12. Thighs (dark mail hip + segmented cuisse thigh plate)
    auto buildThigh = [&]() -> GpuMesh {
        MeshData m;
        MeshData upper;
        buildLimbDownCylinder(upper, 0.095f, 0.072f, 0.43f, kUvSegMin, kUvSegMax, 8);
        m.append(upper);

        MeshData hipJoint;
        MeshBuilder::addDome(hipJoint, 0.088f, 4, 8, true, kUvMailMin, kUvMailMax);
        m.append(hipJoint);
        return m.uploadToGpu();
    };
    boneMeshes_[BONE_THIGH_L] = buildThigh();
    boneMeshes_[BONE_THIGH_R] = buildThigh();

    // 10 & 13. Shins (steel poleyn kneecap + tapered greave)
    auto buildShin = [&]() -> GpuMesh {
        MeshData m;
        MeshData knee;
        MeshBuilder::addDome(knee, 0.076f, 4, 8, true, kUvPlateMin, kUvPlateMax);
        m.append(knee, Mat4::translation({0.0f, 0.0f, -0.015f}) * Mat4::scale({1.0f, 1.05f, 1.15f}));

        MeshData greave;
        buildLimbDownCylinder(greave, 0.074f, 0.052f, 0.42f, kUvSegMin, kUvSegMax, 8);
        m.append(greave);
        return m.uploadToGpu();
    };
    boneMeshes_[BONE_SHIN_L] = buildShin();
    boneMeshes_[BONE_SHIN_R] = buildShin();

    // 11 & 14. Sabaton Boots (dark iron armored foot pointing -Z)
    auto buildFoot = [&]() -> GpuMesh {
        MeshData m;
        MeshBuilder::addBoxUvRect(m, {0.0f, -0.045f, -0.055f}, {0.058f, 0.045f, 0.125f}, kUvMailMin, kUvMailMax);
        MeshBuilder::addBoxUvRect(m, {0.0f, -0.055f, -0.165f}, {0.042f, 0.032f, 0.045f}, kUvMailMin, kUvMailMax);
        return m.uploadToGpu();
    };
    boneMeshes_[BONE_FOOT_L] = buildFoot();
    boneMeshes_[BONE_FOOT_R] = buildFoot();

    built_ = true;
}

void KnightModel::destroy() {
    for (auto& mesh : boneMeshes_) {
        mesh.destroy();
    }
    built_ = false;
}

KnightPose KnightModel::evaluatePose(KnightAnimState state,
                                     float stateTimeSec,
                                     float stateDurationSec,
                                     float runPhaseRad) const {
    const float dur = (stateDurationSec > 1e-4f) ? stateDurationSec : 1.0f;
    const float t = clampf(stateTimeSec / dur, 0.0f, 1.0f);

    auto makeChasePose = [&](float phase) -> KnightPose {
        KnightPose p = makeZeroPose();
        const float s = std::sin(phase);
        const float c = std::cos(phase);
        const float strideBob = std::fabs(s) * 0.075f;

        // 32-degree aggressive forward lean (frame_04 & frame_07)
        p[BONE_PELVIS].offset = {0.0f, -0.05f + strideBob, 0.0f};
        p[BONE_PELVIS].eulerYXZ = {s * 0.10f, -0.14f, 0.0f};

        p[BONE_TORSO].eulerYXZ = {s * 0.16f, -0.44f, 0.0f};
        p[BONE_HEAD].eulerYXZ = {-s * 0.10f, +0.42f, 0.0f};  // Eyes locked forward on player

        // Right arm raised high overhead holding sword back ready to cleave
        p[BONE_UPPER_ARM_R].eulerYXZ = {-0.18f, +2.38f + s * 0.14f, +0.48f};
        p[BONE_FOREARM_R].eulerYXZ = {0.0f, +0.62f + c * 0.10f, -0.22f};
        p[BONE_SWORD].eulerYXZ = {0.0f, +0.34f, -0.18f};

        // Left arm pumping vigorously
        p[BONE_UPPER_ARM_L].eulerYXZ = {0.0f, +0.65f - s * 0.72f, -0.32f};
        p[BONE_FOREARM_L].eulerYXZ = {0.0f, +1.05f - c * 0.22f, +0.16f};

        // Deep knee bend & dramatic rear heel kick (frame_07.jpg)
        auto driveLeg = [&](int thighIdx, int shinIdx, int footIdx, float legS) {
            const float forwardAmp = (legS > 0.0f) ? (legS * 0.96f) : (legS * 0.72f);
            const float kneeBend = (legS < 0.0f)
                ? (-0.45f + legS * 1.05f)    // Rear heel kick up behind!
                : (-0.52f - legS * 0.25f);   // Forward knee drive
            p[thighIdx].eulerYXZ = {0.0f, forwardAmp, 0.0f};
            p[shinIdx].eulerYXZ = {0.0f, kneeBend, 0.0f};
            p[footIdx].eulerYXZ = {0.0f, -0.15f - legS * 0.22f, 0.0f};
        };
        driveLeg(BONE_THIGH_L, BONE_SHIN_L, BONE_FOOT_L, s);
        driveLeg(BONE_THIGH_R, BONE_SHIN_R, BONE_FOOT_R, -s);
        return p;
    };

    auto makeWindupPose = [&](float u) -> KnightPose {
        KnightPose p = makeZeroPose();
        const float e = smoothstepf(0.0f, 1.0f, u);
        p[BONE_PELVIS].offset = {0.0f, -0.04f, 0.0f};
        p[BONE_TORSO].eulerYXZ = {lerpf(0.05f, -0.36f, e), lerpf(-0.46f, -0.16f, e), 0.0f};
        p[BONE_HEAD].eulerYXZ = {lerpf(0.0f, 0.28f, e), +0.18f, 0.0f};

        p[BONE_UPPER_ARM_R].eulerYXZ = {lerpf(-0.18f, -0.32f, e), lerpf(2.38f, 2.75f, e), lerpf(0.48f, 0.35f, e)};
        p[BONE_FOREARM_R].eulerYXZ = {0.0f, lerpf(0.62f, 0.85f, e), -0.15f};
        p[BONE_SWORD].eulerYXZ = {0.0f, lerpf(0.34f, 0.45f, e), -0.12f};

        p[BONE_UPPER_ARM_L].eulerYXZ = {0.0f, +0.95f, -0.38f};
        p[BONE_FOREARM_L].eulerYXZ = {0.0f, +1.05f, +0.20f};

        p[BONE_THIGH_L].eulerYXZ = {0.0f, +0.42f, 0.0f};
        p[BONE_SHIN_L].eulerYXZ = {0.0f, -0.52f, 0.0f};
        p[BONE_THIGH_R].eulerYXZ = {0.0f, -0.32f, 0.0f};
        p[BONE_SHIN_R].eulerYXZ = {0.0f, -0.40f, 0.0f};
        return p;
    };

    auto makeSlashPose = [&](float u) -> KnightPose {
        KnightPose p = makeZeroPose();
        const float swing = smoothstepf(0.0f, 0.72f, u);
        p[BONE_PELVIS].offset = {0.0f, -0.09f, -0.08f * swing};
        p[BONE_TORSO].eulerYXZ = {lerpf(-0.36f, +0.48f, swing), lerpf(-0.16f, -0.72f, swing), 0.0f};
        p[BONE_HEAD].eulerYXZ = {lerpf(0.28f, -0.32f, swing), +0.48f, 0.0f};

        // Fierce overhead-to-diagonal cleave straight through target
        p[BONE_UPPER_ARM_R].eulerYXZ = {lerpf(-0.32f, +0.45f, swing), lerpf(2.75f, 0.42f, swing), lerpf(0.35f, 0.14f, swing)};
        p[BONE_FOREARM_R].eulerYXZ = {0.0f, lerpf(0.85f, 0.18f, swing), -0.05f};
        p[BONE_SWORD].eulerYXZ = {0.0f, lerpf(0.45f, -0.18f, swing), 0.0f};

        p[BONE_UPPER_ARM_L].eulerYXZ = {0.0f, lerpf(0.95f, -0.45f, swing), -0.45f};
        p[BONE_FOREARM_L].eulerYXZ = {0.0f, +0.90f, +0.20f};

        p[BONE_THIGH_L].eulerYXZ = {0.0f, +0.62f, 0.0f};
        p[BONE_SHIN_L].eulerYXZ = {0.0f, -0.78f, 0.0f};
        p[BONE_THIGH_R].eulerYXZ = {0.0f, -0.52f, 0.0f};
        p[BONE_SHIN_R].eulerYXZ = {0.0f, -0.45f, 0.0f};
        return p;
    };

    switch (state) {
        case KNIGHT_IDLE: {
            KnightPose p = makeZeroPose();
            const float breath = std::sin(stateTimeSec * 2.2f);
            p[BONE_PELVIS].offset = {0.0f, -0.02f + breath * 0.012f, 0.0f};
            p[BONE_TORSO].eulerYXZ = {0.08f, -0.16f + breath * 0.03f, 0.0f};
            p[BONE_HEAD].eulerYXZ = {-0.08f, +0.16f, 0.0f};

            p[BONE_UPPER_ARM_R].eulerYXZ = {-0.15f, +2.05f + breath * 0.05f, +0.44f};
            p[BONE_FOREARM_R].eulerYXZ = {0.0f, +0.68f, -0.18f};
            p[BONE_SWORD].eulerYXZ = {0.0f, +0.26f, -0.12f};

            p[BONE_UPPER_ARM_L].eulerYXZ = {0.0f, +0.35f, -0.26f};
            p[BONE_FOREARM_L].eulerYXZ = {0.0f, +0.75f, +0.15f};

            p[BONE_THIGH_L].eulerYXZ = {0.0f, +0.22f, -0.08f};
            p[BONE_SHIN_L].eulerYXZ = {0.0f, -0.28f, 0.0f};
            p[BONE_THIGH_R].eulerYXZ = {0.0f, -0.18f, +0.08f};
            p[BONE_SHIN_R].eulerYXZ = {0.0f, -0.22f, 0.0f};
            return p;
        }

        case KNIGHT_CHASE: {
            return makeChasePose(runPhaseRad);
        }

        case KNIGHT_STRAFE: {
            KnightPose p = makeChasePose(runPhaseRad * 0.72f);
            p[BONE_TORSO].eulerYXZ.y = -0.28f;
            p[BONE_UPPER_ARM_R].eulerYXZ.y = 1.95f;
            return p;
        }

        case KNIGHT_WINDUP: {
            KnightPose chase = makeChasePose(runPhaseRad);
            KnightPose wind = makeWindupPose(t);
            const float blend = smoothstepf(0.0f, 0.25f, t);
            return lerpPose(chase, wind, blend);
        }

        case KNIGHT_SLASH: {
            return makeSlashPose(t);
        }

        case KNIGHT_RECOVER: {
            KnightPose endSlash = makeSlashPose(1.0f);
            KnightPose ready = makeChasePose(runPhaseRad);
            return lerpPose(endSlash, ready, smoothstepf(0.0f, 1.0f, t));
        }

        case KNIGHT_STAGGER: {
            // Dramatic recoil backward & stunned hunch (matches frame_14.jpg)
            KnightPose p = makeZeroPose();
            const float snap = smoothstepf(0.0f, 0.16f, t);
            const float settle = smoothstepf(0.65f, 1.0f, t);
            const float recoil = snap * (1.0f - settle * 0.6f);

            p[BONE_PELVIS].offset = {0.0f, -0.08f * recoil, +0.06f * recoil};
            p[BONE_TORSO].eulerYXZ = {+0.52f * recoil, -0.35f + 0.45f * recoil, +0.16f * recoil};
            p[BONE_HEAD].eulerYXZ = {-0.30f * recoil, +0.38f * recoil, 0.0f};

            p[BONE_UPPER_ARM_R].eulerYXZ = {-0.25f, lerpf(1.4f, 0.85f, recoil), +0.62f};
            p[BONE_FOREARM_R].eulerYXZ = {0.0f, +0.55f, 0.0f};
            p[BONE_SWORD].eulerYXZ = {0.0f, -0.25f, +0.25f};

            p[BONE_UPPER_ARM_L].eulerYXZ = {0.0f, -0.25f, -0.58f};
            p[BONE_FOREARM_L].eulerYXZ = {0.0f, +0.92f, +0.22f};

            p[BONE_THIGH_L].eulerYXZ = {0.0f, +0.42f, -0.08f};
            p[BONE_SHIN_L].eulerYXZ = {0.0f, -0.58f, 0.0f};
            p[BONE_THIGH_R].eulerYXZ = {0.0f, -0.35f, +0.08f};
            p[BONE_SHIN_R].eulerYXZ = {0.0f, -0.42f, 0.0f};
            return p;
        }

        case KNIGHT_DEAD: {
            // Dramatic knee-buckle collapse onto the stone floor
            KnightPose p = makeZeroPose();
            const float kneeStage = smoothstepf(0.0f, 0.45f, t);
            const float fallStage = smoothstepf(0.30f, 1.0f, t);

            p[BONE_PELVIS].offset = {0.0f, lerpf(-0.04f, -0.82f, fallStage), 0.0f};
            p[BONE_PELVIS].eulerYXZ = {0.15f * fallStage, -1.42f * fallStage, +0.22f * fallStage};
            p[BONE_TORSO].eulerYXZ = {+0.12f * fallStage, -0.22f * kneeStage, 0.0f};
            p[BONE_HEAD].eulerYXZ = {0.0f, +0.25f * fallStage, 0.0f};

            p[BONE_UPPER_ARM_R].eulerYXZ = {0.0f, lerpf(1.1f, 0.35f, fallStage), +0.65f * fallStage};
            p[BONE_FOREARM_R].eulerYXZ = {0.0f, +0.45f, 0.0f};
            p[BONE_SWORD].eulerYXZ = {0.0f, -0.30f, 0.0f};

            p[BONE_UPPER_ARM_L].eulerYXZ = {0.0f, +0.40f, -0.72f * fallStage};
            p[BONE_FOREARM_L].eulerYXZ = {0.0f, +0.60f, 0.0f};

            p[BONE_THIGH_L].eulerYXZ = {0.0f, +0.85f * kneeStage, -0.10f};
            p[BONE_SHIN_L].eulerYXZ = {0.0f, -1.55f * kneeStage, 0.0f};
            p[BONE_THIGH_R].eulerYXZ = {0.0f, +0.55f * kneeStage, +0.10f};
            p[BONE_SHIN_R].eulerYXZ = {0.0f, -1.35f * kneeStage, 0.0f};
            return p;
        }
    }
    return makeZeroPose();
}

void KnightModel::computeBoneMatrices(const Vec3& worldPos,
                                      float yawRad,
                                      const KnightPose& pose,
                                      std::array<Mat4, BONE_COUNT>& outWorld) const {
    const Mat4 rootMat = Mat4::translation(worldPos) * Mat4::rotationY(yawRad);

    for (int i = 0; i < BONE_COUNT; ++i) {
        const Mat4 local = Mat4::translation(restOffsets_[i] + pose[i].offset) *
                           rotationYXZ(pose[i].eulerYXZ);
        if (parentBone_[i] < 0) {
            outWorld[i] = rootMat * local;
        } else {
            outWorld[i] = outWorld[parentBone_[i]] * local;
        }
    }
}

void KnightModel::draw(Renderer& renderer,
                       const Vec3& worldPos,
                       float yawRad,
                       const KnightPose& pose,
                       const Vec4& tint) const {
    if (!built_) return;

    std::array<Mat4, BONE_COUNT> boneMats{};
    computeBoneMatrices(worldPos, yawRad, pose, boneMats);

    const GLuint armorTex = renderer.getTexture(TextureId::KnightArmor);
    const GLuint swordTex = renderer.getTexture(TextureId::SwordSteel);

    for (int i = 0; i < BONE_COUNT; ++i) {
        if (!boneMeshes_[i].isValid()) continue;

        RenderBatch batch;
        batch.mesh = &boneMeshes_[i];
        batch.model = boneMats[i];
        batch.tint = tint;
        batch.metallic = 0.86f;
        batch.specPower = 26.0f;

        if (i == BONE_SWORD) {
            batch.textureId = swordTex;
            batch.tint = {
                0.42f * tint.x,
                0.46f * tint.y,
                0.44f * tint.z,
                tint.w
            };
            batch.metallic = 0.92f;
            batch.specPower = 36.0f;
        } else {
            batch.textureId = armorTex;
        }
        renderer.drawWorldBatch(batch);
    }
}

}  // namespace psx
