#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace psx {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kHalfPi = 1.57079632679489661923f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kRadToDeg = 180.0f / kPi;
constexpr int kHudFloatCount = 55;

inline float clampf(float v, float lo, float hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

inline float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

inline float smoothstepf(float edge0, float edge1, float x) {
    float t = clampf((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float samplePoseTime(float seconds, float fps = 12.0f) {
    return std::floor(seconds * fps) / fps;
}

inline float wrapAngleRad(float a) {
    if (!std::isfinite(a)) return 0;
    return std::fabs(a) <= kPi ? a : std::remainder(a, kTwoPi);
}

inline float moveTowardsAngle(float current, float target, float maxDelta) {
    float diff = wrapAngleRad(target - current);
    if (std::fabs(diff) <= maxDelta) return target;
    return wrapAngleRad(current + (diff > 0.0f ? maxDelta : -maxDelta));
}

// ============================================================================
// Vector Math
// ============================================================================

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    constexpr Vec2() = default;
    constexpr Vec2(float x_, float y_) : x(x_), y(y_) {}

    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
};

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    constexpr Vec3() = default;
    constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator/(float s) const {
        float inv = 1.0f / s;
        return {x * inv, y * inv, z * inv};
    }

    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }

    float lengthSq() const { return x * x + y * y + z * z; }
    float length() const { return std::sqrt(lengthSq()); }

    Vec3 normalized() const {
        float lenSq = lengthSq();
        if (lenSq < 1e-10f) return {0.0f, 0.0f, 0.0f};
        return *this * (1.0f / std::sqrt(lenSq));
    }

    static float dot(const Vec3& a, const Vec3& b) {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    static Vec3 cross(const Vec3& a, const Vec3& b) {
        return {
            a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x
        };
    }

    static Vec3 lerp(const Vec3& a, const Vec3& b, float t) {
        return a + (b - a) * t;
    }
};

struct Vec4 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 0.0f;

    constexpr Vec4() = default;
    constexpr Vec4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
    constexpr Vec4(const Vec3& v, float w_) : x(v.x), y(v.y), z(v.z), w(w_) {}
};

// ============================================================================
// Column-Major 4x4 Matrix (OpenGL ES 3.0 Layout: m[col * 4 + row])
// ============================================================================

struct Mat4 {
    float m[16] = {
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };

    static Mat4 identity() {
        return Mat4{};
    }

    static Mat4 translation(const Vec3& t) {
        Mat4 r;
        r.m[12] = t.x;
        r.m[13] = t.y;
        r.m[14] = t.z;
        return r;
    }

    static Mat4 scale(const Vec3& s) {
        Mat4 r;
        r.m[0] = s.x;
        r.m[5] = s.y;
        r.m[10] = s.z;
        return r;
    }

    static Mat4 rotationX(float rad) {
        Mat4 r;
        float c = std::cos(rad);
        float s = std::sin(rad);
        r.m[5] = c;  r.m[9]  = -s;
        r.m[6] = s;  r.m[10] = c;
        return r;
    }

    static Mat4 rotationY(float rad) {
        Mat4 r;
        float c = std::cos(rad);
        float s = std::sin(rad);
        r.m[0] = c;  r.m[8]  = s;
        r.m[2] = -s; r.m[10] = c;
        return r;
    }

    static Mat4 rotationZ(float rad) {
        Mat4 r;
        float c = std::cos(rad);
        float s = std::sin(rad);
        r.m[0] = c;  r.m[4] = -s;
        r.m[1] = s;  r.m[5] = c;
        return r;
    }

    static Mat4 perspective(float fovYRad, float aspect, float nearZ, float farZ) {
        Mat4 r{};
        for (int i = 0; i < 16; ++i) r.m[i] = 0.0f;
        float f = 1.0f / std::tan(fovYRad * 0.5f);
        r.m[0] = f / (aspect > 1e-4f ? aspect : 1.0f);
        r.m[5] = f;
        r.m[10] = (farZ + nearZ) / (nearZ - farZ);
        r.m[11] = -1.0f;
        r.m[14] = (2.0f * farZ * nearZ) / (nearZ - farZ);
        return r;
    }

    static Mat4 lookAt(const Vec3& eye, const Vec3& target, const Vec3& up) {
        Vec3 f = (target - eye).normalized();
        Vec3 s = Vec3::cross(f, up).normalized();
        Vec3 u = Vec3::cross(s, f);

        Mat4 r;
        r.m[0] = s.x;  r.m[4] = s.y;  r.m[8]  = s.z;  r.m[12] = -Vec3::dot(s, eye);
        r.m[1] = u.x;  r.m[5] = u.y;  r.m[9]  = u.z;  r.m[13] = -Vec3::dot(u, eye);
        r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z; r.m[14] =  Vec3::dot(f, eye);
        r.m[3] = 0.0f; r.m[7] = 0.0f; r.m[11] = 0.0f; r.m[15] = 1.0f;
        return r;
    }

    Mat4 operator*(const Mat4& b) const {
        Mat4 r;
        for (int col = 0; col < 4; ++col) {
            for (int row = 0; row < 4; ++row) {
                r.m[col * 4 + row] =
                    m[0 * 4 + row] * b.m[col * 4 + 0] +
                    m[1 * 4 + row] * b.m[col * 4 + 1] +
                    m[2 * 4 + row] * b.m[col * 4 + 2] +
                    m[3 * 4 + row] * b.m[col * 4 + 3];
            }
        }
        return r;
    }

    Vec3 transformPoint(const Vec3& p) const {
        return {
            m[0] * p.x + m[4] * p.y + m[8]  * p.z + m[12],
            m[1] * p.x + m[5] * p.y + m[9]  * p.z + m[13],
            m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]
        };
    }

    Vec3 transformDir(const Vec3& d) const {
        return {
            m[0] * d.x + m[4] * d.y + m[8]  * d.z,
            m[1] * d.x + m[5] * d.y + m[9]  * d.z,
            m[2] * d.x + m[6] * d.y + m[10] * d.z
        };
    }
};

// ============================================================================
// Quaternion
// ============================================================================

struct Quat {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;

    static Quat identity() { return {0.0f, 0.0f, 0.0f, 1.0f}; }

    static Quat fromAxisAngle(const Vec3& axis, float rad) {
        Vec3 n = axis.normalized();
        float half = rad * 0.5f;
        float s = std::sin(half);
        return {n.x * s, n.y * s, n.z * s, std::cos(half)};
    }

    static Quat fromEulerYXZ(float yaw, float pitch, float roll) {
        float cy = std::cos(yaw * 0.5f),   sy = std::sin(yaw * 0.5f);
        float cp = std::cos(pitch * 0.5f), sp = std::sin(pitch * 0.5f);
        float cr = std::cos(roll * 0.5f),  sr = std::sin(roll * 0.5f);
        return {
            cy * sp * cr + sy * cp * sr,
            sy * cp * cr - cy * sp * sr,
            cy * cp * sr - sy * sp * cr,
            cy * cp * cr + sy * sp * sr
        };
    }

    Quat normalized() const {
        float len = std::sqrt(x * x + y * y + z * z + w * w);
        if (len < 1e-8f) return identity();
        float inv = 1.0f / len;
        return {x * inv, y * inv, z * inv, w * inv};
    }

    static Quat slerp(const Quat& a, const Quat& b, float t) {
        float dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
        Quat target = b;
        if (dot < 0.0f) {
            dot = -dot;
            target = {-b.x, -b.y, -b.z, -b.w};
        }
        if (dot > 0.9995f) {
            return Quat{
                lerpf(a.x, target.x, t),
                lerpf(a.y, target.y, t),
                lerpf(a.z, target.z, t),
                lerpf(a.w, target.w, t)
            }.normalized();
        }
        float theta0 = std::acos(clampf(dot, -1.0f, 1.0f));
        float theta = theta0 * t;
        float sinTheta = std::sin(theta);
        float sinTheta0 = std::sin(theta0);
        float s0 = std::cos(theta) - dot * sinTheta / sinTheta0;
        float s1 = sinTheta / sinTheta0;
        return {
            s0 * a.x + s1 * target.x,
            s0 * a.y + s1 * target.y,
            s0 * a.z + s1 * target.z,
            s0 * a.w + s1 * target.w
        };
    }

    Mat4 toMat4() const {
        float xx = x * x, yy = y * y, zz = z * z;
        float xy = x * y, xz = x * z, yz = y * z;
        float wx = w * x, wy = w * y, wz = w * z;

        Mat4 r;
        r.m[0] = 1.0f - 2.0f * (yy + zz);
        r.m[1] = 2.0f * (xy + wz);
        r.m[2] = 2.0f * (xz - wy);
        r.m[3] = 0.0f;

        r.m[4] = 2.0f * (xy - wz);
        r.m[5] = 1.0f - 2.0f * (xx + zz);
        r.m[6] = 2.0f * (yz + wx);
        r.m[7] = 0.0f;

        r.m[8]  = 2.0f * (xz + wy);
        r.m[9]  = 2.0f * (yz - wx);
        r.m[10] = 1.0f - 2.0f * (xx + yy);
        r.m[11] = 0.0f;

        r.m[12] = 0.0f;
        r.m[13] = 0.0f;
        r.m[14] = 0.0f;
        r.m[15] = 1.0f;
        return r;
    }
};

// ============================================================================
// Mesh & Collision Types
// ============================================================================

struct Vertex {
    Vec3 pos;
    Vec3 normal;
    Vec2 uv;
    uint32_t colorRgba = 0xFFFFFFFFu;
};
static_assert(sizeof(Vertex) == 36, "Vertex must remain tightly packed (36 bytes)");

inline constexpr uint32_t packRgba8(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return static_cast<uint32_t>(r) |
           (static_cast<uint32_t>(g) << 8) |
           (static_cast<uint32_t>(b) << 16) |
           (static_cast<uint32_t>(a) << 24);
}

struct Aabb {
    Vec3 min;
    Vec3 max;
};

struct RampCollider {
    float minX = 0.0f;
    float maxX = 0.0f;
    float minZ = 0.0f;
    float maxZ = 0.0f;
    float yAtMinZ = 0.0f;
    float yAtMaxZ = 0.0f;

    bool containsXZ(float x, float z) const {
        return x >= minX && x <= maxX && z >= minZ && z <= maxZ;
    }

    float sampleY(float z) const {
        float span = maxZ - minZ;
        if (span <= 1e-5f) return yAtMinZ;
        float t = clampf((z - minZ) / span, 0.0f, 1.0f);
        return lerpf(yAtMinZ, yAtMaxZ, t);
    }
};

// ============================================================================
// PSX Rendering & Game State Enums / Structs
// ============================================================================

struct PsxPreset {
    int width;
    int height;
    int snapGridW;
    int snapGridH;
};

constexpr std::array<PsxPreset, 7> kPsxPresets = {{
    {320, 180, 320, 180},
    {426, 240, 320, 180},
    {480, 270, 480, 270},
    {640, 360, 640, 360},
    {854, 480, 640, 360},
    {960, 540, 640, 360},
    {1280, 720, 640, 360}
}};

enum ZoneId : int32_t {
    ZONE_RAMPART_BRIDGE = 0,
    ZONE_GATEHOUSE = 1,
    ZONE_GRAND_STAIRCASE = 2,
    ZONE_COURTYARD = 3,
    ZONE_CURSED_GRAVEYARD = 4,
    ZONE_WITCH_SWAMP = 5,
    ZONE_OBSIDIAN_SPIRE = 6,
    ZONE_WIDOW_OSSUARY = 15,
    ZONE_FLOODED_CLOISTER = 16,
    ZONE_CROWN_OVERLOOK = 17
};

enum GameState : int32_t {
    GAME_PLAYING = 0,
    GAME_VICTORY = 1,
    GAME_DEFEATED = 2
};

enum ComboStep : int32_t {
    COMBO_IDLE = 0,
    COMBO_SLASH_1 = 1,
    COMBO_SLASH_2 = 2,
    COMBO_SLASH_3 = 3
};

enum KnightAnimState : int32_t {
    KNIGHT_IDLE = 0,
    KNIGHT_CHASE = 1,
    KNIGHT_STRAFE = 2,
    KNIGHT_WINDUP = 3,
    KNIGHT_SLASH = 4,
    KNIGHT_RECOVER = 5,
    KNIGHT_STAGGER = 6,
    KNIGHT_DEAD = 7
};

enum AudioEventFlags : int32_t {
    AUDIO_NONE = 0,
    AUDIO_SWORD_SWING = 1 << 0,
    AUDIO_SWORD_HIT = 1 << 1,
    AUDIO_PARRY_CLANG = 1 << 2,
    AUDIO_PLAYER_HURT = 1 << 3,
    AUDIO_KNIGHT_DEATH = 1 << 4,
    AUDIO_FOOTSTEP_PLAYER = 1 << 5,
    AUDIO_FOOTSTEP_KNIGHT = 1 << 6,
    AUDIO_JUMP_LAND = 1 << 7,
    AUDIO_FLASK_HEAL = 1 << 8,
    AUDIO_SHRINE_CLEANSE = 1 << 9,
    AUDIO_MAGIC_CAST = 1 << 10,
    AUDIO_DODGE_WHOOSH = 1 << 11,
    AUDIO_VALE_BELL_MOON = 1 << 12,
    AUDIO_VALE_BELL_ASH = 1 << 13,
    AUDIO_VALE_BELL_THORN = 1 << 14,
    AUDIO_PERFECT_PARRY = 1 << 15,
    AUDIO_RIPOSTE = 1 << 16,
    AUDIO_VALE_GATE = 1 << 17,
    AUDIO_STEP_STONE = 1 << 18,
    AUDIO_STEP_WATER = 1 << 19,
    AUDIO_DISCOVERY = 1 << 20,
    AUDIO_STEP_WOOD = 1 << 21,
    AUDIO_RESONANCE = 1 << 22,
    AUDIO_BELL_READY = 1 << 23,
    AUDIO_BOSS_PHASE = 1 << 24,
    AUDIO_BONFIRE = 1 << 25
};

struct PlayerInputState {
    float moveX = 0.0f;
    float moveY = 0.0f;
    float lookDeltaX = 0.0f;
    float lookDeltaY = 0.0f;
    bool attackPressed = false;
    bool parryHeld = false;
    bool sprintHeld = false;
    bool jumpPressed = false;
    bool dodgePressed = false;
    bool flaskPressed = false;
    bool interactPressed = false;
    bool pulsePressed = false;
};

struct HudSnapshot {
    float playerHp = 100.0f;
    float playerMaxHp = 100.0f;
    float playerStamina = 100.0f;
    float playerMaxStamina = 100.0f;
    float killsCount = 0.0f;
    float aliveKnightsCount = 4.0f;
    float totalKnightsCount = 4.0f;
    float comboStep = 0.0f;
    float isParrying = 0.0f;
    float parryFlashTimer = 0.0f;
    float damageFlashTimer = 0.0f;
    float gameState = 0.0f;
    float playerZone = 0.0f;
    float nearestKnightHpNorm = -1.0f;
    float fps = 60.0f;
    float score = 0.0f;
    float flaskCharges = 3.0f;
    float maxFlaskCharges = 3.0f;
    float missionId = 0.0f;
    float missionProgress = 0.0f;
    float missionTarget = 1.0f;
    float waypointDistMeters = 0.0f;
    float waypointRelAngleRad = 0.0f;
    float activeBossHpNorm = -1.0f;
    float activeBossType = -1.0f;
    float relicsCollected = 0.0f;

    int interactSite = 0;
    int campaignMessage = 0;
    uint32_t campaignSave = 0;
    float combatThreat = 0.0f;
    float hearthVolume = 0.0f;
    float hearthPan = 0.0f;
    float waterVolume = 0.0f;
    float waterPan = 0.0f;
    bool combatReady = true;
    Vec3 position{};
    float yaw = 0;
    float resonance = 0;
    float dodgeReady = 0;
    int focusType = -1;
    float windup = 0;
    float threatBearing = 0;
    int phase = 0;
    float pulseAge = 1;
    int task = 0;
    int checkpoint = 0;
    int missionFlags = 0;
    int objectFlags = 0;
    int messageSerial = 0;
    float danger = 0;
    int vowId = 0;
    int vowStep = 0;
    Vec3 vowTarget{};

    void writeToArray(float out[kHudFloatCount]) const {
        out[0] = playerHp;
        out[1] = playerMaxHp;
        out[2] = playerStamina;
        out[3] = playerMaxStamina;
        out[4] = killsCount;
        out[5] = aliveKnightsCount;
        out[6] = totalKnightsCount;
        out[7] = comboStep;
        out[8] = isParrying;
        out[9] = parryFlashTimer;
        out[10] = damageFlashTimer;
        out[11] = gameState;
        out[12] = playerZone;
        out[13] = nearestKnightHpNorm;
        out[14] = fps;
        out[15] = score;
        out[16] = flaskCharges;
        out[17] = maxFlaskCharges;
        out[18] = missionId;
        out[19] = missionProgress;
        out[20] = missionTarget;
        out[21] = waypointDistMeters;
        out[22] = waypointRelAngleRad;
        out[23] = activeBossHpNorm;
        out[24] = activeBossType;
        out[25] = relicsCollected;
        out[26] = static_cast<float>(interactSite);
        out[27] = static_cast<float>(campaignMessage);
        out[28] = static_cast<float>(campaignSave);
        out[29] = combatThreat;
        out[30] = hearthVolume;
        out[31] = hearthPan;
        out[32] = waterVolume;
        out[33] = waterPan;
        out[34] = combatReady ? 1.0f : 0.0f;
        out[35] = position.x;
        out[36] = position.z;
        out[37] = yaw;
        out[38] = resonance;
        out[39] = dodgeReady;
        out[40] = focusType;
        out[41] = windup;
        out[42] = threatBearing;
        out[43] = phase;
        out[44] = pulseAge;
        out[45] = task;
        out[46] = checkpoint;
        out[47] = missionFlags;
        out[48] = objectFlags;
        out[49] = messageSerial;
        out[50] = danger;
        out[51] = vowId;
        out[52] = vowStep;
        out[53] = vowTarget.x;
        out[54] = vowTarget.z;
    }
};

}  // namespace psx
