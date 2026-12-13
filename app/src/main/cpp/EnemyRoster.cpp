#include "EnemyRoster.h"
#include "EnemyBrain.h"
#include "MeshAssetLoader.h"
#include "Terrain.h"
#include "ValeLevel.h"

#include <cmath>

namespace psx {

namespace {
constexpr float kGravity = 22.0f;
}

void EnemyRoster::buildMeshes(AAssetManager* /*assetManager*/) {
    destroyMeshes();
    auto makeBox = [](const Vec3& minB, const Vec3& maxB) -> GpuMesh {
        MeshData md;
        MeshBuilder::addBoxBounds(md, minB, maxB, 1.0f);
        return md.uploadToGpu();
    };
    MeshData ribs, skull, hood, arm, leg, lower, robe, mantle, mask, crown, eyes;
    auto section = [](MeshData& into, Vec3 at, Vec3 extent, uint32_t color) {
        MeshData unit;
        MeshBuilder::addDome(unit,1,5,9,true,{},{1,1},color);
        into.append(unit,Mat4::translation(at)*Mat4::scale(extent));
    };
    const auto bone = packRgba8(229,211,175), ink = packRgba8(22,21,32), gold = packRgba8(236,179,87);
    section(ribs,{0,.05f,0},{.07f,.32f,.078f},bone);
    for(int i=0;i<4;i++) section(ribs,{0,.03f+i*.07f,0},{.16f+.019f*i,.029f,.115f},bone);
    section(ribs,{0,-.18f,0},{.175f,.083f,.111f},bone);
    section(skull,{0,.16f,0},{.142f,.163f,.137f},bone);
    section(skull,{0,.038f,.065f},{.099f,.052f,.089f},bone);
    for (float x:{-.057f,.057f}) {
        section(skull,{x,.135f,.114f},{.047f,.046f,.023f},ink);
        section(eyes,{x,.136f,.145f},{.023f,.012f,.013f},0xffffffffu);
    }
    MeshBuilder::addLatheProfile(hood,{{.20f,-.277f},{.268f,-.218f},{.155f,-.019f},
        {.154f,.038f},{.082f,.135f},{.003f,.206f}},10);
    MeshBuilder::addLatheProfile(robe,{{.364f,-.89f},{.354f,-.832f},{.22f,-.38f},
        {.16f,-.12f},{.226f,.22f},{.12f,.342f}},12);
    MeshBuilder::addLatheProfile(robe,{{.367f,-.888f},{.36f,-.855f}},12,{},{1,1},gold);
    MeshBuilder::addLatheProfile(mantle,{{.31f,.136f},{.348f,.203f},{.18f,.366f}},12);
    section(mantle,{0,.24f,.266f},{.05f,.069f,.032f},gold);
    section(mask,{0,.13f,.068f},{.135f,.17f,.073f},ink);
    for(int i=0;i<9;i++){
        float a=i*kTwoPi/9;
        MeshData point;
        MeshBuilder::addCylinder(point,.046f,0,.131f+.048f*(i%2),5,1,true,{},{1,1},gold);
        crown.append(point,Mat4::rotationY(a)*Mat4::translation({0,.24f,.157f})*Mat4::rotationX(.33f));
    }
    section(arm,{0,-.122f,0},{.066f,.168f,.066f},bone);
    section(arm,{0,0,0},{.092f,.081f,.096f},gold);
    section(lower,{0,-.106f,0},{.055f,.162f,.056f},bone);
    section(lower,{0,-.23f,0},{.067f,.067f,.068f},bone);
    for(float y:{-.17f,-.53f}) section(leg,{0,y,0},{.064f,.196f,.061f},bone);
    section(leg,{0,-.35f,.022f},{.076f,.075f,.077f},gold);
    section(leg,{0,-.661f,.057f},{.082f,.062f,.135f},ink);
    torsoMesh_=ribs.uploadToGpu(); headMesh_=skull.uploadToGpu(); hatMesh_=hood.uploadToGpu();
    upperArmMesh_=arm.uploadToGpu(); lowerArmMesh_=lower.uploadToGpu(); legMesh_=leg.uploadToGpu();
    robe_=robe.uploadToGpu(); mantle_=mantle.uploadToGpu(); mask_=mask.uploadToGpu();
    crown_=crown.uploadToGpu(); eyes_=eyes.uploadToGpu();
    weaponSwordMesh_ = makeBox({-0.03f, -0.05f, -0.03f}, {0.03f, 0.72f, 0.03f});
    weaponBowMesh_   = makeBox({-0.03f, -0.45f, -0.04f}, {0.03f, 0.45f, 0.08f});
    weaponStaffMesh_ = makeBox({-0.035f,-0.25f, -0.035f},{0.035f,1.15f, 0.035f});
}

void EnemyRoster::destroyMeshes() {
    robe_.destroy(); mantle_.destroy(); mask_.destroy(); crown_.destroy(); eyes_.destroy();
    torsoMesh_.destroy();
    headMesh_.destroy();
    hatMesh_.destroy();
    upperArmMesh_.destroy();
    lowerArmMesh_.destroy();
    legMesh_.destroy();
    weaponSwordMesh_.destroy();
    weaponBowMesh_.destroy();
    weaponStaffMesh_.destroy();
}

void EnemyRoster::resetAll(bool populate) {
    enemies_.clear();
    nextId_ = 1;
    if (populate) spawnRealmEnemies();
}

void EnemyRoster::spawnValeEnemies(Vec3 cantor, bool silenced) {
    auto place = [&](EnemyArchetype type, float x, float z, float hp, float range) {
        EnemyEntity e;
        e.type=type;
        e.id=nextId_++;
        e.spawnPos=e.position={x,ValeLevel::height(x,z),z};
        e.hp=e.maxHp=hp;
        e.aggroRange=range;
        e.attackRange=type==ENEMY_SKELETON ? 2.1f : range-1;
        e.scale=type==ENEMY_CANTOR ? 1.36f : 1.0f;
        e.height=1.76f*e.scale;
        e.moveSpeed=type==ENEMY_CANTOR ? 2.3f : 3.1f;
        enemies_.push_back(e);
    };
    place(ENEMY_SKELETON,-17,-13,54,6);
    place(ENEMY_ARCHER,40,-31,48,10);
    place(ENEMY_WITCH,-47,-45,84,11);
    place(ENEMY_SKELETON,53,-40,63,8);
    place(ENEMY_CANTOR,cantor.x,cantor.z,138,14);
    if (silenced) restoreDefeated(1u << 4);
}

uint32_t EnemyRoster::defeatedMask() const {
    uint32_t mask=0;
    for (const auto& e:enemies_) if (!e.alive && e.id<=24) mask |= 1u << (e.id-1);
    return mask;
}
void EnemyRoster::restoreDefeated(uint32_t mask) {
    for (auto& e:enemies_) if (e.id<=24 && (mask & (1u << (e.id-1)))) {
        e.alive=false;
        e.hp=0;
        e.deadTimer=2;
    }
}
void EnemyRoster::interrupt(Vec3 origin, float radius, const PhysicsWorld& physics) {
    for (auto& e:enemies_) {
        if (!e.alive || (e.position-origin).lengthSq()>radius*radius ||
            !physics.hasLineOfSightXZ(origin,e.position,origin.y+.82f)) continue;
        e.castTimer=0;
        e.attackAnimTimer=0;
        e.staggerTimer=1.6f;
        e.cooldownTimer=1.9f;
        e.hitFlashTimer=.22f;
        e.velocity=(e.position-origin).normalized()*3;
    }
}

void EnemyRoster::spawnRealmEnemies() {
    auto add = [&](EnemyArchetype type, float x, float z) {
        EnemyEntity e;
        e.id = nextId_++;
        e.type = type;
        const float y = Terrain::sampleHeight(x, z);
        e.spawnPos = {x, y, z};
        e.position = e.spawnPos;
        switch (type) {
            case ENEMY_CANTOR: break; // Vale only
            case ENEMY_SKELETON:
                e.hp = e.maxHp = 65.0f;
                e.moveSpeed = 3.9f;
                e.attackRange = 2.0f;
                e.aggroRange = 18.0f;
                e.scale = 1.0f;
                break;
            case ENEMY_ARCHER:
                e.hp = e.maxHp = 55.0f;
                e.moveSpeed = 3.2f;
                e.attackRange = 16.0f;
                e.aggroRange = 22.0f;
                e.scale = 1.0f;
                break;
            case ENEMY_WITCH:
                e.hp = e.maxHp = 120.0f;
                e.moveSpeed = 3.4f;
                e.attackRange = 15.0f;
                e.aggroRange = 22.0f;
                e.scale = 1.08f;
                break;
            case ENEMY_WIZARD:
                e.hp = e.maxHp = 145.0f;
                e.moveSpeed = 3.1f;
                e.attackRange = 17.0f;
                e.aggroRange = 24.0f;
                e.scale = 1.12f;
                break;
            case BOSS_BLOOD_WITCH:
                e.hp = e.maxHp = 260.0f;
                e.moveSpeed = 2.85f;
                e.attackRange = 18.0f;
                e.aggroRange = 24.0f;
                e.radius = 0.65f;
                e.height = 2.6f;
                e.scale = 1.48f;
                break;
            case BOSS_ARCH_WIZARD:
                e.hp = e.maxHp = 300.0f;
                e.moveSpeed = 2.65f;
                e.attackRange = 22.0f;
                e.aggroRange = 26.0f;
                e.radius = 0.72f;
                e.height = 2.9f;
                e.scale = 1.56f;
                break;
        }
        enemies_.push_back(e);
    };

    // Zone 4: Cursed Village & Ash Graveyard
    add(ENEMY_SKELETON, -6.5f, -54.0f);
    add(ENEMY_SKELETON,  5.0f, -64.0f);
    add(ENEMY_ARCHER,  -16.0f, -72.0f);
    add(ENEMY_SKELETON, 18.0f, -82.0f);
    add(ENEMY_ARCHER,   12.0f, -94.0f);
    add(ENEMY_WITCH,    -4.0f, -104.0f);
    add(ENEMY_SKELETON, -56.0f, -87.0f);
    add(ENEMY_ARCHER,   -76.0f, -96.0f);

    // Zone 5: Witch's Swamp Forest
    add(ENEMY_SKELETON, -8.0f, -126.0f);
    add(ENEMY_WITCH,     7.5f, -136.0f);
    add(ENEMY_ARCHER,   -9.0f, -148.0f);
    add(BOSS_BLOOD_WITCH, 0.0f, -172.0f);
    add(ENEMY_SKELETON, 55.0f, -158.0f);
    add(ENEMY_WITCH,    67.0f, -166.0f);

    // Zone 6: Wizard's Obsidian Spire
    add(ENEMY_WIZARD,   -5.5f, -206.0f);
    add(ENEMY_ARCHER,    5.5f, -214.0f);
    add(ENEMY_WIZARD,  -26.0f, -217.0f);
    add(BOSS_ARCH_WIZARD, 0.0f, -242.0f);
    add(ENEMY_ARCHER, 42.0f, -255.0f);
    add(ENEMY_WIZARD, 56.0f, -273.0f);
}

void EnemyRoster::spawnSummonedSkeleton(const Vec3& pos) {
    if (enemies_.size() >= 28) return;
    EnemyEntity e;
    e.id = nextId_++;
    e.type = ENEMY_SKELETON;
    e.spawnPos = pos;
    e.position = pos;
    e.hp = e.maxHp = 45.0f;
    e.moveSpeed = 4.1f;
    e.attackRange = 1.9f;
    e.aggroRange = 24.0f;
    enemies_.push_back(e);
}

EnemyRosterStepResult EnemyRoster::update(float dt,
                                          const Vec3& playerPos,
                                          float playerRadius,
                                          bool playerInvulnerable,
                                          const PhysicsWorld& physics,
                                          ProjectileSystem& projectiles,
                                          bool playerExposed) {
    EnemyRosterStepResult res;
    res.bloodWitchDefeated = true;
    res.archWizardDefeated = true;
    std::vector<Vec3> pendingSummons;

    for (size_t i = 0; i < enemies_.size(); ++i) {
        EnemyEntity& e = enemies_[i];
        e.animTime += dt;
        if (!e.alive) {
            e.deadTimer += dt;
            e.animState = ANIM_DEAD;
            continue;
        }

        if (e.type == BOSS_BLOOD_WITCH) res.bloodWitchDefeated = false;
        if (e.type == BOSS_ARCH_WIZARD) res.archWizardDefeated = false;

        if (e.hitFlashTimer > 0.0f) e.hitFlashTimer = std::max(0.0f, e.hitFlashTimer - dt);
        if (e.cooldownTimer > 0.0f) e.cooldownTimer = std::max(0.0f, e.cooldownTimer - dt);
        if (e.attackAnimTimer > 0.0f) e.attackAnimTimer = std::max(0.0f, e.attackAnimTimer - dt);

        const Vec3 toPlayer = playerPos - e.position;
        const float distXZ = std::hypot(toPlayer.x, toPlayer.z);
        const bool isBoss = e.type == BOSS_BLOOD_WITCH || e.type == BOSS_ARCH_WIZARD || e.type == ENEMY_CANTOR;
        if (isBoss && distXZ <= e.aggroRange + 3) {
            res.activeBossHpNorm=e.hp/e.maxHp;
            res.activeBossType=e.type;
        }
        if (e.staggerTimer > 0.0f) {
            e.staggerTimer = std::max(0.0f, e.staggerTimer - dt);
            e.animState = ANIM_STAGGER;
            e.velocity.x *= 0.85f;
            e.velocity.z *= 0.85f;
            const MoveResult mv = physics.moveCapsule(e.position, e.velocity, e.radius, e.height, dt, e.grounded, kGravity, 0.45f);
            e.position = mv.position;
            e.velocity = mv.velocity;
            e.grounded = mv.grounded;
            continue;
        }

        if (distXZ > e.aggroRange) {
            e.velocity.x = 0.0f;
            e.velocity.z = 0.0f;
            e.castTimer = 0.0f;
            e.animState = ANIM_IDLE;
            continue;
        }

        const bool canSee = std::fabs(toPlayer.y) < 4.0f &&
            physics.hasLineOfSightXZ(e.position, playerPos, std::min(e.position.y, playerPos.y) + 0.35f);
        const float targetYaw = std::atan2(toPlayer.x, toPlayer.z);
        e.yaw = targetYaw;
        const Vec3 dirXZ = (distXZ > 0.05f) ? Vec3{toPlayer.x / distXZ, 0.0f, toPlayer.z / distXZ} : Vec3{0.0f, 0.0f, 1.0f};

        const bool ranged = e.type != ENEMY_SKELETON;
        const float spacing = ranged ? (e.type == BOSS_ARCH_WIZARD ? 10.5f : 9.0f) : e.attackRange;
        const bool ready = e.cooldownTimer <= 0.0f && distXZ <= e.attackRange &&
                           !playerInvulnerable && (ranged || std::fabs(toPlayer.y) < 1.6f);
        const EnemyTactics tactics = inferEnemyTactics(distXZ / spacing, canSee, ranged, ready, playerExposed);
        const bool attack = ready && canSee && tactics.attack >= 0.50f;

        if (!ranged) {
            if (e.castTimer > 0.0f) {
                e.velocity.x = 0;
                e.velocity.z = 0;
                e.castTimer = std::max(0.0f, e.castTimer - dt);
                if (e.castTimer == 0.0f) {
                    e.attackAnimTimer = 0.38f;
                    e.cooldownTimer = 1.10f;
                    if (canSee && distXZ < e.attackRange && std::fabs(toPlayer.y) < 1.6f &&
                        !playerInvulnerable) {
                        res.playerDamage += 12.0f;
                        res.hitSourcePos = e.position;
                        e.cooldownTimer = 1.38f;
                    }
                }
            } else if (attack) {
                e.velocity.x = 0.0f;
                e.velocity.z = 0.0f;
                e.castTimer = e.windup = 0.48f;
            } else {
                e.velocity.x = dirXZ.x * e.moveSpeed * tactics.advance;
                e.velocity.z = dirXZ.z * e.moveSpeed * tactics.advance;
            }
        } else {
            const float side = (e.id % 2 == 0) ? 1.0f : -1.0f;
            const Vec3 flank{-dirXZ.z * side, 0.0f, dirXZ.x * side};
            const Vec3 steering = (dirXZ * tactics.advance + flank * tactics.strafe) * e.moveSpeed;
            e.velocity.x = steering.x;
            e.velocity.z = steering.z;

            bool releaseCast = false;
            if (e.castTimer > 0.0f) {
                e.castTimer = std::max(0.0f, e.castTimer - dt);
                e.velocity.x = e.velocity.z = 0.0f;
                releaseCast = e.castTimer == 0.0f && canSee && distXZ <= e.attackRange + 1.0f;
                if (e.castTimer == 0.0f && !releaseCast) e.cooldownTimer = 0.55f;
            } else if (attack) {
                e.castTimer = e.windup = isBoss ? .85f : .65f;
                if (e.type != ENEMY_ARCHER) res.audioFlags |= AUDIO_MAGIC_CAST;
            }
            if (releaseCast) {
                e.attackAnimTimer = 0.38f;
                const Vec3 muzzle = {e.position.x, e.position.y + e.height * 0.65f, e.position.z};
                const Vec3 aim = (Vec3{playerPos.x, playerPos.y + 1.05f, playerPos.z} - muzzle).normalized();

                if (e.type == ENEMY_ARCHER) {
                    projectiles.spawn(PROJ_ARROW, muzzle, aim * 16.5f, 14.0f, true, 0.0f, e.id);
                    e.cooldownTimer = 1.95f;
                } else if (e.type == ENEMY_CANTOR) {
                    if (e.phase == 1 && e.hp <= e.maxHp * .60f) {
                        e.phase = 2;
                        res.audioFlags |= AUDIO_BOSS_PHASE;
                    }
                    if (e.phase == 2 && ++e.casts % 2) {
                        projectiles.spawn(PROJ_GROUND_SIGIL,playerPos,{},17);
                    } else {
                        projectiles.spawn(PROJ_HEX_BOLT,muzzle,aim*8.2f,13,true,.85f,e.id);
                    }
                    e.cooldownTimer = e.phase == 1 ? 2.15f : 1.6f;
                } else if (e.type == ENEMY_WITCH) {
                    projectiles.spawn(PROJ_HEX_BOLT, muzzle, aim * 11.5f, 18.0f, true, 1.4f, e.id);
                    e.cooldownTimer = 2.25f;
                } else if (e.type == ENEMY_WIZARD) {
                    projectiles.spawn(PROJ_ARCANE_ORB, muzzle, aim * 10.5f, 22.0f, true, 2.2f, e.id);
                    e.cooldownTimer = 2.35f;
                } else if (e.type == BOSS_BLOOD_WITCH) {
                    // 3-bolt spread hex fan
                    for (int k = -1; k <= 1; ++k) {
                        const float ang = static_cast<float>(k) * 0.24f;
                        const Vec3 fan = {
                            aim.x * std::cos(ang) - aim.z * std::sin(ang),
                            aim.y,
                            aim.x * std::sin(ang) + aim.z * std::cos(ang)
                        };
                        projectiles.spawn(PROJ_HEX_BOLT, muzzle, fan * 9.5f, 15.0f, true, 1.45f, e.id);
                    }
                    if (e.hp < e.maxHp * 0.55f && e.phase == 1) {
                        e.phase = 2;
                        res.audioFlags |= AUDIO_BOSS_PHASE;
                        pendingSummons.push_back({e.position.x - 3.5f, e.position.y, e.position.z + 2.0f});
                        pendingSummons.push_back({e.position.x + 3.5f, e.position.y, e.position.z + 2.0f});
                    }
                    e.cooldownTimer = (e.phase == 2) ? 2.75f : 3.1f;
                } else if (e.type == BOSS_ARCH_WIZARD) {
                    // Homing arcane orb + telegraphed ground sigil under player!
                    projectiles.spawn(PROJ_ARCANE_ORB, muzzle, aim * 9.4f, 21.0f, true, 2.0f, e.id);
                    if (e.phase == 2 && e.casts % 2 == 1) {
                        projectiles.spawn(PROJ_GROUND_SIGIL, playerPos, {}, 19.0f);
                    }
                    ++e.casts;
                    if (e.hp < e.maxHp * 0.5f && e.phase == 1) {
                        res.audioFlags |= AUDIO_BOSS_PHASE;
                        e.phase = 2;
                    }
                    e.cooldownTimer = (e.phase == 2) ? 2.65f : 3.15f;
                }
            }
        }

        Vec3 pCopy = playerPos;
        physics.separateAlongWalls(e.position, e.radius, e.height, pCopy, playerRadius, 0.0f, 1.0f);
        for (size_t j = 0; j < i; ++j) {
            if (!enemies_[j].alive) continue;
            EnemyEntity& other = enemies_[j];
            physics.separateAlongWalls(e.position, e.radius, e.height,
                                       other.position, other.radius, other.height, 0.5f);
        }

        const MoveResult mv = physics.moveCapsule(e.position, e.velocity, e.radius, e.height, dt, e.grounded, kGravity, 0.48f);
        e.position = mv.position;
        e.velocity = mv.velocity;
        e.grounded = mv.grounded;

        if (e.attackAnimTimer > 0.0f) {
            e.animState = ANIM_ATTACK;
        } else if (e.castTimer > 0.0f) {
            e.animState = ANIM_WINDUP;
        } else if (std::hypot(e.velocity.x, e.velocity.z) > 0.25f) {
            e.animState = ANIM_MOVE;
        } else {
            e.animState = ANIM_IDLE;
        }
    }

    for (const Vec3& sp : pendingSummons) {
        spawnSummonedSkeleton(sp);
    }

    return res;
}

bool EnemyRoster::applyPlayerSwordHit(const Vec3& origin,
                                      const Vec3& forward,
                                      float reach,
                                      float arcCos,
                                      float damage,
                                      PlayerController& player,
                                      const PhysicsWorld& physics,
                                      int& kills, Vec3& impact) {
    kills = 0;
    bool hitAny = false;
    for (auto& e : enemies_) {
        if (!e.alive) continue;
        const int hitKey = 10000 + e.id;
        if (!player.canHitKnightThisSwing(hitKey)) continue;
        const Vec3 toE = {e.position.x - origin.x, 0.0f, e.position.z - origin.z};
        const float dist = toE.length();
        if (dist > reach + e.radius || std::fabs(e.position.y - origin.y) > 2.4f ||
            !physics.hasLineOfSightXZ(origin, e.position, std::min(e.position.y, origin.y) + 0.26f)) continue;
        const Vec3 dir = (dist > 0.01f) ? (toE / dist) : forward;
        if (Vec3::dot(dir, forward) < arcCos && dist > 1.0f) continue;

        player.markKnightHitThisSwing(hitKey);
        e.hp -= damage;
        e.hitFlashTimer = 0.16f;
        impact = e.position+Vec3{0,e.height*.6f,0};
        if (e.type < BOSS_BLOOD_WITCH) {
            e.staggerTimer = .31f;
            e.castTimer = 0;
        } else e.staggerTimer = .095f;
        e.velocity.x = dir.x * 5.2f;
        e.velocity.z = dir.z * 5.2f;
        hitAny = true;
        if (e.hp <= 0.0f) {
            e.hp = 0.0f;
            e.alive = false;
            ++kills;
        }
    }
    return hitAny;
}

void EnemyRoster::resolvePlayerCollision(Vec3& position, float radius, float height, const PhysicsWorld& physics) {
    for (EnemyEntity& enemy : enemies_) {
        if (!enemy.alive) continue;
        physics.separateAlongWalls(position, radius, height, enemy.position,
                                   enemy.radius, enemy.height, 0.78f);
    }
}

std::optional<Vec3> EnemyRoster::liveCasterCenter(int id) const {
    for (const EnemyEntity& enemy : enemies_) {
        if (enemy.id == id && enemy.alive) {
            return enemy.position + Vec3{0, enemy.height * 0.55f, 0};
        }
    }
    return std::nullopt;
}

int EnemyRoster::checkDeflectedProjectiles(ProjectileSystem& projectiles) {
    int kills = 0;
    for (auto& p : projectiles.getProjectiles()) {
        if (!p.active || !p.deflected) continue;
        EnemyEntity* hit = nullptr;
        float firstHit = 2.0f;
        const Vec3 segment = p.position - p.previousPosition;
        const float lengthSq = std::max(segment.lengthSq(), 1e-6f);
        for (auto& enemy : enemies_) {
            if (!enemy.alive) continue;
            const Vec3 center = enemy.position + Vec3{0, enemy.height * 0.55f, 0};
            const Vec3 from = center - p.previousPosition;
            const float along = clampf(Vec3::dot(from, segment) / lengthSq, 0.0f, 1.0f);
            const float radius = enemy.radius + p.radius + 0.35f;
            if (along < firstHit && (from - segment * along).lengthSq() <= radius * radius) {
                hit = &enemy;
                firstHit = along;
            }
        }
        if (!hit) continue;
        hit->hp = std::max(0.0f, hit->hp - p.damage);
        hit->hitFlashTimer = 0.22f;
        hit->staggerTimer = 0.72f;
        hit->castTimer = 0.0f;
        hit->cooldownTimer = std::max(hit->cooldownTimer, 1.1f);
        if (hit->hp == 0.0f) {
            hit->alive = false;
            ++kills;
        }
        p.active = false;
    }
    return kills;
}

void EnemyRoster::draw(Renderer& renderer, float timeSec) const {
    const GLuint tex = renderer.getTexture(TextureId::VertexColor);
    auto drawPart = [&](const GpuMesh& mesh, const Mat4& model, const Vec4& tint, float glow = 0) {
        if (!mesh.isValid()) return;
        RenderBatch b;
        b.textureId = tex;
        b.mesh = &mesh;
        b.model = model;
        b.tint = tint;
        b.emission = glow;
        b.doubleSided = true;
        renderer.drawWorldBatch(b);
    };

    for (const auto& e : enemies_) {
        if ((!e.alive && e.deadTimer > 1.5f) || !renderer.visible(e.position,3,54)) continue;
        if (e.alive) renderer.drawShadow(e.position,.64f*e.scale);

        Vec4 baseTint = {0.92f, 0.90f, 0.85f, 1.0f};
        Vec4 accentTint = {0.65f, 0.62f, 0.58f, 1.0f};
        bool hasHat = false;
        switch (e.type) {
            case ENEMY_SKELETON:
                baseTint = {0.92f, 0.90f, 0.85f, 1.0f};
                accentTint = {0.72f, 0.70f, 0.65f, 1.0f};
                break;
            case ENEMY_ARCHER:
                baseTint = {0.82f, 0.90f, 0.80f, 1.0f};
                accentTint = {0.42f, 0.55f, 0.38f, 1.0f};
                break;
            case ENEMY_WITCH:
                baseTint = {0.72f, 0.95f, 0.78f, 1.0f};
                accentTint = {0.35f, 0.60f, 0.40f, 1.0f};
                hasHat = true;
                break;
            case ENEMY_WIZARD:
                baseTint = {0.82f, 0.72f, 1.00f, 1.0f};
                accentTint = {0.45f, 0.35f, 0.78f, 1.0f};
                hasHat = true;
                break;
            case BOSS_BLOOD_WITCH:
                baseTint = {1.00f, 0.42f, 0.55f, 1.0f};
                accentTint = {0.65f, 0.15f, 0.28f, 1.0f};
                hasHat = true;
                break;
            case ENEMY_CANTOR:
                baseTint = {.13f,.23f,.30f,1};
                accentTint = {.94f,.67f,.28f,1};
                hasHat = true;
                break;
            case BOSS_ARCH_WIZARD:
                baseTint = {0.95f, 0.45f, 1.00f, 1.0f};
                accentTint = {0.55f, 0.18f, 0.72f, 1.0f};
                hasHat = true;
                break;
        }
        if (e.hitFlashTimer > 0.0f) {
            baseTint = {1.0f, 0.25f, 0.25f, 1.0f};
            accentTint = {1.0f, 0.25f, 0.25f, 1.0f};
        }

        const float phase = samplePoseTime(e.animTime) + static_cast<float>(e.id) * 0.73f;
        float bobY = 0.0f;
        if (e.alive && (e.type == ENEMY_WITCH || e.type == BOSS_BLOOD_WITCH || e.type == BOSS_ARCH_WIZARD)) {
            bobY = 0.12f + 0.10f * std::sin(samplePoseTime(timeSec) * 3.2f + static_cast<float>(e.id));
        }

        if (e.type==ENEMY_CANTOR) bobY=.21f+.12f*std::sin(timeSec*3);
        float pelvisY = 0.0f;
        float collapsePitch = 0.0f;
        float torsoPitch = 0.0f;
        float torsoYaw = 0.0f;
        float headPitch = 0.0f;
        float headYaw = 0.0f;
        float armLPitch = 0.0f;
        float armLYaw = 0.0f;
        float forearmLPitch = -0.25f;
        float armRPitch = 0.0f;
        float armRYaw = 0.0f;
        float forearmRPitch = -0.25f;
        float legLPitch = 0.0f;
        float legRPitch = 0.0f;

        switch (e.animState) {
            case ANIM_IDLE: {
                pelvisY = 0.02f * std::sin(phase * 2.4f);
                torsoPitch = 0.04f * std::sin(phase * 2.4f);
                headYaw = 0.18f * std::sin(phase * 1.1f);
                armLPitch = 0.06f * std::sin(phase * 2.4f + 0.5f);
                armRPitch = -0.06f * std::sin(phase * 2.4f + 0.5f);
                break;
            }
            case ANIM_MOVE: {
                const float stride = std::sin(phase * 8.5f);
                pelvisY = 0.05f * std::abs(stride);
                torsoPitch = 0.12f;
                torsoYaw = 0.08f * stride;
                legLPitch = 0.58f * stride;
                legRPitch = -0.58f * stride;
                armLPitch = -0.48f * stride;
                armRPitch = 0.48f * stride;
                forearmLPitch = -0.45f;
                forearmRPitch = -0.45f;
                break;
            }
            case ANIM_WINDUP: {
                torsoPitch = -0.18f;
                torsoYaw = -0.22f;
                armRPitch = -1.55f;
                forearmRPitch = -0.50f;
                armLPitch = -0.35f;
                break;
            }
            case ANIM_ATTACK: {
                const float t = clampf(1.0f - (samplePoseTime(e.attackAnimTimer, 16.0f) / 0.38f), 0.0f, 1.0f);
                torsoPitch = -0.15f + 0.42f * t;
                torsoYaw = -0.20f + 0.50f * t;
                armRPitch = -1.55f + 2.45f * t;
                forearmRPitch = -0.50f + 0.30f * t;
                armLPitch = -0.30f + 0.45f * t;
                break;
            }
            case ANIM_STAGGER: {
                torsoPitch = -0.35f;
                headPitch = -0.28f;
                armLPitch = -0.75f;
                armLYaw = -0.35f;
                armRPitch = -0.75f;
                armRYaw = 0.35f;
                break;
            }
            case ANIM_DEAD: {
                const float t = clampf(e.deadTimer / 0.45f, 0.0f, 1.0f);
                collapsePitch = 1.52f * t;
                pelvisY = -0.65f * t;
                armLPitch = -0.45f * t;
                armRPitch = -0.45f * t;
                break;
            }
        }

        const Mat4 rootMat = Mat4::translation({e.position.x, e.position.y + bobY + pelvisY, e.position.z}) *
                             Mat4::rotationY(e.yaw) *
                             Mat4::rotationX(collapsePitch) *
                             Mat4::scale({e.scale, e.scale, e.scale});

        const Mat4 torsoMat = rootMat * Mat4::translation({0.0f, 0.95f, 0.0f}) *
                              Mat4::rotationX(torsoPitch) * Mat4::rotationY(torsoYaw);
        drawPart(hasHat ? robe_ : torsoMesh_, torsoMat, baseTint);
        if(e.type!=ENEMY_SKELETON) drawPart(mantle_,torsoMat,accentTint);

        const Mat4 headMat = torsoMat * Mat4::translation({0.0f, 0.34f, 0.0f}) *
                             Mat4::rotationY(headYaw) * Mat4::rotationX(headPitch);
        drawPart(hasHat ? mask_ : headMesh_, headMat, hasHat ? Vec4{1,1,1,1} : baseTint);
        drawPart(eyes_,headMat,e.castTimer > 0 ? Vec4{1,.32f,.07f,1} : Vec4{.47f,1,.91f,1},1);
        if (e.type>=BOSS_BLOOD_WITCH) {
            drawPart(crown_,headMat,{1,1,1,1});
            renderer.drawHalo(e.position+Vec3{0,1.81f*e.scale+bobY,0},.43f*e.scale,accentTint,timeSec);
        }
        if(e.castTimer>0)
            renderer.drawHalo(e.position+Vec3{0,.10f,0},.82f*e.scale,{1,.37f,.08f,1},-timeSec*2);
        if (hasHat) {
            drawPart(hatMesh_, headMat * Mat4::translation({0.0f, 0.24f, 0.0f}), accentTint);
        }

        const Mat4 armLMat = torsoMat * Mat4::translation({-0.27f, 0.24f, 0.0f}) *
                             Mat4::rotationX(armLPitch) * Mat4::rotationY(armLYaw);
        drawPart(upperArmMesh_, armLMat, accentTint);
        const Mat4 forearmLMat = armLMat * Mat4::translation({0.0f, -0.28f, 0.0f}) *
                                 Mat4::rotationX(forearmLPitch);
        drawPart(lowerArmMesh_, forearmLMat, baseTint);

        const Mat4 armRMat = torsoMat * Mat4::translation({0.27f, 0.24f, 0.0f}) *
                             Mat4::rotationX(armRPitch) * Mat4::rotationY(armRYaw);
        drawPart(upperArmMesh_, armRMat, accentTint);
        const Mat4 forearmRMat = armRMat * Mat4::translation({0.0f, -0.28f, 0.0f}) *
                                 Mat4::rotationX(forearmRPitch);
        drawPart(lowerArmMesh_, forearmRMat, baseTint);

        const Mat4 weaponMat = forearmRMat * Mat4::translation({0.0f, -0.24f, 0.06f}) *
                               Mat4::rotationX(0.35f);
        if (e.type == ENEMY_SKELETON) {
            drawPart(weaponSwordMesh_, weaponMat, {0.85f, 0.88f, 0.92f, 1.0f});
        } else if (e.type == ENEMY_ARCHER) {
            drawPart(weaponBowMesh_, weaponMat, {0.62f, 0.44f, 0.26f, 1.0f});
        } else {
            drawPart(weaponStaffMesh_, weaponMat, accentTint);
        }

        if (hasHat) continue;
        const Mat4 legLMat = rootMat * Mat4::translation({-0.12f, 0.72f, 0.0f}) *
                             Mat4::rotationX(legLPitch);
        drawPart(legMesh_, legLMat, accentTint);

        const Mat4 legRMat = rootMat * Mat4::translation({0.12f, 0.72f, 0.0f}) *
                             Mat4::rotationX(legRPitch);
        drawPart(legMesh_, legRMat, accentTint);
    }
}

int EnemyRoster::countAlive() const {
    int c = 0;
    for (const auto& e : enemies_) {
        if (e.alive) ++c;
    }
    return c;
}

}  // namespace psx
