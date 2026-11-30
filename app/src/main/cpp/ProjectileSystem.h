#pragma once

#include <array>

#include "GameTypes.h"
#include "MeshBuilder.h"
#include "PhysicsWorld.h"
#include "Renderer.h"

namespace psx {

class EnemyRoster;

enum ProjectileType : int32_t {
    PROJ_ARROW = 0,
    PROJ_HEX_BOLT = 1,
    PROJ_ARCANE_ORB = 2,
    PROJ_GROUND_SIGIL = 3
};

struct Projectile {
    bool active = false;
    bool hostile = true;
    bool deflected = false;
    ProjectileType type = PROJ_ARROW;
    Vec3 position = {0.0f, 0.0f, 0.0f};
    Vec3 velocity = {0.0f, 0.0f, 0.0f};
    Vec3 origin{};
    Vec3 previousPosition{};
    int casterId = 0;
    float radius = 0.35f;
    float damage = 14.0f;
    float lifeSec = 0.0f;
    float maxLifeSec = 4.0f;
    float homingStrength = 0.0f;
    bool detonated = false;
};

enum class ProjectileGuard { None, Held, Timed };

struct ProjectileUpdateResult {
    float playerDamage = 0.0f;
    Vec3 hitSourcePos = {0.0f, 0.0f, 0.0f};
    float guardChip = 0.0f;
    Vec3 guardPushDir{};
    bool guardImpact = false;
    bool deflectedAny = false;
};

class ProjectileSystem {
public:
    static constexpr size_t kMaxProjectiles = 32;

    void buildMeshes();
    void destroyMeshes();
    void clear();

    void spawn(ProjectileType type,
               const Vec3& pos,
               const Vec3& vel,
               float damage,
               bool hostile = true,
               float homingStrength = 0.0f,
               int casterId = 0);

    ProjectileUpdateResult update(float dt,
                                  const Vec3& playerPos,
                                  float playerRadius,
                                  float playerHeight,
                                  ProjectileGuard guard,
                                  const Vec3& playerForward,
                                  bool playerInvulnerable,
                                  const PhysicsWorld& physics,
                                  const EnemyRoster* casters = nullptr);

    void draw(Renderer& renderer, float timeSec) const;

    std::array<Projectile, kMaxProjectiles>& getProjectiles() { return projectiles_; }
    const std::array<Projectile, kMaxProjectiles>& getProjectiles() const { return projectiles_; }

private:
    std::array<Projectile, kMaxProjectiles> projectiles_{};
    GpuMesh orbMesh_;
    GpuMesh arrowMesh_;
    GpuMesh sigilMesh_;
};

}  // namespace psx
