#pragma once

#include <array>
#include <vector>

#include "GameTypes.h"
#include "KnightModel.h"
#include "PhysicsWorld.h"
#include "Renderer.h"

namespace psx {

struct KnightSpawnSpec {
    int id = 0;
    Vec3 pos{0.0f, 6.0f, 5.5f};
    float yawRad = kPi;
};

struct KnightConfig {
    float maxHp = 165.0f;
    float radius = 0.48f;
    float height = 1.92f;
    float aggroRange = 32.0f;
    float chaseSpeed = 6.10f;
    float strafeSpeed = 3.20f;
    float attackTriggerRange = 2.55f;
    float attackHitReach = 2.75f;
    float windupDurationSec = 0.38f;
    float slashDurationSec = 0.22f;
    float recoverDurationSec = 0.38f;
    float staggerDurationSec = 0.95f;
    float deathCollapseSec = 0.90f;
    float attackDamage = 26.0f;
    float separationRadius = 1.25f;
    float separationForce = 3.8f;
    float animSpeedIdle = 1.8f;
    float animSpeedRun = 9.2f;
    float gravity = 22.0f;
    float stairStepSnapHeight = 0.38f;
    std::vector<KnightSpawnSpec> spawns;
};

struct KnightEntity {
    int id = 0;
    Vec3 pos{0.0f, 0.0f, 0.0f};
    Vec3 vel{0.0f, 0.0f, 0.0f};
    Vec3 knockbackVel{0.0f, 0.0f, 0.0f};
    float yawRad = kPi;
    float hp = 120.0f;
    float maxHp = 120.0f;
    bool grounded = true;
    bool aggroed = false;

    KnightAnimState state = KNIGHT_IDLE;
    float stateTimer = 0.0f;
    float stateDuration = 1.0f;
    float runPhaseRad = 0.0f;
    float prevFootSin = 0.0f;
    float strafeSign = 1.0f;
    float strafeTimer = 0.0f;
    float hitFlashTimer = 0.0f;
    float hitRecoilTimer = 0.0f;
    Vec3 hitRecoilDir{0.0f, 0.0f, 0.0f};
    bool attackHitChecked = false;
    int comboCount = 0;
    bool comboFollowup = false;
    bool guarding = false;
    bool lungeAttack = false;

    bool isAlive() const { return state != KNIGHT_DEAD && hp > 0.0f; }
};

struct KnightStrikeEvent {
    size_t knightIndex = 0;
    float damage = 0.0f;
    Vec3 attackDir{0.0f, 0.0f, 1.0f};
};

struct StaticStrikeList {
    static constexpr size_t kMaxStrikes = 8;
    std::array<KnightStrikeEvent, kMaxStrikes> items{};
    size_t count = 0;

    void clear() { count = 0; }
    size_t size() const { return count; }
    bool empty() const { return count == 0; }
    void push_back(const KnightStrikeEvent& ev) {
        if (count < kMaxStrikes) {
            items[count++] = ev;
        }
    }
    const KnightStrikeEvent* begin() const { return items.data(); }
    const KnightStrikeEvent* end() const { return items.data() + count; }
};

struct KnightStepResult {
    int32_t audioFlags = AUDIO_NONE;
    StaticStrikeList strikes{};
};

/**
 * Manages Knight spawns, zone-aware Gatehouse/Staircase pursuit, separation steering,
 * telegraphed overhead cleave attacks, parry stagger, and death collapse.
 */
class KnightManager {
public:
    void configure(const KnightConfig& cfg);
    void reset();

    KnightStepResult update(float dt,
                            const Vec3& playerPos,
                            float playerRadius,
                            const PhysicsWorld& physics, bool playerInSanctuary = false,
                            bool playerExposed = false);

    void resolvePlayerCollision(Vec3& playerPos, float playerRadius, float playerHeight,
                                const PhysicsWorld& physics);

    void draw(Renderer& renderer) const;

    bool applyHit(size_t index,
                  float baseDamage,
                  float riposteMultiplier,
                  const Vec3& knockbackDir,
                  float knockbackImpulse,
                  bool& outKilled,
                  bool& outRiposte,
                  bool isFinisher = false);

    void triggerParryStagger(size_t index, const Vec3& pushDir);

    int getAliveCount() const;
    int getTotalCount() const { return static_cast<int>(knights_.size()); }
    float getNearestAliveHpNorm(const Vec3& playerPos, float maxHudDist = 18.0f) const;

    const std::vector<KnightEntity>& getKnights() const { return knights_; }
    std::vector<KnightEntity>& getKnightsMutable() { return knights_; }
    const KnightConfig& getConfig() const { return cfg_; }

private:
    Vec3 computePursuitTarget(const KnightEntity& knight,
                              const Vec3& playerPos,
                              const PhysicsWorld& physics) const;

    KnightConfig cfg_{};
    std::vector<KnightEntity> knights_;
};

}  // namespace psx
