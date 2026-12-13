#pragma once

#include <optional>

#include <android/asset_manager.h>
#include <vector>

#include "GameTypes.h"
#include "MeshBuilder.h"
#include "PhysicsWorld.h"
#include "PlayerSword.h"
#include "ProjectileSystem.h"
#include "Renderer.h"

namespace psx {

enum EnemyArchetype : int32_t {
    ENEMY_SKELETON = 0,
    ENEMY_ARCHER = 1,
    ENEMY_WITCH = 2,
    ENEMY_WIZARD = 3,
    BOSS_BLOOD_WITCH = 4,
    BOSS_ARCH_WIZARD = 5,
    ENEMY_CANTOR = 6
};

enum EnemyAnimState : int32_t {
    ANIM_IDLE = 0,
    ANIM_MOVE = 1,
    ANIM_WINDUP = 2,
    ANIM_ATTACK = 3,
    ANIM_STAGGER = 4,
    ANIM_DEAD = 5
};

struct EnemyEntity {
    int id = 0;
    EnemyArchetype type = ENEMY_SKELETON;
    Vec3 spawnPos = {0.0f, 0.0f, 0.0f};
    Vec3 position = {0.0f, 0.0f, 0.0f};
    Vec3 velocity = {0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;
    float radius = 0.45f;
    float height = 1.85f;
    float scale = 1.0f;
    float hp = 65.0f;
    float maxHp = 65.0f;
    float moveSpeed = 3.6f;
    float attackRange = 2.0f;
    float aggroRange = 18.0f;
    float cooldownTimer = 0.0f;
    float staggerTimer = 0.0f;
    float hitFlashTimer = 0.0f;
    float hitRecoilTimer = 0.0f;
    Vec3 hitRecoilDir{0.0f, 0.0f, 0.0f};
    float castTimer = 0.0f;
    float windup = .48f;
    float animTime = 0.0f;
    float attackAnimTimer = 0.0f;
    float deadTimer = 0.0f;
    float poiseCooldown = 0.0f;
    EnemyAnimState animState = ANIM_IDLE;
    bool grounded = true;
    bool alive = true;
    bool comboFollowup = false;
    bool isVale = false;
    int phase = 1;
    int casts = 0;
};

struct EnemyRosterStepResult {
    float playerDamage = 0.0f;
    Vec3 hitSourcePos = {0.0f, 0.0f, 0.0f};
    int32_t audioFlags = AUDIO_NONE;
    int killsDelta = 0;
    bool bloodWitchDefeated = false;
    bool archWizardDefeated = false;
    float activeBossHpNorm = -1.0f;
    int activeBossType = -1;
};

class EnemyRoster {
public:
    void buildMeshes(AAssetManager* assetManager);
    void destroyMeshes();
    void resetAll(bool populate = true);

    void spawnRealmEnemies();
    void spawnValeEnemies(Vec3 cantor, bool silenced);
    void interrupt(Vec3 origin, float radius, const PhysicsWorld& physics);
    void restoreDefeated(uint32_t mask);
    uint32_t defeatedMask() const;
    void spawnSummonedSkeleton(const Vec3& pos);

    EnemyRosterStepResult update(float dt,
                                 const Vec3& playerPos,
                                 float playerRadius,
                                 bool playerInvulnerable,
                                 const PhysicsWorld& physics,
                                 ProjectileSystem& projectiles,
                                 bool playerExposed = false);

    bool applyPlayerSwordHit(const Vec3& origin,
                             const Vec3& forward,
                             float reach,
                             float arcCos,
                             float damage,
                             PlayerController& player,
                             const PhysicsWorld& physics,
                             int& kills, Vec3& impact,
                             bool isFinisher = false);

    void resolvePlayerCollision(Vec3& position, float radius, float height, const PhysicsWorld& physics);
    int checkDeflectedProjectiles(ProjectileSystem& projectiles);
    std::optional<Vec3> liveCasterCenter(int id) const;

    void draw(Renderer& renderer, float timeSec) const;

    const std::vector<EnemyEntity>& getEnemies() const { return enemies_; }
    int countAlive() const;

private:
    std::vector<EnemyEntity> enemies_;
    int nextId_ = 1;
    GpuMesh robe_, mantle_, mask_, crown_, eyes_;
    GpuMesh torsoMesh_;
    GpuMesh headMesh_;
    GpuMesh hatMesh_;
    GpuMesh upperArmMesh_;
    GpuMesh lowerArmMesh_;
    GpuMesh legMesh_;
    GpuMesh weaponSwordMesh_;
    GpuMesh weaponBowMesh_;
    GpuMesh weaponStaffMesh_;
};

}  // namespace psx
