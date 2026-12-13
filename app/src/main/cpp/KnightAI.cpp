#include "KnightAI.h"
#include "EnemyBrain.h"

#include <cmath>

namespace psx {

namespace {

inline Vec3 forwardFromYaw(float yawRad) {
    return {-std::sin(yawRad), 0.0f, -std::cos(yawRad)};
}

inline float yawFromDirXZ(float dx, float dz, float fallbackYaw) {
    if (dx * dx + dz * dz < 1e-6f) return fallbackYaw;
    return std::atan2(-dx, -dz);
}

}  // namespace

void KnightManager::configure(const KnightConfig& cfg) {
    cfg_ = cfg;
    if (cfg_.spawns.empty()) {
        cfg_.spawns.push_back({0, {0.0f, 6.0f, 5.5f}, kPi});
        cfg_.spawns.push_back({1, {-1.2f, 0.5f, -18.5f}, kPi});
    }
    reset();
}

void KnightManager::reset() {
    knights_.clear();
    knights_.reserve(cfg_.spawns.size());

    for (size_t i = 0; i < cfg_.spawns.size(); ++i) {
        const KnightSpawnSpec& sp = cfg_.spawns[i];
        KnightEntity k;
        k.id = sp.id;
        k.pos = sp.pos;
        k.yawRad = sp.yawRad;
        // Road Warden (id 104) is a Vale mini-boss with higher poise & health
        k.maxHp = (sp.id == 104) ? std::max(cfg_.maxHp * 1.9f, 220.0f) : cfg_.maxHp;
        k.hp = k.maxHp;
        k.grounded = true;
        k.aggroed = false;
        k.state = KNIGHT_IDLE;
        k.stateTimer = static_cast<float>(i) * 0.45f;
        k.stateDuration = 1.0f;
        k.runPhaseRad = static_cast<float>(i) * 1.4f;
        k.strafeSign = (i % 2 == 0) ? 1.0f : -1.0f;
        k.comboFollowup = false;
        k.guarding = false;
        k.lungeAttack = false;
        knights_.push_back(k);
    }
}

Vec3 KnightManager::computePursuitTarget(const KnightEntity& knight,
                                         const Vec3& playerPos,
                                         const PhysicsWorld& physics) const {
    // 1. If unobstructed line of sight on same elevation tier, pursue directly
    const float elevDiff = std::fabs(knight.pos.y - playerPos.y);
    if (elevDiff < 1.85f &&
        physics.hasLineOfSightXZ(knight.pos, playerPos, std::fmin(knight.pos.y, playerPos.y) + 0.4f)) {
        return playerPos;
    }

    // Citadel stairs do not exist in the Vale. Steer around nearby props
    // using a free lateral probe instead of chasing an imaginary gatehouse.
    if (knight.id >= 100) {
        Vec3 delta = playerPos - knight.pos;
        delta.y = 0;
        const Vec3 side{-delta.z,0,delta.x};
        for (float sign : {knight.strafeSign, -knight.strafeSign}) {
            const Vec3 probe = knight.pos + side.normalized() * (sign * 1.9f) + delta.normalized() * .6f;
            if (physics.hasLineOfSightXZ(knight.pos, probe, knight.pos.y + .52f)) return probe;
        }
        return playerPos;
    }
    const Vec3 kPos = knight.pos;

    // 2. If knight is in courtyard aisles alongside staircase (|x| > 3.35, z > -19.5, y < 3.0),
    //    must route to stair bottom first before climbing.
    if (kPos.y < 3.0f && kPos.z > -19.5f && std::fabs(kPos.x) > 3.35f) {
        return {0.0f, 0.0f, -21.5f};
    }

    // 2b. If player is in a courtyard flanking aisle beside the staircase and knight is at/near the stair foot,
    //     swing wide around the staircase stringer corner (x = +-3.85, z = -19.5) instead of snagging on it.
    const bool pInSideAisle = (playerPos.y < 2.0f && playerPos.z > -19.5f && std::fabs(playerPos.x) > 3.85f);
    if (pInSideAisle && kPos.y < 2.0f && kPos.z > -20.9f && std::fabs(kPos.x) < 4.5f) {
        const float sideSign = (playerPos.x < 0.0f) ? -1.0f : 1.0f;
        return {sideSign * 5.0f, 0.0f, -21.5f};
    }

    // 3. Determine architectural portals along the Z spine:
    //    Bridge (z > 2) <-> Gatehouse Arch (0, 6, -0.75) <-> Stair Top (0, 6, -7.2) <-> Stair Foot (0, 0, -19.8)
    const bool kOnBridge = (kPos.z > 2.0f);
    const bool kInGatehouse = (kPos.z >= -7.5f && kPos.z <= 2.0f);
    const bool kOnStairs = (kPos.z >= -19.5f && kPos.z < -7.5f && std::fabs(kPos.x) <= 3.5f);
    const bool kInCourtyard = !kOnBridge && !kInGatehouse && !kOnStairs;

    const bool pOnBridge = (playerPos.z > 2.0f);
    const bool pInGatehouse = (playerPos.z >= -7.5f && playerPos.z <= 2.0f);
    const bool pOnStairs = (playerPos.z >= -19.5f && playerPos.z < -7.5f && std::fabs(playerPos.x) <= 3.5f);
    const bool pInCourtyard = !pOnBridge && !pInGatehouse && !pOnStairs;

    // Need to cross through the 3.5m Gatehouse archway
    if ((kOnBridge && !pOnBridge) || (!kOnBridge && pOnBridge)) {
        if (std::fabs(kPos.x) > 1.35f || kInGatehouse || kOnBridge) {
            return {0.0f, 6.0f, kOnBridge ? -0.75f : 2.35f};
        }
    }

    if (kInCourtyard && !pInCourtyard) {
        return {0.0f, 0.0f, -19.2f};
    }
    if (kOnStairs && (pOnBridge || pInGatehouse)) {
        return {0.0f, 6.0f, -6.5f};
    }
    if (kInGatehouse && (pOnStairs || pInCourtyard)) {
        if (kPos.z > -3.5f && std::fabs(kPos.x) > 1.35f) {
            return {0.0f, 6.0f, -3.8f};
        }
        return {0.0f, 6.0f, -8.2f};
    }
    if ((kOnBridge || kInGatehouse || kOnStairs) && pInCourtyard) {
        return {0.0f, 0.0f, -21.0f};
    }

    return playerPos;
}

KnightStepResult KnightManager::update(float dt,
                                       const Vec3& playerPos,
                                       float playerRadius,
                                       const PhysicsWorld& physics,
                                       bool playerInSanctuary,
                                       bool playerExposed) {
    KnightStepResult res;

    for (size_t i = 0; i < knights_.size(); ++i) {
        KnightEntity& k = knights_[i];

        if (k.hitFlashTimer > 0.0f) {
            k.hitFlashTimer = std::fmax(0.0f, k.hitFlashTimer - dt);
        }
        if (k.hitRecoilTimer > 0.0f) {
            k.hitRecoilTimer = std::fmax(0.0f, k.hitRecoilTimer - dt);
        }

        // Decay knockback smoothly
        const float kbDecay = std::exp(-10.0f * dt);
        k.knockbackVel.x *= kbDecay;
        k.knockbackVel.z *= kbDecay;

        if (k.state == KNIGHT_DEAD) {
            k.stateTimer = std::fmin(k.stateDuration, k.stateTimer + dt);
            k.vel.x = k.knockbackVel.x;
            k.vel.z = k.knockbackVel.z;
            MoveResult mr = physics.moveCapsule(k.pos, k.vel, cfg_.radius, cfg_.height,
                                                dt, k.grounded, cfg_.gravity, cfg_.stairStepSnapHeight);
            k.pos = mr.position;
            k.vel = mr.velocity;
            k.grounded = mr.grounded;
            continue;
        }

        const Vec3 toPlayer = playerPos - k.pos;
        const float horizDist = std::sqrt(toPlayer.x * toPlayer.x + toPlayer.z * toPlayer.z);
        const float fullDist = toPlayer.length();
        const float targetYawToPlayer = yawFromDirXZ(toPlayer.x, toPlayer.z, k.yawRad);

        const bool disengage = fullDist > cfg_.aggroRange + 9.0f;
        if ((playerInSanctuary || disengage) && k.aggroed) {
            k.aggroed = false;
            k.state = KNIGHT_IDLE;
            k.stateTimer = 0.0f;
        }
        if (!k.aggroed && fullDist > cfg_.aggroRange + 5 && k.grounded) continue;
        if (!playerInSanctuary && !k.aggroed && fullDist <= cfg_.aggroRange &&
            physics.hasLineOfSightXZ(k.pos, playerPos, std::min(k.pos.y, playerPos.y)+1.2f)) {
            k.aggroed = true;
            k.state = KNIGHT_CHASE;
            k.stateTimer = 0.0f;
            k.stateDuration = 1.0f;
        }

        Vec3 desiredHorizVel{0.0f, 0.0f, 0.0f};
        k.stateTimer += dt;

        switch (k.state) {
            case KNIGHT_IDLE: {
                k.yawRad = moveTowardsAngle(k.yawRad, targetYawToPlayer, 2.5f * dt);
                if (k.aggroed) {
                    k.state = KNIGHT_CHASE;
                    k.stateTimer = 0.0f;
                    k.stateDuration = 1.0f;
                }
                break;
            }

            case KNIGHT_CHASE: {
                const Vec3 waypoint = computePursuitTarget(k, playerPos, physics);
                const Vec3 toTarget = waypoint - k.pos;
                const float wpYaw = yawFromDirXZ(toTarget.x, toTarget.z, k.yawRad);
                k.yawRad = moveTowardsAngle(k.yawRad, wpYaw, 8.2f * dt);

                Vec3 dir = forwardFromYaw(k.yawRad);

                // Multi-knight separation steering so knights fan out on stairs/courtyard
                for (size_t j = 0; j < knights_.size(); ++j) {
                    if (i == j || !knights_[j].isAlive()) continue;
                    const float dy = std::fabs(k.pos.y - knights_[j].pos.y);
                    if (dy > 1.75f) continue;

                    const float sx = k.pos.x - knights_[j].pos.x;
                    const float sz = k.pos.z - knights_[j].pos.z;
                    const float dSq = sx * sx + sz * sz;
                    if (dSq < cfg_.separationRadius * cfg_.separationRadius && dSq > 1e-5f) {
                        const float d = std::sqrt(dSq);
                        const float push = (1.0f - d / cfg_.separationRadius) * cfg_.separationForce;
                        desiredHorizVel.x += (sx / d) * push;
                        desiredHorizVel.z += (sz / d) * push;
                    }
                }

                const bool inReach = horizDist <= cfg_.attackTriggerRange && std::fabs(toPlayer.y) <= 1.35f;
                const bool inLungeRange = horizDist > cfg_.attackTriggerRange && horizDist <= cfg_.attackTriggerRange + 1.85f &&
                                          std::fabs(toPlayer.y) <= 1.35f;
                const bool clear = (inReach || inLungeRange) &&
                    physics.hasLineOfSightXZ(k.pos, playerPos, std::min(k.pos.y, playerPos.y) + 0.45f);
                const EnemyTactics tactics = inferEnemyTactics(horizDist / cfg_.attackTriggerRange,
                                                               clear, false, inReach, playerExposed);
                const float approach = std::max(0.55f, tactics.advance);
                desiredHorizVel.x += dir.x * cfg_.chaseSpeed * approach;
                desiredHorizVel.z += dir.z * cfg_.chaseSpeed * approach;

                // Stride animation + footstep audio triggers
                k.runPhaseRad += cfg_.animSpeedRun * dt;
                const float curSin = std::sin(k.runPhaseRad);
                if ((k.prevFootSin < 0.0f && curSin >= 0.0f) ||
                    (k.prevFootSin > 0.0f && curSin <= 0.0f)) {
                    if (fullDist < 24.0f) {
                        res.audioFlags |= AUDIO_FOOTSTEP_KNIGHT;
                    }
                }
                k.prevFootSin = curSin;

                // Enter telegraphed cleave or closing lunge cleave
                if (clear && ((inReach && tactics.attack >= 0.42f) ||
                              (inLungeRange && k.stateTimer > 0.75f && (playerExposed || k.id == 104 || k.id % 2 == 0)))) {
                    k.state = KNIGHT_WINDUP;
                    k.stateTimer = 0.0f;
                    k.lungeAttack = inLungeRange;
                    k.comboFollowup = false;
                    k.guarding = false;
                    k.stateDuration = inLungeRange ? 0.46f : (k.id == 104 ? 0.46f : cfg_.windupDurationSec);
                    k.attackHitChecked = false;
                }
                break;
            }

            case KNIGHT_STRAFE: {
                k.yawRad = moveTowardsAngle(k.yawRad, targetYawToPlayer, 7.5f * dt);
                const Vec3 fwd = forwardFromYaw(k.yawRad);
                const Vec3 right{fwd.z * -1.0f, 0.0f, fwd.x};
                desiredHorizVel = right * (cfg_.strafeSpeed * k.strafeSign);
                k.runPhaseRad += cfg_.animSpeedRun * 0.72f * dt;

                k.strafeTimer -= dt;
                if (k.strafeTimer <= 0.0f || horizDist > cfg_.attackTriggerRange * 1.45f) {
                    k.guarding = false;
                    k.state = KNIGHT_CHASE;
                    k.stateTimer = 0.0f;
                }
                break;
            }

            case KNIGHT_WINDUP: {
                // Track player during most of windup so player must time dodges/parries
                if (k.stateTimer < k.stateDuration * 0.75f) {
                    k.yawRad = moveTowardsAngle(k.yawRad, targetYawToPlayer, 6.4f * dt);
                }
                const Vec3 fwd = forwardFromYaw(k.yawRad);
                desiredHorizVel = fwd * (k.lungeAttack ? 2.1f : 1.35f);

                if (k.stateTimer >= k.stateDuration) {
                    k.state = KNIGHT_SLASH;
                    k.stateTimer = 0.0f;
                    k.stateDuration = cfg_.slashDurationSec;
                    k.attackHitChecked = false;
                    if (fullDist < 16.0f) {
                        res.audioFlags |= AUDIO_SWORD_SWING;
                    }
                }
                break;
            }

            case KNIGHT_SLASH: {
                const float norm = clampf(k.stateTimer / std::fmax(cfg_.slashDurationSec, 1e-4f), 0.0f, 1.0f);
                const Vec3 fwd = forwardFromYaw(k.yawRad);
                // Lunging step during strike
                const float lungeSpeed = k.lungeAttack ? 6.4f : 4.8f;
                desiredHorizVel = fwd * (norm < 0.65f ? lungeSpeed : 0.8f);

                if (!k.attackHitChecked && norm >= 0.25f && norm <= 0.72f) {
                    k.attackHitChecked = true;
                    const float dy = std::fabs(toPlayer.y);
                    if (horizDist <= cfg_.attackHitReach && dy <= 1.45f) {
                        Vec3 dirToP{toPlayer.x, 0.0f, toPlayer.z};
                        dirToP = dirToP.normalized();
                        const float facingDot = Vec3::dot(fwd, dirToP);
                        if (facingDot >= 0.35f && physics.hasLineOfSightXZ(k.pos,playerPos,
                                std::min(k.pos.y,playerPos.y)+.55f)) {
                            KnightStrikeEvent ev;
                            ev.knightIndex = i;
                            ev.damage = cfg_.attackDamage * (k.id == 104 ? 1.25f : 1.0f);
                            ev.attackDir = dirToP;
                            res.strikes.push_back(ev);
                        }
                    }
                }

                if (k.stateTimer >= cfg_.slashDurationSec) {
                    const int maxChain = (k.id == 104 || k.id < 100) ? 2 : 1;
                    const bool canChain = k.comboCount < maxChain &&
                                          horizDist <= cfg_.attackTriggerRange * 1.45f &&
                                          std::fabs(toPlayer.y) <= 1.4f &&
                                          (k.id == 104 || k.id % 2 == 1 || k.hp < k.maxHp * 0.70f);
                    if (canChain) {
                        ++k.comboCount;
                        k.comboFollowup = true;
                        k.lungeAttack = false;
                        k.state = KNIGHT_WINDUP;
                        k.stateTimer = 0.0f;
                        k.stateDuration = 0.27f;
                        k.attackHitChecked = false;
                    } else {
                        k.comboCount = 0;
                        k.comboFollowup = false;
                        k.lungeAttack = false;
                        k.state = KNIGHT_RECOVER;
                        k.stateTimer = 0.0f;
                        k.stateDuration = cfg_.recoverDurationSec;
                    }
                }
                break;
            }

            case KNIGHT_RECOVER: {
                k.yawRad = moveTowardsAngle(k.yawRad, targetYawToPlayer, 2.8f * dt);
                if (k.stateTimer >= cfg_.recoverDurationSec) {
                    k.strafeSign *= -1;
                    k.strafeTimer = k.id == 104 ? .80f : .55f;
                    k.guarding = true;
                    k.state = KNIGHT_STRAFE;
                    k.stateTimer = 0.0f;
                    k.stateDuration = 1.0f;
                }
                break;
            }

            case KNIGHT_STAGGER: {
                if (k.stateTimer >= cfg_.staggerDurationSec) {
                    k.state = KNIGHT_CHASE;
                    k.stateTimer = 0.0f;
                    k.stateDuration = 1.0f;
                }
                break;
            }

            case KNIGHT_DEAD:
                break;
        }

        // Smooth acceleration + additive knockback
        const float blend = clampf(16.0f * dt, 0.0f, 1.0f);
        k.vel.x = lerpf(k.vel.x, desiredHorizVel.x + k.knockbackVel.x, blend);
        k.vel.z = lerpf(k.vel.z, desiredHorizVel.z + k.knockbackVel.z, blend);

        MoveResult mr = physics.moveCapsule(k.pos, k.vel, cfg_.radius, cfg_.height,
                                            dt, k.grounded, cfg_.gravity, cfg_.stairStepSnapHeight);
        k.pos = mr.position;
        k.vel = mr.velocity;
        k.grounded = mr.grounded;

        // Avoid crowding completely on top of player capsule
        if (k.isAlive()) {
            Vec3 fixedPlayer = playerPos;
            physics.separateAlongWalls(k.pos, cfg_.radius, cfg_.height,
                                       fixedPlayer, playerRadius, 0.0f, 1.0f);
        }
    }

    // Knight-vs-knight hard cylinder separation pass
    for (size_t i = 0; i < knights_.size(); ++i) {
        if (!knights_[i].isAlive()) continue;
        for (size_t j = i + 1; j < knights_.size(); ++j) {
            if (!knights_[j].isAlive()) continue;
            physics.separateAlongWalls(
                knights_[i].pos, cfg_.radius, cfg_.height,
                knights_[j].pos, cfg_.radius, cfg_.height,
                0.5f);
        }
    }

    return res;
}

void KnightManager::resolvePlayerCollision(Vec3& playerPos, float playerRadius, float playerHeight,
                                           const PhysicsWorld& physics) {
    for (KnightEntity& k : knights_) {
        if (!k.isAlive()) continue;
        physics.separateAlongWalls(
            playerPos, playerRadius, playerHeight,
            k.pos, cfg_.radius, cfg_.height,
            0.70f);
    }
}

void KnightManager::draw(Renderer& renderer) const {
    for (const KnightEntity& k : knights_) {
        if (!renderer.visible(k.pos, 3.f, 55.f)) continue;

        SpriteAnim anim = SpriteAnim::Idle;
        float animTime = k.stateTimer;
        switch (k.state) {
            case KNIGHT_IDLE:    anim = SpriteAnim::Idle; break;
            case KNIGHT_CHASE:   anim = SpriteAnim::Move; animTime = k.runPhaseRad / 9.2f; break;
            case KNIGHT_STRAFE:  anim = k.guarding ? SpriteAnim::Guard : SpriteAnim::Move; animTime = k.runPhaseRad / 9.2f; break;
            case KNIGHT_WINDUP:  anim = SpriteAnim::Windup; break;
            case KNIGHT_SLASH:   anim = SpriteAnim::Attack; break;
            case KNIGHT_RECOVER: anim = SpriteAnim::Recover; break;
            case KNIGHT_STAGGER: anim = SpriteAnim::Stagger; break;
            case KNIGHT_DEAD:    anim = SpriteAnim::Dead; break;
        }

        // Subtle, grounded dark-fantasy palette without blinding neon highlights
        Vec4 tint = (k.id % 2 && k.id != 104) ? Vec4{0.93f, 0.96f, 1.00f, 1.0f} : Vec4{1.0f, 1.0f, 1.0f, 1.0f};
        if (k.hitFlashTimer > 0.0f) {
            const float f = clampf(k.hitFlashTimer / 0.09f, 0.0f, 1.0f);
            tint = {1.0f + 0.28f * f, 1.0f + 0.06f * f, 1.0f + 0.04f * f, 1.0f};
        } else if (k.state == KNIGHT_DEAD) {
            tint = {0.82f, 0.82f, 0.84f, 1.0f};
        }

        const SpriteArchetype archetype = (k.id == 104) ? SpriteArchetype::Warden : SpriteArchetype::Knight;
        const float size = (k.id == 104) ? 2.55f : 2.35f;
        Vec3 drawPos = k.pos;
        if (k.hitRecoilTimer > 0.0f && k.isAlive()) {
            const float jolt = std::sin((k.hitRecoilTimer / 0.22f) * kPi) * 0.26f;
            drawPos += k.hitRecoilDir * jolt;
            if (anim != SpriteAnim::Stagger && k.hitRecoilTimer > 0.12f) {
                anim = SpriteAnim::Stagger;
                animTime = 0.0f;
            }
        }
        if (k.isAlive()) renderer.drawShadow(k.pos, k.id == 104 ? 0.78f : 0.68f);
        renderer.drawSprite(archetype, anim, animTime, k.stateDuration, drawPos, k.yawRad, size, size, tint, false);
    }
}

bool KnightManager::applyHit(size_t index,
                             float baseDamage,
                             float riposteMultiplier,
                             const Vec3& knockbackDir,
                             float knockbackImpulse,
                             bool& outKilled,
                             bool& outRiposte,
                             bool isFinisher) {
    outKilled = false;
    outRiposte = false;
    if (index >= knights_.size()) return false;

    KnightEntity& k = knights_[index];
    if (!k.isAlive()) return false;

    float finalDmg = baseDamage;
    float kbScale = 1.0f;
    if (k.state == KNIGHT_STAGGER) {
        finalDmg *= riposteMultiplier;
        outRiposte = true;
    } else if (k.guarding && !isFinisher) {
        // Guarded blade stance absorbs part of light swings and triggers a fast counter!
        finalDmg *= 0.55f;
        kbScale = 0.35f;
        k.guarding = false;
        k.comboFollowup = true;
        k.state = KNIGHT_WINDUP;
        k.stateTimer = 0.0f;
        k.stateDuration = 0.28f;
        k.attackHitChecked = false;
    } else if (k.guarding && isFinisher) {
        k.guarding = false;
        k.state = KNIGHT_STAGGER;
        k.stateTimer = 0.0f;
        k.stateDuration = cfg_.staggerDurationSec * 0.75f;
    }

    k.hp = std::fmax(0.0f, k.hp - finalDmg);
    k.aggroed = true;
    k.hitFlashTimer = 0.11f;

    Vec3 kb = knockbackDir;
    kb.y = 0.0f;
    kb = kb.normalized();
    k.hitRecoilTimer = 0.22f;
    k.hitRecoilDir = kb;
    k.knockbackVel.x += kb.x * knockbackImpulse * kbScale * 1.35f;
    k.knockbackVel.z += kb.z * knockbackImpulse * kbScale * 1.35f;

    if (k.hp <= 0.0f) {
        k.state = KNIGHT_DEAD;
        k.stateTimer = 0.0f;
        k.stateDuration = cfg_.deathCollapseSec;
        k.guarding = false;
        outKilled = true;
    } else if (k.state == KNIGHT_IDLE || k.state == KNIGHT_RECOVER || (isFinisher && k.state != KNIGHT_STAGGER)) {
        k.state = KNIGHT_STAGGER;
        k.stateTimer = 0.0f;
        k.stateDuration = isFinisher ? 0.45f : 0.24f;
    }
    return true;
}

void KnightManager::triggerParryStagger(size_t index, const Vec3& pushDir) {
    if (index >= knights_.size()) return;
    KnightEntity& k = knights_[index];
    if (!k.isAlive()) return;

    k.guarding = false;
    k.comboFollowup = false;
    k.state = KNIGHT_STAGGER;
    k.stateTimer = 0.0f;
    k.stateDuration = cfg_.staggerDurationSec;
    k.attackHitChecked = true;
    k.hitFlashTimer = 0.09f;

    Vec3 kb = pushDir;
    kb.y = 0.0f;
    kb = kb.normalized();
    k.knockbackVel.x += kb.x * 4.6f;
    k.knockbackVel.z += kb.z * 4.6f;
}

int KnightManager::getAliveCount() const {
    int count = 0;
    for (const KnightEntity& k : knights_) {
        if (k.isAlive()) ++count;
    }
    return count;
}

float KnightManager::getNearestAliveHpNorm(const Vec3& playerPos, float maxHudDist) const {
    float bestDistSq = maxHudDist * maxHudDist;
    float bestNorm = -1.0f;
    for (const KnightEntity& k : knights_) {
        if (!k.isAlive()) continue;
        const float dSq = (k.pos - playerPos).lengthSq();
        if (dSq <= bestDistSq) {
            bestDistSq = dSq;
            bestNorm = clampf(k.hp / std::fmax(k.maxHp, 1.0f), 0.0f, 1.0f);
        }
    }
    return bestNorm;
}

}  // namespace psx
