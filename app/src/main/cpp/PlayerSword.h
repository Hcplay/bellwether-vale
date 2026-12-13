#pragma once

#include <cstdint>
#include <vector>

#include "GameTypes.h"
#include "MeshBuilder.h"
#include "PhysicsWorld.h"
#include "Renderer.h"

namespace psx {

struct PlayerConfig {
    Vec3 spawnPos{0.0f, 6.0f, 15.8f};
    float spawnYawRad = 0.0f;
    float eyeHeight = 1.65f;
    float capsuleRadius = 0.42f;
    float capsuleHeight = 1.85f;
    float maxHp = 100.0f;
    bool unlimitedStamina = false;
    float walkSpeed = 4.8f;
    float sprintSpeed = 7.6f;
    float strafeMultiplier = 0.92f;
    float backpedalMultiplier = 0.88f;
    float accel = 42.0f;
    float decel = 34.0f;
    float jumpImpulse = 6.8f;
    float gravity = 22.0f;
    float stairStepSnapHeight = 0.38f;
    float stairSlopeSpeedFactor = 0.96f;
    float headBobFreq = 9.4f;
    float headBobAmpY = 0.042f;
    float headBobAmpX = 0.025f;
    float footstepIntervalSec = 0.36f;

    // Sword combat
    float comboWindowSec = 0.44f;
    float slash1DurationSec = 0.28f;
    float slash2DurationSec = 0.26f;
    float slash3DurationSec = 0.34f;
    float activeStartNorm = 0.25f;
    float activeEndNorm = 0.72f;
    float slash1Damage = 26.0f;
    float slash2Damage = 30.0f;
    float slash3Damage = 44.0f;
    float attackRange = 2.50f;
    float attackHalfAngleDeg = 42.0f;
    float knockbackImpulse = 4.2f;
    float finisherKnockbackImpulse = 6.8f;
    float perfectParryWindowSec = 0.19f;
    float blockDamageReduction = 0.56f;
};

struct PlayerStepResult {
    int32_t audioFlags = AUDIO_NONE;
    bool attackActive = false;
    float attackDamage = 0.0f;
    float attackKnockback = 0.0f;
    bool isFinisher = false;
};

/**
 * Pure arcade slash-and-kite player controller + sculpted first-person
 * gauntleted hand & silver longsword renderer.
 */
class PlayerController {
public:
    void configure(const PlayerConfig& cfg);
    void buildMesh();
    void destroyMesh();
    void reset();

    PlayerStepResult update(float dt,
                            const PlayerInputState& input,
                            const PhysicsWorld& physics);

    bool canHitKnightThisSwing(int knightId) const;
    void markKnightHitThisSwing(int knightId);

    void applyDamage(float amount, const Vec3& pushDir, float pushSpeed);
    void heal(float amount);
    void increaseMaxHp(float bonus);
    bool isInvulnerable() const { return dodgeTimer_ > 0.0f; }
    void absorbGuardImpact(float chip, const Vec3& pushDir, float pushSpeed, float recovery);
    void refundStamina(float amount) { stamina_ = std::min(100.0f, stamina_ + amount); }
    void showGuardImpact() { parryImpactTimer_ = 0.21f; }
    void addCameraTrauma(float trauma);

    Mat4 computeCameraWorldMatrix() const;
    Mat4 computeViewMatrix() const;
    Vec3 getEyePosition() const;
    Vec3 getForwardXZ() const;

    void drawFirstPerson(Renderer& renderer) const;

    const Vec3& getPosition() const { return pos_; }
    bool isGrounded() const { return grounded_; }
    void returnToFooting(const Vec3& position);
    void restoreAt(const Vec3& position, float yaw, float pitch, float health);
    void setPosition(const Vec3& p) { pos_ = p; }
    float getYawRad() const { return yawRad_; }
    float getPitchRad() const { return pitchRad_; }
    float dodgeReadiness() const { return clampf(1.0f - dodgeCooldown_ / 0.65f, 0, 1); }
    void setMotion(float amount) { motion_ = clampf(amount, 0, 1); }
    void setDamageScale(float scale) { damageScale_ = scale; }
    float getHp() const { return hp_; }
    float getMaxHp() const { return cfg_.maxHp; }
    float getStamina() const { return stamina_; }
    float getMaxStamina() const { return 100.0f; }
    ComboStep getComboStep() const { return comboStep_; }
    bool facesImpact(const Vec3& pushDir) const;
    bool swordReady() const { return comboStep_ == COMBO_IDLE && swordRecovery_ <= 0.0f; }
    bool guardReady() const { return guardRecovery_ <= 0.0f; }
    bool isParrying() const { return parryHeld_; }
    bool isPerfectParryWindow() const {
        return parryHeld_ && parryHeldTimer_ <= cfg_.perfectParryWindowSec;
    }
    const PlayerConfig& getConfig() const { return cfg_; }

private:
    void startSlash(ComboStep step);
    float getCurrentSlashDuration() const;

    PlayerConfig cfg_{};

    Vec3 pos_{0.0f, 6.0f, 15.8f};
    Vec3 vel_{0.0f, 0.0f, 0.0f};
    Vec3 knockbackVel_{0.0f, 0.0f, 0.0f};
    float yawRad_ = 0.0f;
    float pitchRad_ = 0.0f;
    bool grounded_ = true;

    float hp_ = 100.0f;
    float stamina_ = 100.0f;
    float staminaRegenDelay_ = 0.0f;

    float bobPhase_ = 0.0f;
    float bobWeight_ = 0.0f;
    float footstepTimer_ = 0.0f;

    float motion_ = 1.0f;
    float damageScale_ = 1.0f;
    float attackBuffer_ = 0;
    float jumpBuffer_ = 0;
    float cameraTrauma_ = 0.0f;
    float traumaSeedTime_ = 0.0f;

    ComboStep comboStep_ = COMBO_IDLE;
    ComboStep lastFinishedStep_ = COMBO_IDLE;
    float slashTimer_ = 0.0f;
    float comboResetTimer_ = 0.0f;
    float swordRecovery_ = 0.0f;
    bool bufferedNextAttack_ = false;
    std::vector<int> hitIdsThisSwing_;

    float guardRecovery_ = 0.0f;
    bool guardWasHeld_ = false;
    bool parryHeld_ = false;
    float parryHeldTimer_ = 0.0f;
    float parryBlend_ = 0.0f;
    float parryImpactTimer_ = 0.0f;
    float dodgeTimer_ = 0.0f;
    float dodgeCooldown_ = 0.0f;

    GpuMesh swordMesh_;
    bool meshBuilt_ = false;
};

}  // namespace psx
