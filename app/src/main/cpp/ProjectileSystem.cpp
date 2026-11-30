#include "ProjectileSystem.h"
#include "EnemyRoster.h"

#include <cmath>

namespace psx {

void ProjectileSystem::buildMeshes() {
    destroyMeshes();

    // Glowing diamond/crystal orb for Witch hexes & Wizard arcane orbs
    MeshData orb;
    MeshBuilder::addBoxBounds(orb, {-0.18f, -0.18f, -0.18f}, {0.18f, 0.18f, 0.18f}, 1.0f);
    orbMesh_ = orb.uploadToGpu();

    // Elongated dark arrow bolt
    MeshData arrow;
    MeshBuilder::addBoxBounds(arrow, {-0.05f, -0.05f, -0.45f}, {0.05f, 0.05f, 0.45f}, 1.0f);
    arrowMesh_ = arrow.uploadToGpu();

    // Flat ground sigil ring
    MeshData sigil;
    MeshBuilder::addBoxBounds(sigil, {-2.2f, 0.02f, -2.2f}, {2.2f, 0.12f, 2.2f}, 1.0f);
    sigilMesh_ = sigil.uploadToGpu();
}

void ProjectileSystem::destroyMeshes() {
    orbMesh_.destroy();
    arrowMesh_.destroy();
    sigilMesh_.destroy();
}

void ProjectileSystem::clear() {
    for (auto& p : projectiles_) {
        p = Projectile{};
    }
}

void ProjectileSystem::spawn(ProjectileType type,
                             const Vec3& pos,
                             const Vec3& vel,
                             float damage,
                             bool hostile,
                             float homingStrength,
                             int casterId) {
    for (auto& p : projectiles_) {
        if (!p.active) {
            p.active = true;
            p.hostile = hostile;
            p.deflected = false;
            p.type = type;
            p.position = pos;
            p.origin = pos;
            p.previousPosition = pos;
            p.casterId = casterId;
            p.velocity = vel;
            p.damage = damage;
            p.lifeSec = 0.0f;
            p.maxLifeSec = (type == PROJ_GROUND_SIGIL) ? 1.15f : 4.5f;
            p.radius = (type == PROJ_GROUND_SIGIL) ? 2.35f : (type == PROJ_ARROW ? 0.28f : 0.40f);
            p.homingStrength = homingStrength;
            p.detonated = false;
            return;
        }
    }
}

ProjectileUpdateResult ProjectileSystem::update(float dt,
                                                const Vec3& playerPos,
                                                float playerRadius,
                                                float playerHeight,
                                                ProjectileGuard guard,
                                                const Vec3& playerForward,
                                                bool playerInvulnerable,
                                                const PhysicsWorld& physics,
                                                const EnemyRoster* casters) {
    ProjectileUpdateResult out;
    const bool guardWasTimed = guard == ProjectileGuard::Timed;
    const Vec3 playerCenter = {playerPos.x, playerPos.y + playerHeight * 0.58f, playerPos.z};

    for (auto& p : projectiles_) {
        if (!p.active) continue;
        p.lifeSec += dt;

        if (p.type == PROJ_GROUND_SIGIL) {
            if (p.lifeSec >= p.maxLifeSec && !p.detonated) {
                p.detonated = true;
                const float distXZ = std::hypot(playerPos.x - p.position.x, playerPos.z - p.position.z);
                if (distXZ <= p.radius && std::fabs(playerPos.y - p.position.y) < 1.8f && !playerInvulnerable) {
                    out.playerDamage += p.damage;
                    out.hitSourcePos = p.position;
                }
                p.active = false;
            }
            continue;
        }

        if (p.lifeSec >= p.maxLifeSec) {
            p.active = false;
            continue;
        }

        const auto caster = casters && p.casterId ? casters->liveCasterCenter(p.casterId) : std::nullopt;
        if (p.homingStrength > 0.01f && (p.hostile || caster.has_value())) {
            const Vec3 target = p.hostile ? playerCenter : *caster;
            const Vec3 toTarget = (target - p.position).normalized();
            const float spd = p.velocity.length();
            if (spd > 0.1f) {
                Vec3 dir = p.velocity / spd;
                dir = (dir + toTarget * (p.homingStrength * dt)).normalized();
                p.velocity = dir * spd;
            }
        }

        const Vec3 previous = p.position;
        p.previousPosition = previous;
        p.position += p.velocity * dt;
        if (physics.blocksProjectile(previous, p.position, p.radius * 0.48f)) {
            p.active = false;
            continue;
        }

        // World floor impact
        const float floorY = physics.sampleFloorHeight(p.position.x, p.position.z, 0.2f, p.position.y + 1.0f);
        if (p.position.y <= floorY + 0.05f) {
            p.active = false;
            continue;
        }

        if (p.hostile) {
            const Vec3 travel = p.position - previous;
            const float along = clampf(Vec3::dot(playerCenter - previous, travel) /
                                           std::max(travel.lengthSq(), 1e-6f), 0.0f, 1.0f);
            const float dist = (previous + travel * along - playerCenter).length();
            const Vec3 towardSource{previous.x - playerCenter.x, 0.0f, previous.z - playerCenter.z};
            const bool magic = p.type == PROJ_HEX_BOLT || p.type == PROJ_ARCANE_ORB;
            const float incoming = Vec3::dot(playerForward, towardSource.normalized());
            const bool canBlock = guard != ProjectileGuard::None && incoming >= (magic ? -0.24f : 0.15f);
            if (dist > playerRadius + p.radius + (canBlock ? 0.83f : 0.0f)) continue;
            if (!playerInvulnerable && canBlock) {
                out.guardImpact = true;
                out.guardPushDir = -towardSource.normalized();
                if (magic) {
                    p.hostile = false;
                    p.deflected = true;
                    p.position = previous + travel * along;
                    p.previousPosition = p.position;
                    const Vec3 toCaster = caster.value_or(p.origin) - p.position;
                    const float speed = std::max(17.0f, p.velocity.length() * 1.35f);
                    const Vec3 returnDir = toCaster.lengthSq() > 0.01f ? toCaster.normalized()
                                                                      : -p.velocity.normalized();
                    p.velocity = returnDir * speed;
                    p.damage *= guardWasTimed ? 3.75f : 3.0f;
                    p.homingStrength = 15.0f;
                    p.lifeSec = 0.0f;
                    out.deflectedAny = true;
                    continue;
                }
                guard = ProjectileGuard::None;
                out.guardChip += p.damage * 0.16f;
            } else if (!playerInvulnerable) {
                out.playerDamage += p.damage;
                out.hitSourcePos = previous;
            }
            p.active = false;
        }
    }

    return out;
}

void ProjectileSystem::draw(Renderer& renderer, float timeSec) const {
    const GLuint whiteTex = renderer.getTexture(TextureId::ArchStone);
    for (const auto& p : projectiles_) {
        if (!p.active) continue;
        RenderBatch b;
        b.textureId = whiteTex;
        b.metallic = 0.5f;
        if (p.type == PROJ_GROUND_SIGIL) {
            b.mesh = &sigilMesh_;
            const float pulse = 0.85f + 0.25f * std::sin(timeSec * 16.0f);
            b.model = Mat4::translation(p.position) * Mat4::scale({pulse, 1.0f, pulse});
            b.tint = {0.82f, 0.25f, 1.0f, 1.0f};
        } else if (p.type == PROJ_ARROW) {
            b.mesh = &arrowMesh_;
            const float yaw = std::atan2(p.velocity.x, p.velocity.z);
            b.model = Mat4::translation(p.position) * Mat4::rotationY(yaw);
            b.tint = {0.72f, 0.68f, 0.58f, 1.0f};
        } else {
            b.mesh = &orbMesh_;
            b.model = Mat4::translation(p.position) * Mat4::rotationY(timeSec * 6.0f) * Mat4::rotationX(timeSec * 4.5f);
            if (p.deflected) {
                b.tint = {1.0f, 0.90f, 0.35f, 1.0f};
            } else if (p.type == PROJ_HEX_BOLT) {
                b.tint = {0.32f, 0.98f, 0.42f, 1.0f};
            } else {
                b.tint = {0.78f, 0.30f, 1.0f, 1.0f};
            }
        }
        if (b.mesh && b.mesh->isValid()) {
            renderer.drawWorldBatch(b);
        }
    }
}

}  // namespace psx
