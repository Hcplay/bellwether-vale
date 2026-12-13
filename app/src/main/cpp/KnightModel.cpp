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

    // Deep overlapping faulds, fluted breastplate and a ridged, visored helm.
    // Decorative pieces share a vertex-colour batch per bone.
    constexpr auto brass = packRgba8(221,151,66);
    constexpr auto pale = packRgba8(255,211,133);
    constexpr auto velvet = packRgba8(133,19,28);
    constexpr auto shadow = packRgba8(22,16,21);
    auto lathe = [](MeshData& mesh, std::vector<Vec2> profile, Vec3 size,
                    uint32_t color, Vec3 offset = {}) {
        MeshData part;
        MeshBuilder::addLatheProfile(part, profile, 16, kUvPlateMin,kUvPlateMax,color);
        mesh.append(part, Mat4::translation(offset)*Mat4::scale(size));
    };
    auto stud = [](MeshData& m, Vec3 pos, Vec3 scale, uint32_t color) {
        MeshData pearl;
        MeshBuilder::addDome(pearl,1,5,8,true,{}, {1,1},color);
        m.append(pearl,Mat4::translation(pos)*Mat4::scale(scale));
    };
    auto strip = [](MeshData& mesh, Vec3 a, Vec3 b, Vec3 c, Vec3 d, uint32_t color) {
        MeshBuilder::addQuad(mesh,a,b,c,d,Vec3::cross(b-a,d-a).normalized(),{},{0,1},{1,1},{1,0},color);
    };
    {
        MeshData m;
        for (int i=0; i<3; ++i) {
            float y = -.14f + .076f*i;
            float r = .245f - .019f*i;
            lathe(m,{{r,y},{r+.006f,y+.012f},{r-.028f,y+.102f}},{1,1,.76f},0xFFFFFFFFu);
        }
        boneMeshes_[BONE_PELVIS] = m.uploadToGpu();
    }
    {
        MeshData m, detail;
        lathe(m,{{.184f,-.026f},{.176f,.11f},{.234f,.22f},{.276f,.344f},
                 {.25f,.408f},{.128f,.49f},{.09f,.51f}}, {1,1,.79f},0xFFFFFFFFu);
        lathe(m,{{.152f,.42f},{.157f,.452f},{.136f,.52f},{.152f,.539f}},
              {1,1,1},0xFFFFFFFFu);
        for (float side : {-1.f,1.f}) {
            // Twin gilded chevrons follow the curved breastplate.
            for (int row=0;row<2;row++) {
                const float y=.19f+.061f*row;
                strip(detail,{0,y,-.207f},{0,y+.017f,-.208f},
                      {.19f*side,y+.134f,-.151f},{.19f*side,y+.106f,-.153f},brass);
            }
            stud(detail,{.175f*side,.411f,-.14f},{.052f,.051f,.033f},brass);
            stud(detail,{.175f*side,.411f,-.169f},{.023f,.023f,.012f},pale);
            for (int i=0;i<3;i++) {
                const float y=.072f*i;
                stud(detail,{.09f*side,.09f+y,-.149f-.026f*i},{.009f,.009f,.009f},pale);
            }
        }
        lathe(detail,{{.199f,-.021f},{.195f,.054f}},{1,1,.81f},shadow);
        stud(detail,{0,.02f,-.157f},{.056f,.056f,.024f},brass);
        lathe(detail,{{.236f,.422f},{.223f,.465f},{.15f,.505f}},{1,1,.87f},velvet);
        // Order of the Chime medallion
        lathe(detail,{{.064f,.281f},{.048f,.306f},{.038f,.362f},{.015f,.381f}},
              {1,1,.44f},pale,{0,0,-.224f});
        stud(detail,{0,.272f,-.225f},{.017f,.017f,.017f},brass);
        for (int i=0;i<10;i++) {
            float a=(i-5)*.2f,b=a+.2f;
            auto capePoint=[](float u,int row) {
                const float pleat=.035f*std::cos(5*kPi*u);
                return Vec3{u*(.23f+.066f*row), .432f-.49f*row-(row==2?.08f*std::cos(u*9):0),
                           .15f+.076f*row+pleat};
            };
            for (int j=0;j<2;j++)
                strip(detail,capePoint(a,j),capePoint(a,j+1),capePoint(b,j+1),capePoint(b,j),
                      i%2?velvet:packRgba8(91,13,24));
        }
        boneMeshes_[BONE_TORSO]=m.uploadToGpu();
        regalia_=detail.uploadToGpu();
    }
    {
        MeshData m, trim, eyes;
        lathe(m,{{.092f,-.02f},{.12f,.07f},{.138f,.14f},{.136f,.215f},
                 {.107f,.277f},{.055f,.313f},{.002f,.332f}},{1,1,1.09f},0xFFFFFFFFu);
        lathe(m,{{.079f,.012f},{.114f,.049f},{.142f,.136f}},
              {1,1,1.23f},0xFFFFFFFFu,{0,0,-.014f});
        lathe(trim,{{.145f,.133f},{.146f,.168f}},{1,1,1.2f},shadow,{0,0,-.014f});
        lathe(trim,{{.157f,.17f},{.145f,.194f},{.136f,.202f}},{1,1,1.25f},brass);
        for(float s : {-1.f,1.f}) {
            strip(eyes,{s*.014f,.138f,-.191f},{s*.014f,.153f,-.192f},
                  {s*.101f,.17f,-.151f},{s*.084f,.148f,-.165f},packRgba8(255,130,31));
            for (int i=0;i<3;++i) {
                const float x=.034f+i*.022f;
                MeshBuilder::addBoxUvRect(trim,{s*x,.082f,-.165f+i*.008f},
                    {.005f,.021f,.005f},{},{1,1},shadow);
            }
            stud(trim,{s*.14f,.168f,.0f},{.022f,.043f,.043f},brass);
            // Swept wing crests, mounted above each hinge.
            for(int i=0;i<3;i++) {
                const float lift=.455f-i*.053f;
                const float z=.014f+i*.041f;
                strip(trim,{s*.127f,.172f,z-.03f},{s*.148f,.219f,z-.038f},
                      {s*(.226f+i*.017f),lift,z+.093f},{s*.174f,.257f,z+.038f},
                      i%2?brass:pale);
            }
        }
        strip(trim,{-.015f,.053f,-.168f},{-.012f,.198f,-.195f},
              {.012f,.198f,-.195f},{.015f,.053f,-.168f},brass);
        stud(trim,{0,.244f,-.104f},{.022f,.104f,.064f},brass);
        boneMeshes_[BONE_HEAD]=m.uploadToGpu();
        crest_=trim.uploadToGpu();
        eyes_=eyes.uploadToGpu();
    }
    auto buildUpperArm = [&](float side) {
        MeshData m;
        buildLimbDownCylinder(m,.087f,.069f,.29f,kUvMailMin,kUvMailMax,10);
        for (int i=0;i<3;i++) {
            const float r=.12f+i*.017f;
            const float y=-.176f+i*.07f;
            lathe(m,{{r,y},{r+.008f,y+.018f},{r*.88f,y+.084f},
                     {r*.5f,y+.15f},{.015f,y+.183f}},
                  {1,1,1.09f},0xFFFFFFFFu,{side*.035f,0,0});
        }
        return m.uploadToGpu();
    };
    boneMeshes_[BONE_UPPER_ARM_L] = buildUpperArm(-1);
    boneMeshes_[BONE_UPPER_ARM_R] = buildUpperArm(1);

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
    regalia_.destroy();
    crest_.destroy();
    eyes_.destroy();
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
        batch.metallic = 0.60f;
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
    RenderBatch accents;
    accents.textureId = renderer.getTexture(TextureId::VertexColor);
    accents.doubleSided = true;
    accents.mesh = &regalia_;
    accents.model = boneMats[BONE_TORSO];
    accents.tint = tint;
    renderer.drawWorldBatch(accents);
    accents.mesh = &crest_;
    accents.model = boneMats[BONE_HEAD];
    accents.metallic = .28f;
    renderer.drawWorldBatch(accents);
    accents.mesh = &eyes_;
    accents.emission = 1.0f;
    renderer.drawWorldBatch(accents);
}

}  // namespace psx
