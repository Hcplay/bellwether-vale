#include "PlayerSword.h"

#include <algorithm>
#include <cmath>

namespace psx {

namespace {

// OpenGL UV rectangles matching tools/generate_psx_textures.py -> sword_steel.tga
constexpr Vec2 kUvBladeMin{0.04f, 0.02f};
constexpr Vec2 kUvBladeMax{0.46f, 0.98f};

constexpr Vec2 kUvHiltMin{0.52f, 0.52f};
constexpr Vec2 kUvHiltMax{0.98f, 0.98f};

constexpr Vec2 kUvGripMin{0.52f, 0.27f};
constexpr Vec2 kUvGripMax{0.98f, 0.48f};

constexpr Vec2 kUvGauntletMin{0.52f, 0.02f};
constexpr Vec2 kUvGauntletMax{0.98f, 0.23f};

inline float smoothEaseOut(float t) {
    float c = clampf(t, 0.0f, 1.0f);
    float inv = 1.0f - c;
    return 1.0f - inv * inv * inv;
}

}  // namespace

void PlayerController::configure(const PlayerConfig& cfg) {
    cfg_ = cfg;
    reset();
}

void PlayerController::reset() {
    pos_ = cfg_.spawnPos;
    vel_ = {0.0f, 0.0f, 0.0f};
    knockbackVel_ = {0.0f, 0.0f, 0.0f};
    yawRad_ = cfg_.spawnYawRad;
    pitchRad_ = -0.03f;
    grounded_ = true;

    hp_ = cfg_.maxHp;
    stamina_ = 100.0f;
    staminaRegenDelay_ = 0.0f;

    jumpBuffer_ = 0;
    bobPhase_ = 0.0f;
    bobWeight_ = 0.0f;
    footstepTimer_ = 0.0f;

    cameraTrauma_ = 0.0f;
    traumaSeedTime_ = 0.0f;

    comboStep_ = COMBO_IDLE;
    lastFinishedStep_ = COMBO_IDLE;
    slashTimer_ = 0.0f;
    comboResetTimer_ = 0.0f;
    swordRecovery_ = 0.0f;
    bufferedNextAttack_ = false;
    attackBuffer_ = 0;
    hitIdsThisSwing_.clear();

    guardRecovery_ = 0.0f;
    guardWasHeld_ = false;
    parryHeld_ = false;
    parryHeldTimer_ = 0.0f;
    parryBlend_ = 0.0f;
    parryImpactTimer_ = 0.0f;
    dodgeTimer_ = 0.0f;
    dodgeCooldown_ = 0.0f;
}

void PlayerController::buildMesh() {
    destroyMesh();

    MeshData m;

    // 1. Dark Ribbed Leather Grip (centered along Y in [-0.11, +0.11])
    {
        MeshData grip;
        MeshBuilder::addCylinder(grip, 0.017f, 0.020f, 0.22f, 8, 1, true,
                                 kUvGripMin, kUvGripMax, 0xFFFFFFFFu, true);
        m.append(grip);
    }

    // 2. Tapered Silver Steel Pommel at bottom of grip (y in [-0.21, -0.11])
    {
        MeshData pommel;
        std::vector<Vec2> prof = {
            {0.034f, -0.205f},
            {0.032f, -0.170f},
            {0.022f, -0.125f},
            {0.018f, -0.105f}
        };
        MeshBuilder::addLatheProfile(pommel, prof, 8, kUvHiltMin, kUvHiltMax);
        MeshBuilder::addDome(pommel, 0.034f, 3, 8, false, kUvHiltMin, kUvHiltMax);
        m.append(pommel, Mat4::translation({0.0f, 0.0f, 0.0f}));
        // Bottom cap dome inverted
        MeshData cap;
        MeshBuilder::addDome(cap, 0.034f, 3, 8, false, kUvHiltMin, kUvHiltMax);
        m.append(cap, Mat4::translation({0.0f, -0.205f, 0.0f}) * Mat4::rotationX(kPi) * Mat4::scale({1.0f, 0.45f, 1.0f}));
    }

    // 3. Flared Silver Crossguard (y = +0.115, spanning along X/Z)
    {
        const uint32_t brightSteel = packRgba8(245, 248, 252, 255);
        MeshBuilder::addBoxUvRect(m, {0.0f, 0.118f, 0.0f}, {0.032f, 0.016f, 0.024f}, kUvHiltMin, kUvHiltMax, brightSteel);

        // Left & right slightly upturned quillons along local Z (pointing forward/back in side profile)
        // Wait: in camera space with rotY=+0.18, having crossguard wide in X reads straight across view!
        MeshData qLeft;
        MeshBuilder::addBoxUvRect(qLeft, {0.0f, 0.0f, 0.0f}, {0.055f, 0.010f, 0.013f}, kUvHiltMin, kUvHiltMax, brightSteel);
        m.append(qLeft, Mat4::translation({-0.068f, 0.124f, 0.0f}) * Mat4::rotationZ(-0.14f));
        m.append(qLeft, Mat4::translation({+0.068f, 0.124f, 0.0f}) * Mat4::rotationZ(+0.14f));
    }

    // 4. Long Slender Silver Longsword Blade (y in [+0.132, +1.05])
    {
        const uint32_t silverBright = packRgba8(248, 250, 255, 255);
        const float y0 = 0.132f;
        const float yMid = 0.62f;
        const float y1 = 1.06f;

        const float w0 = 0.030f;
        const float wMid = 0.018f;
        const float w1 = 0.002f;

        const float t0 = 0.010f;
        const float tMid = 0.007f;
        const float t1 = 0.0015f;

        auto addBladeSegment = [&](float ya, float yb, float wa, float wb, float ta, float tb, float va, float vb) {
            // Front (+Z) left & right bevels (faces player camera)
            MeshBuilder::addQuad(m, {-wa, ya, 0}, {0, ya, ta}, {0, yb, tb}, {-wb, yb, 0},
                                 {-0.45f, 0, 0.9f}, {kUvBladeMin.x, va}, {0.25f, va}, {0.25f, vb}, {kUvBladeMin.x, vb}, silverBright);
            MeshBuilder::addQuad(m, {0, ya, ta}, {wa, ya, 0}, {wb, yb, 0}, {0, yb, tb},
                                 {0.45f, 0, 0.9f}, {0.25f, va}, {kUvBladeMax.x, va}, {kUvBladeMax.x, vb}, {0.25f, vb}, silverBright);
            // Back (-Z) left & right bevels
            MeshBuilder::addQuad(m, {0, ya, -ta}, {-wa, ya, 0}, {-wb, yb, 0}, {0, yb, -tb},
                                 {-0.45f, 0, -0.9f}, {0.25f, va}, {kUvBladeMin.x, va}, {kUvBladeMin.x, vb}, {0.25f, vb}, silverBright);
            MeshBuilder::addQuad(m, {wa, ya, 0}, {0, ya, -ta}, {0, yb, -tb}, {wb, yb, 0},
                                 {0.45f, 0, -0.9f}, {kUvBladeMax.x, va}, {0.25f, va}, {0.25f, vb}, {kUvBladeMax.x, vb}, silverBright);
        };
        addBladeSegment(y0, yMid, w0, wMid, t0, tMid, 0.02f, 0.55f);
        addBladeSegment(yMid, y1, wMid, w1, tMid, t1, 0.55f, 0.98f);
    }

    // 5. Articulated Steel Gauntleted Hand + Forearm Vambrace (matches frame_02 & frame_06)
    {
        const uint32_t gauntTint = packRgba8(232, 234, 236, 255);
        // 4 distinct curled steel fingers wrapping around the grip from right (+X) to left (-X)
        for (int f = 0; f < 4; ++f) {
            const float fy = 0.056f - static_cast<float>(f) * 0.036f;
            MeshData finger;
            MeshBuilder::addBoxUvRect(finger, {-0.014f, fy, 0.020f}, {0.026f, 0.014f, 0.017f},
                                      kUvGauntletMin, kUvGauntletMax, gauntTint);
            // Knuckle wrap around front (-X)
            MeshBuilder::addBoxUvRect(finger, {-0.030f, fy, 0.004f}, {0.013f, 0.013f, 0.022f},
                                      kUvGauntletMin, kUvGauntletMax, gauntTint);
            m.append(finger);
        }

        // Thumb plate curling over top of grip near crossguard
        MeshData thumb;
        MeshBuilder::addBoxUvRect(thumb, {0.0f, 0.0f, 0.0f}, {0.016f, 0.026f, 0.016f},
                                  kUvGauntletMin, kUvGauntletMax, gauntTint);
        m.append(thumb, Mat4::translation({0.020f, 0.078f, 0.026f}) * Mat4::rotationZ(0.45f));

        // Gauntlet backhand plate & wrist cuff extending down-right (+X, -Y, +Z)
        MeshData backhand;
        MeshBuilder::addBoxUvRect(backhand, {0.0f, 0.0f, 0.0f}, {0.038f, 0.056f, 0.032f},
                                  kUvGauntletMin, kUvGauntletMax, gauntTint);
        m.append(backhand, Mat4::translation({0.038f, -0.012f, 0.028f}) * Mat4::rotationY(-0.35f));

        // Dark leather & riveted forearm extending off bottom-right of screen
        MeshData forearm;
        MeshBuilder::addCylinder(forearm, 0.055f, 0.042f, 0.26f, 8, 1, true,
                                 kUvGripMin, kUvGripMax, 0xFFFFFFFFu, false);
        m.append(forearm, Mat4::translation({0.145f, -0.22f, 0.16f}) *
                          Mat4::rotationZ(0.58f) *
                          Mat4::rotationX(-0.55f));
    }

    swordMesh_ = m.uploadToGpu();
    meshBuilt_ = true;
}

void PlayerController::destroyMesh() {
    swordMesh_.destroy();
    meshBuilt_ = false;
}

float PlayerController::getCurrentSlashDuration() const {
    switch (comboStep_) {
        case COMBO_SLASH_1: return cfg_.slash1DurationSec;
        case COMBO_SLASH_2: return cfg_.slash2DurationSec;
        case COMBO_SLASH_3: return cfg_.slash3DurationSec;
        default: return 0.28f;
    }
}

void PlayerController::startSlash(ComboStep step) {
    comboStep_ = step;
    lastFinishedStep_ = step;
    slashTimer_ = 0.0f;
    comboResetTimer_ = cfg_.comboWindowSec;
    bufferedNextAttack_ = false;
    attackBuffer_ = 0;
    hitIdsThisSwing_.clear();
}

PlayerStepResult PlayerController::update(float dt,
                                          const PlayerInputState& input,
                                          const PhysicsWorld& physics) {
    PlayerStepResult out;

    // 1. Camera look update (yaw & clamped pitch)
    yawRad_ = wrapAngleRad(yawRad_ - input.lookDeltaX);
    pitchRad_ = clampf(pitchRad_ - input.lookDeltaY, -1.25f, 1.25f);

    // 2. Camera trauma & parry timers
    traumaSeedTime_ += dt;
    if (cameraTrauma_ > 0.0f) {
        cameraTrauma_ = std::fmax(0.0f, cameraTrauma_ - 1.75f * dt);
    }
    if (parryImpactTimer_ > 0.0f) {
        parryImpactTimer_ = std::fmax(0.0f, parryImpactTimer_ - dt);
    }

    swordRecovery_ = std::max(0.0f, swordRecovery_ - dt);
    guardRecovery_ = std::max(0.0f, guardRecovery_ - dt);

    // Movement slows during a committed swing or while bracing after an impact.
    const Vec3 fwd = getForwardXZ();
    const Vec3 right{-fwd.z, 0.0f, fwd.x};

    float inX = clampf(input.moveX, -1.0f, 1.0f);
    float inY = clampf(input.moveY, -1.0f, 1.0f);
    const float magSq = inX * inX + inY * inY;
    if (magSq > 1.0f) {
        const float invMag = 1.0f / std::sqrt(magSq);
        inX *= invMag;
        inY *= invMag;
    }

    float maxSpeed = input.sprintHeld ? cfg_.sprintSpeed : cfg_.walkSpeed;
    if (inY < -0.15f) {
        maxSpeed *= cfg_.backpedalMultiplier;
    } else if (std::fabs(inX) > 0.5f && std::fabs(inY) < 0.35f) {
        maxSpeed *= cfg_.strafeMultiplier;
    }

    if (comboStep_ != COMBO_IDLE || swordRecovery_ > 0.0f) {
        maxSpeed *= 0.69f;
    } else if (parryHeld_) {
        maxSpeed *= 0.72f;
    }
    if (guardRecovery_ > 0.0f) maxSpeed *= 0.77f;

    // Smooth stair slope traversal factor
    if (pos_.z >= -19.5f && pos_.z <= -7.5f && std::fabs(pos_.x) <= 3.4f) {
        maxSpeed *= cfg_.stairSlopeSpeedFactor;
    }

    if (dodgeTimer_ > 0.0f) dodgeTimer_ = std::max(0.0f, dodgeTimer_ - dt);
    if (dodgeCooldown_ > 0.0f) dodgeCooldown_ = std::max(0.0f, dodgeCooldown_ - dt);

    Vec3 wishDir = right * inX + fwd * inY;
    if (input.dodgePressed && dodgeCooldown_ <= 0.0f && (cfg_.unlimitedStamina || stamina_ >= 18.0f)) {
        Vec3 dodgeDir = (wishDir.lengthSq() > 0.01f) ? wishDir.normalized() : fwd;
        vel_.x = dodgeDir.x * 13.5f;
        vel_.z = dodgeDir.z * 13.5f;
        dodgeTimer_ = 0.30f;
        dodgeCooldown_ = 0.65f;
        if (!cfg_.unlimitedStamina) {
            stamina_ = std::max(0.0f, stamina_ - 22.0f);
            staminaRegenDelay_ = 0.40f;
        }
        out.audioFlags |= AUDIO_DODGE_WHOOSH;
    }
    const Vec3 wishVel = wishDir * maxSpeed;

    const bool hasMoveInput = (magSq > 0.002f);
    const float rate = (dodgeTimer_ > 0.0f) ? 2.5f : (hasMoveInput ? cfg_.accel : cfg_.decel);
    const float stepDelta = rate * dt;

    auto moveToward = [](float cur, float tgt, float maxD) -> float {
        float d = tgt - cur;
        if (std::fabs(d) <= maxD) return tgt;
        return cur + (d > 0.0f ? maxD : -maxD);
    };

    vel_.x = moveToward(vel_.x, wishVel.x, stepDelta);
    vel_.z = moveToward(vel_.z, wishVel.z, stepDelta);

    // Decay knockback velocity smoothly
    const float kbDecay = std::exp(-12.0f * dt);
    knockbackVel_.x *= kbDecay;
    knockbackVel_.z *= kbDecay;

    jumpBuffer_ = input.jumpPressed ? 0.12f : std::max(0.0f, jumpBuffer_ - dt);
    if (jumpBuffer_ > 0 && grounded_) {
        jumpBuffer_ = 0;
        vel_.y = cfg_.jumpImpulse;
        grounded_ = false;
    }

    Vec3 totalVel = vel_;
    totalVel.x += knockbackVel_.x;
    totalVel.z += knockbackVel_.z;

    const Vec3 beforeMove = pos_;
    const MoveResult mr = physics.moveCapsule(
        pos_, totalVel,
        cfg_.capsuleRadius, cfg_.capsuleHeight,
        dt, grounded_, cfg_.gravity, cfg_.stairStepSnapHeight);

    pos_ = mr.position;
    vel_.y = mr.velocity.y;
    grounded_ = mr.grounded;
    if (mr.justLanded) {
        footstepTimer_ = 0.0f;
        out.audioFlags |= AUDIO_JUMP_LAND;
    }

    // 4. Head bob & footstep audio
    const float travelled = std::hypot(pos_.x - beforeMove.x, pos_.z - beforeMove.z);
    const float horizSpeed = travelled / std::max(dt, 0.0001f);
    if (grounded_ && horizSpeed > 0.55f && (std::fabs(inX) + std::fabs(inY) > 0.08f)) {
        const float speedRatio = clampf(horizSpeed / cfg_.walkSpeed, 0.3f, 1.65f);
        bobPhase_ += cfg_.headBobFreq * speedRatio * dt;
        bobWeight_ = lerpf(bobWeight_, clampf(horizSpeed / cfg_.walkSpeed, 0.0f, 1.25f), clampf(12.0f * dt, 0.0f, 1.0f));

        footstepTimer_ += dt * std::min(speedRatio, 1.37f);
        if (footstepTimer_ >= cfg_.footstepIntervalSec) {
            footstepTimer_ -= cfg_.footstepIntervalSec;
            out.audioFlags |= AUDIO_FOOTSTEP_PLAYER;
        }
    } else {
        bobWeight_ = lerpf(bobWeight_, 0.0f, clampf(10.0f * dt, 0.0f, 1.0f));
        footstepTimer_ = cfg_.footstepIntervalSec * 0.65f;
    }

    // 5. Parry, Stamina & 3-Hit Sword Combo state machine
    if (cfg_.unlimitedStamina) {
        stamina_ = 100.0f;
    } else {
        if (staminaRegenDelay_ > 0.0f) {
            staminaRegenDelay_ = std::max(0.0f, staminaRegenDelay_ - dt);
        } else if (comboStep_ == COMBO_IDLE) {
            const float regen = parryHeld_ ? 12.0f : 30.0f;
            stamina_ = std::min(100.0f, stamina_ + regen * dt);
        }
    }

    attackBuffer_ = input.attackPressed ? 0.16f : std::max(0.0f, attackBuffer_ - dt);
    const bool freshGuard = input.parryHeld && !guardWasHeld_;
    guardWasHeld_ = input.parryHeld;
    if (input.parryHeld && comboStep_ == COMBO_IDLE && guardReady() && dodgeTimer_ <= 0.0f) {
        parryHeldTimer_ = freshGuard ? 0.0f : parryHeldTimer_ + dt;
        parryHeld_ = true;
        parryBlend_ = clampf(parryBlend_ + dt / 0.075f, 0.0f, 1.0f);
    } else {
        parryHeld_ = false;
        parryHeldTimer_ = cfg_.perfectParryWindowSec + dt;
        parryBlend_ = clampf(parryBlend_ - dt / 0.09f, 0.0f, 1.0f);
    }

    if (comboStep_ == COMBO_IDLE) {
        if (comboResetTimer_ > 0.0f) {
            comboResetTimer_ = std::fmax(0.0f, comboResetTimer_ - dt);
            if (comboResetTimer_ <= 0.0f) {
                lastFinishedStep_ = COMBO_IDLE;
            }
        }
        if (attackBuffer_ > 0 && swordReady() && guardReady() && dodgeTimer_ <= 0.0f &&
            (cfg_.unlimitedStamina || stamina_ >= 14.0f)) {
            parryHeld_ = false;
            parryBlend_ = 0.0f;
            ComboStep nextStep = COMBO_SLASH_1;
            if (comboResetTimer_ > 0.0f) {
                if (lastFinishedStep_ == COMBO_SLASH_1) nextStep = COMBO_SLASH_2;
                else if (lastFinishedStep_ == COMBO_SLASH_2) nextStep = COMBO_SLASH_3;
            }
            if (!cfg_.unlimitedStamina) {
                const float cost = (nextStep == COMBO_SLASH_3) ? 24.0f : (nextStep == COMBO_SLASH_2 ? 18.0f : 16.0f);
                stamina_ = std::max(0.0f, stamina_ - cost);
                staminaRegenDelay_ = 0.42f;
            }
            startSlash(nextStep);
            out.audioFlags |= AUDIO_SWORD_SWING;
        }
    } else {
        slashTimer_ += dt;
        const float dur = getCurrentSlashDuration();
        const float norm = clampf(slashTimer_ / std::fmax(dur, 1e-4f), 0.0f, 1.0f);

        if (attackBuffer_ > 0 && norm >= 0.48f && comboStep_ != COMBO_SLASH_3 &&
            !hitIdsThisSwing_.empty() && !input.parryHeld && dodgeTimer_ <= 0.0f &&
            (cfg_.unlimitedStamina || stamina_ >= 14.0f)) {
            bufferedNextAttack_ = true;
            attackBuffer_ = 0;
        }

        if (norm >= cfg_.activeStartNorm && norm <= cfg_.activeEndNorm) {
            out.attackActive = true;
            switch (comboStep_) {
                case COMBO_SLASH_1:
                    out.attackDamage = cfg_.slash1Damage;
                    out.attackKnockback = cfg_.knockbackImpulse;
                    out.isFinisher = false;
                    break;
                case COMBO_SLASH_2:
                    out.attackDamage = cfg_.slash2Damage;
                    out.attackKnockback = cfg_.knockbackImpulse;
                    out.isFinisher = false;
                    break;
                case COMBO_SLASH_3:
                    out.attackDamage = cfg_.slash3Damage;
                    out.attackKnockback = cfg_.finisherKnockbackImpulse;
                    out.isFinisher = true;
                    break;
                default:
                    break;
            }
        }

        if (slashTimer_ >= dur) {
            const ComboStep finished = comboStep_;
            comboStep_ = COMBO_IDLE;
            slashTimer_ = 0.0f;
            lastFinishedStep_ = finished;
            const bool connected = !hitIdsThisSwing_.empty();
            comboResetTimer_ = connected ? cfg_.comboWindowSec : 0.0f;
            swordRecovery_ = finished == COMBO_SLASH_3 ? 0.44f : (connected ? 0.14f : 0.32f);

            if (bufferedNextAttack_ && dodgeTimer_ <= 0.0f && !input.parryHeld &&
                (cfg_.unlimitedStamina || stamina_ >= 14.0f)) {
                swordRecovery_ = 0.0f;
                bufferedNextAttack_ = false;
                ComboStep next = (finished == COMBO_SLASH_1) ? COMBO_SLASH_2 : COMBO_SLASH_3;
                if (!cfg_.unlimitedStamina) {
                    stamina_ = std::max(0.0f, stamina_ - (next == COMBO_SLASH_3 ? 24.0f : 18.0f));
                    staminaRegenDelay_ = 0.42f;
                }
                startSlash(next);
                out.audioFlags |= AUDIO_SWORD_SWING;
            }
            bufferedNextAttack_ = false;
        }
    }

    return out;
}

bool PlayerController::canHitKnightThisSwing(int knightId) const {
    return std::find(hitIdsThisSwing_.begin(), hitIdsThisSwing_.end(), knightId) == hitIdsThisSwing_.end();
}

void PlayerController::markKnightHitThisSwing(int knightId) {
    hitIdsThisSwing_.push_back(knightId);
}

void PlayerController::applyDamage(float amount, const Vec3& pushDir, float pushSpeed) {
    if (dodgeTimer_ > 0.0f) return;
    hp_ = std::fmax(0.0f, hp_ - amount * damageScale_);
    Vec3 d = pushDir;
    d.y = 0.0f;
    d = d.normalized();
    knockbackVel_ += d * pushSpeed;
    const float speed = knockbackVel_.length();
    if (speed > 5.0f) knockbackVel_ = knockbackVel_ * (5.0f / speed);
}

void PlayerController::returnToFooting(const Vec3& position) {
    pos_ = position;
    vel_ = {};
    knockbackVel_ = {};
    grounded_ = true;
    comboStep_ = COMBO_IDLE;
    lastFinishedStep_ = COMBO_IDLE;
    comboResetTimer_ = 0.0f;
    attackBuffer_ = jumpBuffer_ = dodgeCooldown_ = 0;
    guardWasHeld_ = false;
    bufferedNextAttack_ = false;
    swordRecovery_ = 0.0f;
    parryHeld_ = false;
    parryBlend_ = 0.0f;
    guardRecovery_ = 0.0f;
    parryImpactTimer_ = 0.0f;
    dodgeTimer_ = 0.0f;
    cameraTrauma_ = 0.0f;
    bobWeight_ = 0.0f;
}

void PlayerController::restoreAt(const Vec3& position, float yaw, float pitch, float health) {
    returnToFooting(position);
    yawRad_ = wrapAngleRad(yaw);
    pitchRad_ = clampf(pitch, -1.25f, 1.25f);
    hp_ = clampf(health, 1.0f, cfg_.maxHp);
}

void PlayerController::heal(float amount) {
    hp_ = std::fmin(cfg_.maxHp, hp_ + std::fmax(0.0f, amount));
}

void PlayerController::increaseMaxHp(float bonus) {
    cfg_.maxHp += std::fmax(0.0f, bonus);
    hp_ = std::fmin(cfg_.maxHp, hp_ + bonus);
}

bool PlayerController::facesImpact(const Vec3& pushDir) const {
    const Vec3 horizontal{pushDir.x, 0.0f, pushDir.z};
    return Vec3::dot(getForwardXZ(), -horizontal.normalized()) >= 0.22f;
}

void PlayerController::absorbGuardImpact(float chip, const Vec3& pushDir,
                                          float pushSpeed, float recovery) {
    applyDamage(chip, pushDir, pushSpeed);
    if (!cfg_.unlimitedStamina) {
        stamina_ = std::max(0.0f, stamina_ - 14.0f);
        staminaRegenDelay_ = 0.45f;
        if (stamina_ <= 0.0f) recovery = std::max(recovery, 0.45f);
    }
    vel_.x = 0.0f;
    vel_.z = 0.0f;
    parryHeld_ = false;
    guardRecovery_ = recovery;
    parryHeldTimer_ = cfg_.perfectParryWindowSec + 0.01f;
    parryImpactTimer_ = 0.21f;
}

void PlayerController::addCameraTrauma(float trauma) {
    cameraTrauma_ = clampf(cameraTrauma_ + trauma * motion_, 0.0f, 1.0f);
}

Vec3 PlayerController::getForwardXZ() const {
    return {-std::sin(yawRad_), 0.0f, -std::cos(yawRad_)};
}

Vec3 PlayerController::getEyePosition() const {
    const float bobY = std::sin(bobPhase_ * 2.0f) * motion_ * cfg_.headBobAmpY * bobWeight_;
    const float bobX = std::cos(bobPhase_) * motion_ * cfg_.headBobAmpX * bobWeight_;
    const Vec3 right{std::cos(yawRad_), 0.0f, -std::sin(yawRad_)};

    return {
        pos_.x + right.x * bobX,
        pos_.y + cfg_.eyeHeight + bobY,
        pos_.z + right.z * bobX
    };
}

Mat4 PlayerController::computeCameraWorldMatrix() const {
    const Vec3 eye = getEyePosition();
    const float shake = cameraTrauma_ * cameraTrauma_;
    const float shakeYaw = std::sin(traumaSeedTime_ * 43.0f) * 0.028f * shake;
    const float shakePitch = std::cos(traumaSeedTime_ * 57.0f) * 0.024f * shake;
    const float shakeRoll = std::sin(traumaSeedTime_ * 37.0f) * 0.032f * shake;

    return Mat4::translation(eye) *
           Mat4::rotationY(yawRad_ + shakeYaw) *
           Mat4::rotationX(pitchRad_ + shakePitch) *
           Mat4::rotationZ(shakeRoll);
}

Mat4 PlayerController::computeViewMatrix() const {
    const Mat4 camWorld = computeCameraWorldMatrix();
    const Vec3 eye{camWorld.m[12], camWorld.m[13], camWorld.m[14]};
    const Vec3 forward = camWorld.transformDir({0.0f, 0.0f, -1.0f});
    const Vec3 up = camWorld.transformDir({0.0f, 1.0f, 0.0f});
    return Mat4::lookAt(eye, eye + forward, up);
}

void PlayerController::drawFirstPerson(Renderer& renderer) const {
    if (!meshBuilt_ || !swordMesh_.isValid()) return;

    // Idle stance matching frame_02.jpg & frame_06.jpg
    const float swayX = std::cos(bobPhase_) * 0.016f * bobWeight_;
    const float swayY = std::fabs(std::sin(bobPhase_)) * -0.018f * bobWeight_;
    const float idleBreath = std::sin(traumaSeedTime_ * 2.1f) * 0.005f;

    Vec3 wp{0.345f + swayX*motion_, -0.337f + (swayY + idleBreath)*motion_, -0.55f};
    Vec3 rot{+0.18f, -0.33f, +0.13f};  // (rotY, rotX, rotZ)

    if (comboStep_ != COMBO_IDLE) {
        const float dur = getCurrentSlashDuration();
        const float u = clampf(slashTimer_ / std::fmax(dur, 1e-4f), 0.0f, 1.0f);

        if (comboStep_ == COMBO_SLASH_1) {
            // Right-to-left horizontal/diagonal cleave (frame_14.jpg)
            if (u < 0.22f) {
                const float k = smoothEaseOut(u / 0.22f);
                wp = Vec3::lerp(wp, {0.42f, -0.15f, -0.42f}, k);
                rot = Vec3::lerp(rot, {-0.45f, -0.25f, -0.55f}, k);
            } else if (u < 0.74f) {
                const float k = smoothstepf(0.22f, 0.70f, u);
                wp = Vec3::lerp({0.42f, -0.15f, -0.42f}, {-0.34f, -0.22f, -0.54f}, k);
                rot = Vec3::lerp({-0.45f, -0.25f, -0.55f}, {+0.68f, -1.18f, +1.38f}, k);
            } else {
                const float k = smoothstepf(0.74f, 1.0f, u);
                wp = Vec3::lerp({-0.34f, -0.22f, -0.54f}, wp, k);
                rot = Vec3::lerp({+0.68f, -1.18f, +1.38f}, rot, k);
            }
        } else if (comboStep_ == COMBO_SLASH_2) {
            // Left-to-right reverse diagonal cleave
            if (u < 0.20f) {
                const float k = smoothEaseOut(u / 0.20f);
                wp = Vec3::lerp(wp, {-0.32f, -0.25f, -0.44f}, k);
                rot = Vec3::lerp(rot, {+0.55f, -0.95f, +1.28f}, k);
            } else if (u < 0.74f) {
                const float k = smoothstepf(0.20f, 0.70f, u);
                wp = Vec3::lerp({-0.32f, -0.25f, -0.44f}, {0.42f, -0.12f, -0.52f}, k);
                rot = Vec3::lerp({+0.55f, -0.95f, +1.28f}, {-0.52f, -0.48f, -0.82f}, k);
            } else {
                const float k = smoothstepf(0.74f, 1.0f, u);
                wp = Vec3::lerp({0.42f, -0.12f, -0.52f}, wp, k);
                rot = Vec3::lerp({-0.52f, -0.48f, -0.82f}, rot, k);
            }
        } else {
            // COMBO_SLASH_3: Lunging forward thrust
            if (u < 0.24f) {
                const float k = smoothEaseOut(u / 0.24f);
                wp = Vec3::lerp(wp, {0.18f, -0.18f, -0.34f}, k);
                rot = Vec3::lerp(rot, {0.06f, -1.46f, +0.16f}, k);
            } else if (u < 0.66f) {
                const float k = smoothEaseOut((u - 0.24f) / 0.34f);
                wp = Vec3::lerp({0.18f, -0.18f, -0.34f}, {0.07f, -0.12f, -0.78f}, k);
                rot = {0.04f, -1.52f, +0.08f};
            } else {
                const float k = smoothstepf(0.66f, 1.0f, u);
                wp = Vec3::lerp({0.07f, -0.12f, -0.78f}, wp, k);
                rot = Vec3::lerp({0.04f, -1.52f, +0.08f}, rot, k);
            }
        }
    } else if (parryBlend_ > 0.001f || parryImpactTimer_ > 0.0f) {
        const float impact = parryImpactTimer_ / 0.21f;
        const float p = std::max(smoothstepf(0.0f, 1.0f, parryBlend_), impact);
        
        const Vec3 parryPos{0.04f, -0.13f, -0.44f + impact * 0.16f};
        const Vec3 parryRot{-0.38f, -0.24f, +0.84f + impact * 0.22f};
        wp = Vec3::lerp(wp, parryPos, p);
        rot = Vec3::lerp(rot, parryRot, p);
    }

    const Mat4 localMat = Mat4::translation(wp) *
                          Mat4::rotationY(rot.x) *
                          Mat4::rotationX(rot.y) *
                          Mat4::rotationZ(rot.z) * Mat4::scale({0.83f, 0.83f, 0.83f});

    RenderBatch batch;
    batch.mesh = &swordMesh_;
    batch.textureId = renderer.getTexture(TextureId::SwordSteel);
    batch.model = computeCameraWorldMatrix() * localMat;
    batch.tint = {.85f,.86f,.94f,1};
    batch.metallic = 0.66f;
    batch.specPower = 30.0f;
    batch.fogFactor = 0.0f;
    renderer.drawFirstPersonBatch(batch);
}

}  // namespace psx
