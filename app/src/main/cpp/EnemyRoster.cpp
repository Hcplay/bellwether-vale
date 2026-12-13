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
        e.isVale = true;
        e.spawnPos=e.position={x,ValeLevel::height(x,z),z};
        e.hp=e.maxHp=hp;
        e.aggroRange=range;
        e.attackRange=type==ENEMY_SKELETON ? 2.2f : range-1;
        e.scale=type==ENEMY_CANTOR ? 1.36f : 1.0f;
        e.height=1.76f*e.scale;
        e.moveSpeed=type==ENEMY_CANTOR ? 2.5f : (type==ENEMY_SKELETON ? 3.9f : 3.2f);
        enemies_.push_back(e);
    };
    place(ENEMY_SKELETON,-17,-13,75,8);
    place(ENEMY_ARCHER,40,-31,65,12);
    place(ENEMY_WITCH,-47,-45,115,13);
    place(ENEMY_SKELETON,53,-40,85,9);
    place(ENEMY_CANTOR,cantor.x,cantor.z,185,15);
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
                e.hp = e.maxHp = 100.0f;
                e.moveSpeed = 4.35f;
                e.attackRange = 2.2f;
                e.aggroRange = 19.0f;
                e.scale = 1.0f;
                break;
            case ENEMY_ARCHER:
                e.hp = e.maxHp = 85.0f;
                e.moveSpeed = 3.55f;
                e.attackRange = 17.0f;
                e.aggroRange = 23.0f;
                e.scale = 1.0f;
                break;
            case ENEMY_WITCH:
                e.hp = e.maxHp = 165.0f;
                e.moveSpeed = 3.65f;
                e.attackRange = 16.0f;
                e.aggroRange = 23.0f;
                e.scale = 1.08f;
                break;
            case ENEMY_WIZARD:
                e.hp = e.maxHp = 195.0f;
                e.moveSpeed = 3.35f;
                e.attackRange = 18.0f;
                e.aggroRange = 25.0f;
                e.scale = 1.12f;
                break;
            case BOSS_BLOOD_WITCH:
                e.hp = e.maxHp = 380.0f;
                e.moveSpeed = 3.10f;
                e.attackRange = 19.0f;
                e.aggroRange = 25.0f;
                e.radius = 0.65f;
                e.height = 2.6f;
                e.scale = 1.48f;
                break;
            case BOSS_ARCH_WIZARD:
                e.hp = e.maxHp = 450.0f;
                e.moveSpeed = 2.95f;
                e.attackRange = 23.0f;
                e.aggroRange = 27.0f;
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
        if (e.hitRecoilTimer > 0.0f) e.hitRecoilTimer = std::max(0.0f, e.hitRecoilTimer - dt);
        if (e.cooldownTimer > 0.0f) e.cooldownTimer = std::max(0.0f, e.cooldownTimer - dt);
        if (e.attackAnimTimer > 0.0f) e.attackAnimTimer = std::max(0.0f, e.attackAnimTimer - dt);
        if (e.poiseCooldown > 0.0f) e.poiseCooldown = std::max(0.0f, e.poiseCooldown - dt);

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
                if (e.hitRecoilTimer <= 0.0f) {
                    e.velocity.x = dirXZ.x * 1.4f;
                    e.velocity.z = dirXZ.z * 1.4f;
                } else {
                    e.velocity.x *= 0.88f;
                    e.velocity.z *= 0.88f;
                }
                e.castTimer = std::max(0.0f, e.castTimer - dt);
                if (e.castTimer == 0.0f) {
                    e.attackAnimTimer = 0.34f;
                    e.velocity.x = dirXZ.x * 4.5f;
                    e.velocity.z = dirXZ.z * 4.5f;
                    if (canSee && distXZ < e.attackRange + 0.35f && std::fabs(toPlayer.y) < 1.6f &&
                        !playerInvulnerable) {
                        res.playerDamage += 20.0f;
                        res.hitSourcePos = e.position;
                    }
                    if (!e.isVale && !e.comboFollowup && distXZ < e.attackRange + 0.7f && canSee) {
                        e.comboFollowup = true;
                        e.castTimer = e.windup = 0.28f;
                    } else {
                        e.comboFollowup = false;
                        e.cooldownTimer = 0.85f;
                    }
                }
            } else if (attack) {
                e.velocity.x = 0.0f;
                e.velocity.z = 0.0f;
                e.comboFollowup = false;
                e.castTimer = e.windup = 0.36f;
            } else {
                e.velocity.x = dirXZ.x * e.moveSpeed * tactics.advance;
                e.velocity.z = dirXZ.z * e.moveSpeed * tactics.advance;
            }
        } else {
            const float side = (e.id % 2 == 0) ? 1.0f : -1.0f;
            const Vec3 flank{-dirXZ.z * side, 0.0f, dirXZ.x * side};
            float advanceScale = tactics.advance;
            if (distXZ < 5.2f && e.type != ENEMY_CANTOR) advanceScale = std::min(advanceScale, -0.75f);
            const Vec3 steering = (dirXZ * advanceScale + flank * tactics.strafe) * e.moveSpeed;
            e.velocity.x = steering.x;
            e.velocity.z = steering.z;

            bool releaseCast = false;
            if (e.castTimer > 0.0f) {
                e.castTimer = std::max(0.0f, e.castTimer - dt);
                if (e.hitRecoilTimer <= 0.0f) e.velocity.x = e.velocity.z = 0.0f;
                else { e.velocity.x *= 0.88f; e.velocity.z *= 0.88f; }
                releaseCast = e.castTimer == 0.0f && canSee && distXZ <= e.attackRange + 1.5f;
                if (e.castTimer == 0.0f && !releaseCast) e.cooldownTimer = 0.45f;
            } else if (attack) {
                e.castTimer = e.windup = isBoss ? 0.68f : 0.52f;
                if (e.type != ENEMY_ARCHER) res.audioFlags |= AUDIO_MAGIC_CAST;
            }
            if (releaseCast) {
                e.attackAnimTimer = 0.36f;
                const Vec3 muzzle = {e.position.x, e.position.y + e.height * 0.65f, e.position.z};
                const Vec3 aim = (Vec3{playerPos.x, playerPos.y + 1.05f, playerPos.z} - muzzle).normalized();
                auto spawnAngled = [&](ProjectileType pt, float ang, float spd, float dmg, float homing) {
                    const Vec3 dir = {
                        aim.x * std::cos(ang) - aim.z * std::sin(ang),
                        aim.y,
                        aim.x * std::sin(ang) + aim.z * std::cos(ang)
                    };
                    projectiles.spawn(pt, muzzle, dir * spd, dmg, true, homing, e.id);
                };

                if (e.type == ENEMY_ARCHER) {
                    if (!e.isVale && ++e.casts % 2 == 0) {
                        spawnAngled(PROJ_ARROW, -0.09f, 20.0f, 15.0f, 0.0f);
                        spawnAngled(PROJ_ARROW, +0.09f, 20.0f, 15.0f, 0.0f);
                    } else {
                        projectiles.spawn(PROJ_ARROW, muzzle, aim * 20.0f, 16.0f, true, 0.0f, e.id);
                    }
                    e.cooldownTimer = 1.35f;
                } else if (e.type == ENEMY_CANTOR) {
                    if (e.phase == 1 && e.hp <= e.maxHp * 0.65f) {
                        e.phase = 2;
                        res.audioFlags |= AUDIO_BOSS_PHASE;
                    }
                    if (e.phase == 2 && ++e.casts % 2) {
                        projectiles.spawn(PROJ_GROUND_SIGIL, playerPos, {}, 17.0f);
                    } else if (e.phase == 2) {
                        spawnAngled(PROJ_HEX_BOLT, -0.11f, 9.6f, 14.0f, 0.9f);
                        spawnAngled(PROJ_HEX_BOLT, +0.11f, 9.6f, 14.0f, 0.9f);
                    } else {
                        projectiles.spawn(PROJ_HEX_BOLT, muzzle, aim * 9.2f, 14.0f, true, 0.9f, e.id);
                    }
                    e.cooldownTimer = (e.phase == 1) ? 1.35f : 1.05f;
                } else if (e.type == ENEMY_WITCH) {
                    if (++e.casts % 3 == 0) {
                        projectiles.spawn(PROJ_GROUND_SIGIL, playerPos, {}, 18.0f);
                    } else {
                        spawnAngled(PROJ_HEX_BOLT, -0.13f, 12.5f, 16.0f, 1.5f);
                        spawnAngled(PROJ_HEX_BOLT, +0.13f, 12.5f, 16.0f, 1.5f);
                    }
                    e.cooldownTimer = 1.50f;
                } else if (e.type == ENEMY_WIZARD) {
                    if (++e.casts % 2 == 0) {
                        projectiles.spawn(PROJ_GROUND_SIGIL, playerPos, {}, 20.0f);
                    } else {
                        projectiles.spawn(PROJ_ARCANE_ORB, muzzle, aim * 11.5f, 24.0f, true, 2.3f, e.id);
                    }
                    e.cooldownTimer = 1.55f;
                } else if (e.type == BOSS_BLOOD_WITCH) {
                    if (e.hp < e.maxHp * 0.60f && e.phase == 1) {
                        e.phase = 2;
                        res.audioFlags |= AUDIO_BOSS_PHASE;
                        pendingSummons.push_back({e.position.x - 3.5f, e.position.y, e.position.z + 2.0f});
                        pendingSummons.push_back({e.position.x + 3.5f, e.position.y, e.position.z + 2.0f});
                    }
                    if (e.phase == 2 && ++e.casts % 2 == 0) {
                        projectiles.spawn(PROJ_GROUND_SIGIL, playerPos, {}, 20.0f);
                        for (int k = -1; k <= 1; ++k) {
                            spawnAngled(PROJ_HEX_BOLT, k * 0.25f, 10.8f, 16.0f, 1.5f);
                        }
                    } else {
                        const int fanCount = (e.phase == 2) ? 2 : 1;
                        for (int k = -fanCount; k <= fanCount; ++k) {
                            spawnAngled(PROJ_HEX_BOLT, k * 0.19f, 10.8f, 16.0f, 1.5f);
                        }
                    }
                    e.cooldownTimer = (e.phase == 2) ? 1.45f : 1.90f;
                } else if (e.type == BOSS_ARCH_WIZARD) {
                    if (e.hp < e.maxHp * 0.55f && e.phase == 1) {
                        res.audioFlags |= AUDIO_BOSS_PHASE;
                        e.phase = 2;
                        pendingSummons.push_back({e.position.x - 4.0f, e.position.y, e.position.z + 2.5f});
                        pendingSummons.push_back({e.position.x + 4.0f, e.position.y, e.position.z + 2.5f});
                    }
                    if (e.phase == 2) {
                        for (int k = -1; k <= 1; ++k) {
                            spawnAngled(PROJ_ARCANE_ORB, k * 0.20f, 11.2f, 22.0f, 2.1f);
                        }
                    } else {
                        spawnAngled(PROJ_ARCANE_ORB, -0.14f, 10.5f, 21.0f, 2.0f);
                        spawnAngled(PROJ_ARCANE_ORB, +0.14f, 10.5f, 21.0f, 2.0f);
                    }
                    if (++e.casts % 2 == 1) {
                        projectiles.spawn(PROJ_GROUND_SIGIL, playerPos, {}, 21.0f);
                    }
                    e.cooldownTimer = (e.phase == 2) ? 1.40f : 1.85f;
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
                                      int& kills, Vec3& impact,
                                      bool isFinisher) {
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
        e.hitFlashTimer = 0.11f;
        e.hitRecoilTimer = 0.22f;
        e.hitRecoilDir = dir;
        impact = e.position + Vec3{0, e.height * 0.6f, 0};
        const bool isBoss = e.type >= BOSS_BLOOD_WITCH;
        float kbScale = isBoss ? 0.45f : 0.85f;
        if (!isBoss && (isFinisher || (e.poiseCooldown <= 0.0f && e.castTimer <= 0.0f))) {
            e.staggerTimer = isFinisher ? 0.44f : 0.30f;
            e.poiseCooldown = 1.45f;
            if (isFinisher) e.castTimer = 0.0f;
        } else if (isBoss && isFinisher && e.poiseCooldown <= 0.0f) {
            e.staggerTimer = 0.16f;
            e.poiseCooldown = 2.2f;
        } else {
            kbScale = isBoss ? 0.30f : 0.55f;
        }
        e.velocity.x = dir.x * 6.8f * kbScale;
        e.velocity.z = dir.z * 6.8f * kbScale;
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
    for (const auto& e : enemies_) {
        if ((!e.alive && e.deadTimer > 8.0f) || !renderer.visible(e.position, 3, 54)) continue;
        if (e.alive) renderer.drawShadow(e.position, 0.64f * e.scale);

        SpriteArchetype archetype = SpriteArchetype::Skeleton;
        switch (e.type) {
            case ENEMY_SKELETON:   archetype = SpriteArchetype::Skeleton; break;
            case ENEMY_ARCHER:     archetype = SpriteArchetype::Archer; break;
            case ENEMY_WITCH:      archetype = SpriteArchetype::Witch; break;
            case ENEMY_WIZARD:     archetype = SpriteArchetype::Wizard; break;
            case BOSS_BLOOD_WITCH: archetype = SpriteArchetype::BloodWitch; break;
            case ENEMY_CANTOR:     archetype = SpriteArchetype::Cantor; break;
            case BOSS_ARCH_WIZARD: archetype = SpriteArchetype::ArchWizard; break;
        }

        SpriteAnim anim = SpriteAnim::Idle;
        float animTime = e.animTime + static_cast<float>(e.id) * 0.37f;
        float animDur = 1.0f;
        switch (e.animState) {
            case ANIM_IDLE:    anim = SpriteAnim::Idle; break;
            case ANIM_MOVE:    anim = SpriteAnim::Move; break;
            case ANIM_WINDUP:
                anim = SpriteAnim::Windup;
                animDur = std::max(0.15f, e.windup);
                animTime = animDur - e.castTimer;
                break;
            case ANIM_ATTACK:
                anim = SpriteAnim::Attack;
                animDur = 0.36f;
                animTime = animDur - e.attackAnimTimer;
                break;
            case ANIM_STAGGER:
                anim = SpriteAnim::Stagger;
                animDur = 0.45f;
                animTime = std::max(0.0f, animDur - e.staggerTimer);
                break;
            case ANIM_DEAD:
                anim = SpriteAnim::Dead;
                animDur = 0.45f;
                animTime = e.deadTimer;
                break;
        }

        float bobY = 0.0f;
        if (e.alive && (e.type == ENEMY_WITCH || e.type == BOSS_BLOOD_WITCH || e.type == BOSS_ARCH_WIZARD)) {
            bobY = 0.10f + 0.08f * std::sin(timeSec * 3.0f + static_cast<float>(e.id));
        } else if (e.alive && e.type == ENEMY_CANTOR) {
            bobY = 0.14f + 0.09f * std::sin(timeSec * 2.8f);
        }

        Vec4 tint{1.0f, 1.0f, 1.0f, 1.0f};
        if (e.hitFlashTimer > 0.0f) {
            const float f = clampf(e.hitFlashTimer / 0.09f, 0.0f, 1.0f);
            tint = {1.0f + 0.28f * f, 1.0f + 0.04f * f, 1.0f + 0.02f * f, 1.0f};
        } else if (!e.alive) {
            tint = {0.80f, 0.80f, 0.84f, 1.0f};
        }

        if (e.alive && e.castTimer > 0.0f && e.type != ENEMY_SKELETON && e.type != ENEMY_ARCHER) {
            const Vec4 ringTint = (e.type == ENEMY_CANTOR) ? Vec4{0.95f, 0.65f, 0.22f, 1.0f}
                : (e.type == BOSS_BLOOD_WITCH ? Vec4{0.95f, 0.22f, 0.30f, 1.0f}
                : (e.type == ENEMY_WITCH ? Vec4{0.30f, 0.88f, 0.42f, 1.0f} : Vec4{0.68f, 0.38f, 0.96f, 1.0f}));
            renderer.drawHalo(e.position + Vec3{0, 0.08f, 0}, 0.78f * e.scale, ringTint, -timeSec * 2.0f);
        }

        const float size = 2.30f * e.scale;
        Vec3 drawPos = e.position + Vec3{0.0f, bobY, 0.0f};
        if (e.alive && e.hitRecoilTimer > 0.0f) {
            const float jolt = std::sin((e.hitRecoilTimer / 0.22f) * kPi) * 0.28f;
            drawPos += e.hitRecoilDir * jolt;
            if (anim != SpriteAnim::Stagger && e.hitRecoilTimer > 0.12f) {
                anim = SpriteAnim::Stagger;
                animTime = 0.0f;
            }
        }
        renderer.drawSprite(archetype, anim, animTime, animDur,
                            drawPos, e.yaw, size, size, tint, true);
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
