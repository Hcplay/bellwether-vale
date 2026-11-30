#include "Engine.h"
#include "Terrain.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#else
#include <EGL/egl.h>
#endif
#include <android/log.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

namespace psx {

namespace {

constexpr const char* kLogTag = "DarkFantasyPSX";

// Minimal zero-dependency JSON field extractors for game_config.json
size_t findKeyPos(const std::string& json, const char* key, size_t startPos = 0) {
    const std::string pattern = std::string("\"") + key + "\"";
    size_t pos = json.find(pattern, startPos);
    while (pos != std::string::npos) {
        size_t colon = json.find(':', pos + pattern.size());
        if (colon != std::string::npos) {
            return colon + 1;
        }
        pos = json.find(pattern, pos + pattern.size());
    }
    return std::string::npos;
}

bool extractFloat(const std::string& json, const char* key, float& outVal, size_t startPos = 0) {
    size_t pos = findKeyPos(json, key, startPos);
    if (pos == std::string::npos) return false;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
    if (pos >= json.size()) return false;
    char* endPtr = nullptr;
    float val = std::strtof(json.c_str() + pos, &endPtr);
    if (endPtr == json.c_str() + pos) return false;
    outVal = val;
    return true;
}

bool extractInt(const std::string& json, const char* key, int& outVal, size_t startPos = 0) {
    float tmp = 0.0f;
    if (!extractFloat(json, key, tmp, startPos)) return false;
    outVal = static_cast<int>(std::lround(tmp));
    return true;
}

bool extractBool(const std::string& json, const char* key, bool& outVal, size_t startPos = 0) {
    size_t pos = findKeyPos(json, key, startPos);
    if (pos == std::string::npos) return false;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
    if (json.compare(pos, 4, "true") == 0) {
        outVal = true;
        return true;
    }
    if (json.compare(pos, 5, "false") == 0) {
        outVal = false;
        return true;
    }
    return false;
}

bool extractVec3(const std::string& json, const char* key, Vec3& outVal, size_t startPos = 0) {
    size_t pos = findKeyPos(json, key, startPos);
    if (pos == std::string::npos) return false;
    size_t lb = json.find('[', pos);
    if (lb == std::string::npos) return false;
    const char* p = json.c_str() + lb + 1;
    char* end1 = nullptr;
    float x = std::strtof(p, &end1);
    if (end1 == p) return false;
    while (*end1 && (*end1 == ',' || std::isspace(static_cast<unsigned char>(*end1)))) ++end1;
    char* end2 = nullptr;
    float y = std::strtof(end1, &end2);
    if (end2 == end1) return false;
    while (*end2 && (*end2 == ',' || std::isspace(static_cast<unsigned char>(*end2)))) ++end2;
    char* end3 = nullptr;
    float z = std::strtof(end2, &end3);
    if (end3 == end2) return false;
    outVal = {x, y, z};
    return true;
}

void extractSpawns(const std::string& json, std::vector<KnightSpawnSpec>& outSpawns) {
    size_t pos = findKeyPos(json, "spawns");
    if (pos == std::string::npos) return;
    size_t arrStart = json.find('[', pos);
    if (arrStart == std::string::npos) return;

    // Find matching closing bracket for spawns array
    int depth = 0;
    size_t arrEnd = std::string::npos;
    for (size_t i = arrStart; i < json.size(); ++i) {
        if (json[i] == '[') ++depth;
        else if (json[i] == ']') {
            --depth;
            if (depth == 0) {
                arrEnd = i;
                break;
            }
        }
    }
    if (arrEnd == std::string::npos) return;

    const std::string sub = json.substr(arrStart, arrEnd - arrStart + 1);
    std::vector<KnightSpawnSpec> parsed;
    size_t cursor = 0;
    while (true) {
        size_t objStart = sub.find('{', cursor);
        if (objStart == std::string::npos) break;
        size_t objEnd = sub.find('}', objStart);
        if (objEnd == std::string::npos) break;
        const std::string obj = sub.substr(objStart, objEnd - objStart + 1);
        KnightSpawnSpec sp;
        sp.id = static_cast<int>(parsed.size());
        extractInt(obj, "id", sp.id);
        if (extractVec3(obj, "pos", sp.pos)) {
            extractFloat(obj, "yawRad", sp.yawRad);
            parsed.push_back(sp);
        }
        cursor = objEnd + 1;
    }

    if (!parsed.empty()) {
        outSpawns = std::move(parsed);
    }
}

}  // namespace

Engine::~Engine() {
    shutdown();
}

void Engine::init(AAssetManager* assetManager, const std::string& configJson, uint32_t campaignSave) {
    assetManager_ = assetManager;
    cfg_ = EngineConfig{};
    parseConfigJson(configJson);

    cfg_.player.gravity = cfg_.gravity;
    cfg_.knight.gravity = cfg_.gravity;
    cfg_.knight.stairStepSnapHeight = cfg_.player.stairStepSnapHeight;

    vale_.restore(campaignSave);
    resetCurrentChapter();
    rebuildLevel_ = true;

    __android_log_print(ANDROID_LOG_INFO, kLogTag,
                        "Engine initialized (spawns=%d, preset=%d, fov=%.1f)",
                        knights_.getTotalCount(), cfg_.defaultPresetIndex, cfg_.fovDegrees);
}

void Engine::parseConfigJson(const std::string& json) {
    if (json.empty()) return;

    extractFloat(json, "fixedTimestepSec", cfg_.fixedTimestepSec);
    extractFloat(json, "maxFrameDeltaSec", cfg_.maxFrameDeltaSec);
    extractFloat(json, "gravity", cfg_.gravity);
    cfg_.fixedTimestepSec = clampf(cfg_.fixedTimestepSec, 0.005f, 0.05f);
    cfg_.maxFrameDeltaSec = clampf(cfg_.maxFrameDeltaSec, 0.016f, 0.20f);

    extractInt(json, "defaultPresetIndex", cfg_.defaultPresetIndex);
    extractBool(json, "vertexSnapEnabled", cfg_.vertexSnapEnabled);
    extractBool(json, "ditherEnabled", cfg_.ditherEnabled);
    extractFloat(json, "fovDegrees", cfg_.fovDegrees);
    extractFloat(json, "nearPlane", cfg_.nearPlane);
    extractFloat(json, "farPlane", cfg_.farPlane);
    extractFloat(json, "fogStart", cfg_.fogStart);
    extractVec3(json, "fogColorRgb", cfg_.fogColorRgb);

    extractVec3(json, "spawnPos", cfg_.player.spawnPos);
    extractFloat(json, "spawnYawRad", cfg_.player.spawnYawRad);
    extractFloat(json, "eyeHeight", cfg_.player.eyeHeight);
    extractFloat(json, "capsuleRadius", cfg_.player.capsuleRadius);
    extractFloat(json, "capsuleHeight", cfg_.player.capsuleHeight);
    extractFloat(json, "maxHp", cfg_.player.maxHp);
    extractBool(json, "unlimitedStamina", cfg_.player.unlimitedStamina);
    extractFloat(json, "walkSpeed", cfg_.player.walkSpeed);
    extractFloat(json, "sprintSpeed", cfg_.player.sprintSpeed);
    extractFloat(json, "strafeMultiplier", cfg_.player.strafeMultiplier);
    extractFloat(json, "backpedalMultiplier", cfg_.player.backpedalMultiplier);
    extractFloat(json, "accel", cfg_.player.accel);
    extractFloat(json, "decel", cfg_.player.decel);
    extractFloat(json, "jumpImpulse", cfg_.player.jumpImpulse);
    extractFloat(json, "stairStepSnapHeight", cfg_.player.stairStepSnapHeight);
    extractFloat(json, "stairSlopeSpeedFactor", cfg_.player.stairSlopeSpeedFactor);
    extractFloat(json, "headBobFreq", cfg_.player.headBobFreq);
    extractFloat(json, "headBobAmpY", cfg_.player.headBobAmpY);
    extractFloat(json, "headBobAmpX", cfg_.player.headBobAmpX);
    extractFloat(json, "footstepIntervalSec", cfg_.player.footstepIntervalSec);

    extractFloat(json, "comboWindowSec", cfg_.player.comboWindowSec);
    extractFloat(json, "slash1DurationSec", cfg_.player.slash1DurationSec);
    extractFloat(json, "slash2DurationSec", cfg_.player.slash2DurationSec);
    extractFloat(json, "slash3DurationSec", cfg_.player.slash3DurationSec);
    extractFloat(json, "activeStartNorm", cfg_.player.activeStartNorm);
    extractFloat(json, "activeEndNorm", cfg_.player.activeEndNorm);
    extractFloat(json, "slash1Damage", cfg_.player.slash1Damage);
    extractFloat(json, "slash2Damage", cfg_.player.slash2Damage);
    extractFloat(json, "slash3Damage", cfg_.player.slash3Damage);
    extractFloat(json, "attackRange", cfg_.player.attackRange);
    extractFloat(json, "attackHalfAngleDeg", cfg_.player.attackHalfAngleDeg);
    extractFloat(json, "knockbackImpulse", cfg_.player.knockbackImpulse);
    extractFloat(json, "finisherKnockbackImpulse", cfg_.player.finisherKnockbackImpulse);
    extractFloat(json, "perfectParryWindowSec", cfg_.player.perfectParryWindowSec);
    extractFloat(json, "blockDamageReduction", cfg_.player.blockDamageReduction);

    extractFloat(json, "hitstopSec", cfg_.hitstopSec);
    extractFloat(json, "parryHitstopSec", cfg_.parryHitstopSec);
    extractFloat(json, "riposteDamageMultiplier", cfg_.riposteDamageMultiplier);
    extractFloat(json, "cameraTraumaOnHit", cfg_.cameraTraumaOnHit);
    extractFloat(json, "cameraTraumaOnHurt", cfg_.cameraTraumaOnHurt);
    extractFloat(json, "cameraTraumaOnParry", cfg_.cameraTraumaOnParry);

    size_t knightSec = findKeyPos(json, "knightAI");
    if (knightSec != std::string::npos) {
        extractFloat(json, "maxHp", cfg_.knight.maxHp, knightSec);
        extractFloat(json, "radius", cfg_.knight.radius, knightSec);
        extractFloat(json, "height", cfg_.knight.height, knightSec);
        extractFloat(json, "aggroRange", cfg_.knight.aggroRange, knightSec);
        extractFloat(json, "chaseSpeed", cfg_.knight.chaseSpeed, knightSec);
        extractFloat(json, "strafeSpeed", cfg_.knight.strafeSpeed, knightSec);
        extractFloat(json, "attackTriggerRange", cfg_.knight.attackTriggerRange, knightSec);
        extractFloat(json, "attackHitReach", cfg_.knight.attackHitReach, knightSec);
        extractFloat(json, "windupDurationSec", cfg_.knight.windupDurationSec, knightSec);
        extractFloat(json, "slashDurationSec", cfg_.knight.slashDurationSec, knightSec);
        extractFloat(json, "recoverDurationSec", cfg_.knight.recoverDurationSec, knightSec);
        extractFloat(json, "staggerDurationSec", cfg_.knight.staggerDurationSec, knightSec);
        extractFloat(json, "deathCollapseSec", cfg_.knight.deathCollapseSec, knightSec);
        extractFloat(json, "attackDamage", cfg_.knight.attackDamage, knightSec);
        extractFloat(json, "separationRadius", cfg_.knight.separationRadius, knightSec);
        extractFloat(json, "separationForce", cfg_.knight.separationForce, knightSec);
        extractFloat(json, "animSpeedIdle", cfg_.knight.animSpeedIdle, knightSec);
        extractFloat(json, "animSpeedRun", cfg_.knight.animSpeedRun, knightSec);
    }
    extractSpawns(json, cfg_.knight.spawns);
}

void Engine::onSurfaceCreated() {
    player_.destroyMesh();
    knightModel_.destroy();
    enemyRoster_.destroyMeshes();
    projectiles_.destroyMeshes();
    castleLevel_.destroy();
    valeLevel_.destroy();
    renderer_.shutdown();

    if (!renderer_.init(assetManager_)) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag, "Engine::onSurfaceCreated renderer init failed");
        return;
    }

    renderer_.setPsxPreset(cfg_.defaultPresetIndex);
    renderer_.setPsxOptions(cfg_.vertexSnapEnabled,
                            cfg_.ditherEnabled,
                            cfg_.vertexSnapEnabled ? 0.22f : 0.0f);

    buildCurrentLevel();
    knightModel_.build();
    enemyRoster_.buildMeshes(assetManager_);
    projectiles_.buildMeshes();
    player_.buildMesh();
}

void Engine::onSurfaceChanged(int width, int height) {
    renderer_.onSurfaceChanged(width, height);
}

void Engine::setInput(const PlayerInputState& input) {
    pendingInput_.moveX = input.moveX;
    pendingInput_.moveY = input.moveY;
    pendingInput_.lookDeltaX += input.lookDeltaX;
    pendingInput_.lookDeltaY += input.lookDeltaY;
    pendingInput_.parryHeld = input.parryHeld;
    pendingInput_.sprintHeld = input.sprintHeld;
    if (input.attackPressed) {
        latchedAttack_ = true;
    }
    if (input.jumpPressed) {
        latchedJump_ = true;
    }
    if (input.dodgePressed) {
        latchedDodge_ = true;
    }
    if (input.flaskPressed) {
        latchedFlask_ = true;
    }
    if (input.interactPressed) latchedInteract_ = true;
}

void Engine::setPsxPreset(int presetIndex) {
    cfg_.defaultPresetIndex = presetIndex;
    renderer_.setPsxPreset(presetIndex);
}

void Engine::setPsxOptions(bool vertexSnapEnabled, bool ditherEnabled, float fovDegrees) {
    cfg_.vertexSnapEnabled = vertexSnapEnabled;
    cfg_.ditherEnabled = ditherEnabled;
    cfg_.fovDegrees = clampf(fovDegrees, 50.0f, 90.0f);
    renderer_.setPsxOptions(vertexSnapEnabled,
                            ditherEnabled,
                            vertexSnapEnabled ? 0.22f : 0.0f);
}

void Engine::setPaused(bool paused) {
    paused_ = paused;
}

void Engine::buildCurrentLevel() {
    castleLevel_.destroy();
    valeLevel_.destroy();
    if (!showingVale()) {
        castleLevel_.build(renderer_, physics_, assetManager_);
        restoreFinaleCaches();
    } else {
        valeLevel_.build(physics_, assetManager_, vale_.shortcutOpen());
    }
    rebuildLevel_ = false;
}

void Engine::restoreFinaleCaches() {
    for (auto& object : castleLevel_.getInteractables()) {
        if (object.cacheId != 0) object.activated = vale_.finaleCacheClaimed(object.cacheId);
    }
}

void Engine::resetGame() {
    if (enterFinale_) {
        vale_.restore(vale_.saveFlags() & ~ValeQuest::kFinale);
        resetCurrentChapter();
        return;
    }
    if (gameState_ == GAME_VICTORY) {
        vale_.restore(0);
        rebuildLevel_ = true;
    } else {
        vale_.restore(vale_.saveFlags());
    }
    resetCurrentChapter();
}

void Engine::resetCurrentChapter() {
    PlayerConfig playerConfig = cfg_.player;
    KnightConfig knightConfig = cfg_.knight;
    if (!vale_.inFinale()) {
        playerConfig.spawnPos = vale_.atCheckpoint() ? ValeQuest::kHearth + Vec3{2, 0, 0}
                                                    : ValeQuest::kSpawn;
        playerConfig.spawnPos.y = ValeLevel::height(playerConfig.spawnPos.x, playerConfig.spawnPos.z);
        playerConfig.spawnYawRad = 0.0f;
        knightConfig.aggroRange = 9.5f;
        knightConfig.maxHp = 86.0f;
        knightConfig.attackDamage = 16.0f;
        knightConfig.spawns = {{101, ValeQuest::kWatchKnight, 0}, {102, {22, 0, -34}, kPi},
                               {103, {-19, 0, -51}, kPi}, {105, {-69, 0, -23}, 0},
                               {106, {78, 0, -58}, kPi}, {107, {-58, 0, -101}, 0}};
        if (!vale_.roadCleared()) knightConfig.spawns.push_back({ValeQuest::kRoadWardenId, ValeQuest::kRoadWarden, 0});
        for (KnightSpawnSpec& spawn : knightConfig.spawns) {
            spawn.pos.y = ValeLevel::height(spawn.pos.x, spawn.pos.z);
        }
        physics_.setMovableWall(ValeLevel::shortcutCollider(), !vale_.shortcutOpen());
    }
    player_.configure(playerConfig);
    lastSafeFooting_ = playerConfig.spawnPos;
    if (vale_.healthReward()) player_.increaseMaxHp(20.0f);
    if (vale_.monasteryBlessed()) player_.increaseMaxHp(15.0f);
    for (int id = 1; id <= 3; ++id) {
        if (vale_.finaleCacheClaimed(id)) player_.increaseMaxHp(10.0f);
    }
    knights_.configure(knightConfig);
    enemyRoster_.resetAll(vale_.inFinale());
    projectiles_.clear();
    castleLevel_.resetInteractables();
    restoreFinaleCaches();
    missions_.reset();

    pendingInput_ = PlayerInputState{};
    latchedAttack_ = false;
    latchedJump_ = false;
    latchedDodge_ = false;
    latchedFlask_ = false;
    latchedInteract_ = false;
    enterFinale_ = false;
    gateOpening_ = 0.0f;
    maxFlaskCharges_ = vale_.hasUpgrade() ? 4 : 3;
    flaskCharges_ = maxFlaskCharges_;
    activeBossHpNorm_ = -1.0f;
    activeBossType_ = -1;
    bloodWitchDefeated_ = false;
    archWizardDefeated_ = false;
    accumulator_ = 0.0f;
    hitstopTimer_ = 0.0f;
    parryFlashTimer_ = 0.0f;
    damageFlashTimer_ = 0.0f;
    impactAge_ = 1.0f;
    gameState_ = GAME_PLAYING;
    killsCount_ = 0;
    score_ = 0.0f;
    pendingAudioFlags_ = AUDIO_NONE;
}

void Engine::shutdown() {
    #ifdef __EMSCRIPTEN__
    if (emscripten_webgl_get_current_context() > 0) {
    #else
    if (eglGetCurrentContext() != EGL_NO_CONTEXT) {
    #endif
        player_.destroyMesh();
        knightModel_.destroy();
        enemyRoster_.destroyMeshes();
        projectiles_.destroyMeshes();
        castleLevel_.destroy();
        valeLevel_.destroy();
        renderer_.shutdown();
    }
    physics_.clear();
}

void Engine::resolvePlayerAttack(const PlayerStepResult& playerStep) {
    if (!playerStep.attackActive) return;

    const PlayerConfig& pCfg = player_.getConfig();
    const Vec3 pPos = player_.getPosition();
    const Vec3 fwd = player_.getForwardXZ();
    const float minDot = std::cos(pCfg.attackHalfAngleDeg * kDegToRad);
    const float maxRangeSq = pCfg.attackRange * pCfg.attackRange;

    const auto& knightList = knights_.getKnights();
    for (size_t i = 0; i < knightList.size(); ++i) {
        const KnightEntity& k = knightList[i];
        if (!k.isAlive()) continue;
        if (!player_.canHitKnightThisSwing(k.id)) continue;

        const float dy = std::fabs(k.pos.y - pPos.y);
        if (dy > 1.70f) continue;

        Vec3 delta{k.pos.x - pPos.x, 0.0f, k.pos.z - pPos.z};
        const float distSq = delta.x * delta.x + delta.z * delta.z;
        if (distSq > maxRangeSq ||
            !physics_.hasLineOfSightXZ(pPos, k.pos, std::min(pPos.y, k.pos.y) + 0.26f)) continue;

        Vec3 dir = delta.normalized();
        if (distSq > 0.25f && Vec3::dot(fwd, dir) < minDot) {
            continue;
        }
        if (dir.lengthSq() < 1e-4f) {
            dir = fwd;
        }

        player_.markKnightHitThisSwing(k.id);

        bool killed = false;
        bool riposte = false;
        if (knights_.applyHit(i,
                              playerStep.attackDamage,
                              cfg_.riposteDamageMultiplier,
                              dir,
                              playerStep.attackKnockback,
                              killed,
                              riposte)) {
            player_.addCameraTrauma(cfg_.cameraTraumaOnHit);
            hitstopTimer_ = std::fmax(hitstopTimer_, cfg_.hitstopSec);

            impactOrigin_ = k.pos + Vec3{0, 1.21f, 0} - dir * 0.30f;
            impactAge_ = 0.0f;
            impactParry_ = riposte;
            if (riposte) pendingAudioFlags_ |= AUDIO_RIPOSTE;
            if (killed) {
                if (!vale_.inFinale() && k.id == ValeQuest::kRoadWardenId && vale_.defeatRoadWarden()) {
                    player_.heal(28.0f);
                    flaskCharges_ = std::min(maxFlaskCharges_, flaskCharges_ + 1);
                    pendingAudioFlags_ |= AUDIO_SHRINE_CLEANSE;
                }
                ++killsCount_;
                score_ += riposte ? 350.0f : 200.0f;
                pendingAudioFlags_ |= AUDIO_KNIGHT_DEATH;
            } else {
                score_ += riposte ? 100.0f : 35.0f;
                pendingAudioFlags_ |= AUDIO_SWORD_HIT;
            }
        }
    }

    // Also hit outer-realm enemies & bosses with the same crisp sword arc (once per swing)
    bool enemyKilled = false;
    if (enemyRoster_.applyPlayerSwordHit(
            pPos, fwd, pCfg.attackRange + 0.35f, minDot, playerStep.attackDamage, player_, physics_, enemyKilled)) {
        player_.addCameraTrauma(cfg_.cameraTraumaOnHit);
        hitstopTimer_ = std::fmax(hitstopTimer_, cfg_.hitstopSec);
        if (enemyKilled) {
            ++killsCount_;
            score_ += 220.0f;
            pendingAudioFlags_ |= AUDIO_KNIGHT_DEATH;
        } else {
            score_ += 35.0f;
            pendingAudioFlags_ |= AUDIO_SWORD_HIT;
        }
    }
}

void Engine::resolveKnightStrikes(const KnightStepResult& knightStep) {
    for (const KnightStrikeEvent& strike : knightStep.strikes) {
        if (gameState_ != GAME_PLAYING) break;

        if (player_.isInvulnerable()) continue;
        const bool canGuard = player_.isParrying() && player_.facesImpact(strike.attackDir);
        if (canGuard && player_.isPerfectParryWindow()) {
            // Perfect timed parry!
            knights_.triggerParryStagger(strike.knightIndex, -strike.attackDir);
            player_.absorbGuardImpact(0.0f, strike.attackDir, 1.0f, 0.08f);
            player_.addCameraTrauma(cfg_.cameraTraumaOnParry);
            hitstopTimer_ = std::fmax(hitstopTimer_, cfg_.parryHitstopSec);
            parryFlashTimer_ = 0.28f;
            score_ += 150.0f;
            impactOrigin_ = player_.getEyePosition() + player_.getForwardXZ() * 1.65f - Vec3{0, 0.32f, 0};
            impactAge_ = 0.0f;
            impactParry_ = true;
            pendingAudioFlags_ |= AUDIO_PERFECT_PARRY;
        } else if (canGuard) {
            // Standard block reduces damage
            const float chip = strike.damage * (1.0f - player_.getConfig().blockDamageReduction);
            player_.absorbGuardImpact(chip, strike.attackDir, 2.7f, 0.17f);
            player_.addCameraTrauma(cfg_.cameraTraumaOnHit * 0.75f);
            parryFlashTimer_ = 0.12f;
            pendingAudioFlags_ |= AUDIO_PARRY_CLANG;
        } else {
            // Unblocked direct hit
            player_.applyDamage(strike.damage, strike.attackDir, 3.2f);
            player_.addCameraTrauma(cfg_.cameraTraumaOnHurt);
            damageFlashTimer_ = 0.36f;
            pendingAudioFlags_ |= AUDIO_PLAYER_HURT;
        }
    }
}

bool Engine::restoreFootingIfOutside() {
    if (physics_.isPlayablePosition(player_.getPosition())) return false;

    const Vec3 safe = physics_.hasAuthoredFooting(lastSafeFooting_) &&
                      physics_.isPlayablePosition(lastSafeFooting_)
                    ? lastSafeFooting_ : player_.getConfig().spawnPos;
    player_.returnToFooting(safe);
    projectiles_.clear();
    vale_.show(ValeMessage::FootingRestored);
    return true;
}

void Engine::stepFixed(float dt) {
    worldTimeSec_ += dt;
    impactAge_ += dt;
    if (enterFinale_) {
        gateOpening_ = std::min(ValeQuest::kGateOpeningSeconds, gateOpening_ + dt);
        return;
    }

    if (parryFlashTimer_ > 0.0f) {
        parryFlashTimer_ = std::fmax(0.0f, parryFlashTimer_ - dt);
    }
    if (damageFlashTimer_ > 0.0f) {
        damageFlashTimer_ = std::fmax(0.0f, damageFlashTimer_ - dt);
    }

    if (gameState_ != GAME_PLAYING) {
        // Keep consuming/discarding look & button latches while end overlay is active
        pendingInput_.lookDeltaX = 0.0f;
        pendingInput_.lookDeltaY = 0.0f;
        latchedAttack_ = false;
        latchedJump_ = false;
        latchedDodge_ = false;
        latchedFlask_ = false;
        latchedInteract_ = false;
        return;
    }

    if (hitstopTimer_ > 0.0f) {
        hitstopTimer_ = std::fmax(0.0f, hitstopTimer_ - dt);
        return;
    }

    PlayerInputState stepInput = pendingInput_;
    stepInput.attackPressed = latchedAttack_;
    stepInput.jumpPressed = latchedJump_;
    stepInput.dodgePressed = latchedDodge_;
    stepInput.flaskPressed = latchedFlask_;
    stepInput.interactPressed = latchedInteract_;

    // Drain once-per-step look deltas & latched taps
    pendingInput_.lookDeltaX = 0.0f;
    pendingInput_.lookDeltaY = 0.0f;
    latchedAttack_ = false;
    latchedJump_ = false;
    latchedDodge_ = false;
    latchedFlask_ = false;
    latchedInteract_ = false;

    if (stepInput.flaskPressed && flaskCharges_ > 0 && player_.getHp() < player_.getMaxHp()) {
        --flaskCharges_;
        player_.heal(45.0f);
        pendingAudioFlags_ |= AUDIO_FLASK_HEAL;
    }

    if (restoreFootingIfOutside()) return;
    const PlayerStepResult pRes = player_.update(dt, stepInput, physics_);
    if (restoreFootingIfOutside()) return;
    pendingAudioFlags_ |= pRes.audioFlags & ~AUDIO_FOOTSTEP_PLAYER;
    if (pRes.audioFlags & AUDIO_FOOTSTEP_PLAYER) {
        const Vec3 foot = player_.getPosition();
        const bool inVale = !vale_.inFinale();
        const ZoneId district = CastleLevel::classifyZone(foot);
        if (inVale && ValeLevel::onTimber(foot)) {
            pendingAudioFlags_ |= AUDIO_STEP_WOOD;
        } else if ((inVale && foot.y < -0.27f && std::fabs(ValeLevel::nearestWater(foot).x - foot.x) < 2.35f) ||
            (!inVale && (district == ZONE_FLOODED_CLOISTER || district == ZONE_WITCH_SWAMP) && foot.y < -0.35f)) {
            pendingAudioFlags_ |= AUDIO_STEP_WATER;
        } else if ((inVale && ValeLevel::onRoad(foot)) ||
                   (!inVale && (foot.z >= Terrain::kMaxZ || Terrain::roadMask(foot.x, foot.z) > 0.50f))) {
            pendingAudioFlags_ |= AUDIO_STEP_STONE;
        } else {
            pendingAudioFlags_ |= AUDIO_FOOTSTEP_PLAYER;
        }
    }

    const KnightStepResult kRes = knights_.update(
        dt, player_.getPosition(), player_.getConfig().capsuleRadius, physics_,
        !vale_.inFinale() && ValeLevel::inHearthSanctuary(player_.getPosition()),
        !player_.swordReady());
    pendingAudioFlags_ |= kRes.audioFlags;

    Vec3 pPos = player_.getPosition();
    const PlayerConfig& body = player_.getConfig();
    knights_.resolvePlayerCollision(pPos, body.capsuleRadius, body.capsuleHeight, physics_);
    player_.setPosition(pPos);

    if (restoreFootingIfOutside()) return;
    if (player_.isGrounded() && physics_.hasAuthoredFooting(pPos)) lastSafeFooting_ = pPos;

    resolvePlayerAttack(pRes);
    resolveKnightStrikes(kRes);

    if (!vale_.inFinale()) {
        if (player_.getHp() <= 0.0f) {
            gameState_ = GAME_DEFEATED;
        } else {
            updateVale(pPos, stepInput.interactPressed, dt);
        }
        return;
    }

    vale_.tick(dt);
    // Outer realm enemies, magic projectiles, shrines, bonfires & missions
    const EnemyRosterStepResult eRes = enemyRoster_.update(
        dt, pPos, player_.getConfig().capsuleRadius, player_.isInvulnerable(), physics_, projectiles_,
        !player_.swordReady());
    enemyRoster_.resolvePlayerCollision(pPos, body.capsuleRadius, body.capsuleHeight, physics_);
    player_.setPosition(pPos);
    pendingAudioFlags_ |= eRes.audioFlags;
    if (eRes.playerDamage > 0.0f) {
        const Vec3 push = (pPos - eRes.hitSourcePos).normalized();
        if (player_.isParrying() && player_.facesImpact(push)) {
            player_.absorbGuardImpact(eRes.playerDamage * 0.25f, push, 2.3f, 0.15f);
            pendingAudioFlags_ |= AUDIO_PARRY_CLANG;
        } else {
            player_.applyDamage(eRes.playerDamage, push, 4.0f);
            player_.addCameraTrauma(cfg_.cameraTraumaOnHurt);
            damageFlashTimer_ = 0.34f;
        }
    }
    bloodWitchDefeated_ = eRes.bloodWitchDefeated;
    archWizardDefeated_ = eRes.archWizardDefeated;
    activeBossHpNorm_ = eRes.activeBossHpNorm;
    activeBossType_ = eRes.activeBossType;

    const ProjectileGuard guard = !player_.isParrying() ? ProjectileGuard::None :
        (player_.isPerfectParryWindow() ? ProjectileGuard::Timed : ProjectileGuard::Held);
    const ProjectileUpdateResult projRes = projectiles_.update(
        dt, pPos, player_.getConfig().capsuleRadius, player_.getConfig().capsuleHeight,
        guard, player_.getForwardXZ(), player_.isInvulnerable(), physics_, &enemyRoster_);
    if (projRes.guardImpact) {
        if (projRes.deflectedAny && projRes.guardChip == 0.0f) {
            player_.showGuardImpact();
        } else {
            player_.absorbGuardImpact(projRes.guardChip, projRes.guardPushDir, 2.1f, 0.13f);
        }
        parryFlashTimer_ = projRes.deflectedAny ? 0.16f : 0.07f;
        pendingAudioFlags_ |= projRes.deflectedAny && guard == ProjectileGuard::Timed
                            ? AUDIO_PERFECT_PARRY : AUDIO_PARRY_CLANG;
        if (projRes.deflectedAny) score_ += 120.0f;
    }
    if (projRes.playerDamage > 0.0f) {
        const Vec3 push = (pPos - projRes.hitSourcePos).normalized();
        player_.applyDamage(projRes.playerDamage, push, 2.7f);
        player_.addCameraTrauma(cfg_.cameraTraumaOnHurt);
        damageFlashTimer_ = 0.34f;
        pendingAudioFlags_ |= AUDIO_PLAYER_HURT;
    }
    const int reflectedKills = enemyRoster_.checkDeflectedProjectiles(projectiles_);
    if (reflectedKills > 0) {
        killsCount_ += reflectedKills;
        score_ += reflectedKills * 220.0f;
        pendingAudioFlags_ |= AUDIO_KNIGHT_DEATH;
    }

    if (stepInput.interactPressed && player_.getHp() > 0) interactFinale(pPos);

    missions_.update(pPos,
                     player_.getYawRad(),
                     knights_.getAliveCount(),
                     castleLevel_.getInteractables(),
                     bloodWitchDefeated_,
                     archWizardDefeated_,
                     dt
#ifdef __EMSCRIPTEN__
                     , false
#endif
    );

    if (missions_.getStatus().justDiscoveredEvent) {
        pendingAudioFlags_ |= AUDIO_SHRINE_CLEANSE;
        parryFlashTimer_ = 0.22f;
        score_ += 200.0f;
    }

    if (player_.getHp() <= 0.0f) {
        gameState_ = GAME_DEFEATED;
    } else if (missions_.getStatus().currentMission == MISSION_COMPLETE) {
        gameState_ = GAME_VICTORY;
    }
}

void Engine::interactFinale(const Vec3& position) {
#ifdef __EMSCRIPTEN__
    const int npc = missions_.findNpc(position, player_.getYawRad());
    if (npc >= 0) {
        missions_.speakToNpc(npc);
        vale_.show(static_cast<ValeMessage>(static_cast<int>(ValeMessage::Aldric) + npc));
        return;
    }
#endif
    const int index = castleLevel_.findInteractable(position, player_.getYawRad(), physics_);
    if (index < 0) return;
    auto& object = castleLevel_.getInteractables()[static_cast<size_t>(index)];
    if (object.type == WorldInteractable::BONFIRE_REST) {
        flaskCharges_ = maxFlaskCharges_;
        player_.heal(player_.getMaxHp());
        pendingAudioFlags_ |= AUDIO_FLASK_HEAL;
        return;
    }

    object.activated = true;
    parryFlashTimer_ = 0.22f;
    if (object.cacheId != 0 && vale_.claimFinaleCache(object.cacheId)) {
        player_.increaseMaxHp(10.0f);
        flaskCharges_ = std::min(maxFlaskCharges_, flaskCharges_ + 1);
        pendingAudioFlags_ |= AUDIO_DISCOVERY;
        score_ += 420.0f;
        return;
    }

    pendingAudioFlags_ |= AUDIO_SHRINE_CLEANSE;
    if (object.type == WorldInteractable::RELIC_CHEST) {
        player_.increaseMaxHp(25.0f);
        flaskCharges_ = ++maxFlaskCharges_;
        score_ += 300.0f;
    } else {
        score_ += 250.0f;
    }
}

void Engine::updateVale(const Vec3& position, bool interactPressed, float dt) {
    vale_.tick(dt);
    if (!vale_.roadCleared()) {
        for (const KnightEntity& knight : knights_.getKnights()) {
            if (knight.id == ValeQuest::kRoadWardenId && knight.aggroed &&
                (knight.pos - position).lengthSq() < 85.0f) {
                vale_.encounterRoadWarden();
            }
        }
    }
    if (!interactPressed) return;

    const ValeSite site = vale_.findTarget(position, player_.getYawRad());
    if (site == ValeSite::None) return;
    const auto& knights = knights_.getKnights();
    const bool watchKnightDefeated = std::any_of(knights.begin(), knights.end(), [](const KnightEntity& knight) {
        return knight.id == 101 && !knight.isAlive();
    });
    const uint32_t before = vale_.saveFlags();
    vale_.activate(site, watchKnightDefeated);
    if (site == ValeSite::Hearth) {
        player_.heal(player_.getMaxHp());
        flaskCharges_ = maxFlaskCharges_;
        pendingAudioFlags_ |= AUDIO_FLASK_HEAL;
    } else if (site == ValeSite::MoonBell || site == ValeSite::AshBell || site == ValeSite::ThornBell) {
        const int bellIndex = static_cast<int>(site) - static_cast<int>(ValeSite::MoonBell);
        pendingAudioFlags_ |= AUDIO_VALE_BELL_MOON << bellIndex;
    }
    if (vale_.saveFlags() == before) return;
    if (vale_.inFinale()) {
        enterFinale_ = true;
        gateOpening_ = 0.0f;
        vale_.show(ValeMessage::GateOpening);
        pendingAudioFlags_ |= AUDIO_VALE_GATE;
        return;
    }
    if (site == ValeSite::Shortcut) physics_.setMovableWall(ValeLevel::shortcutCollider(), false);
    if (site == ValeSite::WatchChest && vale_.hasUpgrade()) flaskCharges_ = ++maxFlaskCharges_;
    if (site == ValeSite::Lantern) player_.increaseMaxHp(20.0f);
    if (site == ValeSite::Monastery && vale_.monasteryBlessed()) player_.increaseMaxHp(15.0f);
    if (site == ValeSite::MillSeal || site == ValeSite::OrchardSeal || site == ValeSite::Monastery ||
        site == ValeSite::Lantern || site == ValeSite::Echo) {
        pendingAudioFlags_ |= AUDIO_DISCOVERY;
    } else if (site != ValeSite::Hearth && site != ValeSite::Keeper && site != ValeSite::Ferryman) {
        pendingAudioFlags_ |= AUDIO_SHRINE_CLEANSE;
    }
}

void Engine::renderFrame() {
    if (!renderer_.isInitialized()) return;

    RenderFrameParams params;
    params.view = player_.computeViewMatrix();
    params.proj = Mat4::perspective(cfg_.fovDegrees * kDegToRad,
                                    renderer_.getRenderAspect(),
                                    cfg_.nearPlane,
                                    showingVale() ? 408.0f : cfg_.farPlane);
    params.cameraPos = player_.getEyePosition();
    params.timeSec = worldTimeSec_;
    params.damageFlash = clampf(damageFlashTimer_ / 0.36f, 0.0f, 1.0f);
    params.parryFlash = clampf(parryFlashTimer_ / 0.28f, 0.0f, 1.0f);
    params.fogStart = cfg_.fogStart;
    params.fogHeightBase = 1.0f;
    params.fogHeightFalloff = 0.20f;
    params.ambientColor = {0.35f, 0.37f, 0.37f};
    const ZoneId zone = CastleLevel::classifyZone(player_.getPosition());
    if (showingVale()) {
        switch (ValeLevel::district(player_.getPosition())) {
            case 8:
                params.fogColor = {0.17f, 0.14f, 0.13f};
                params.fogHorizonColor = {0.29f, 0.23f, 0.19f};
                break;
            case 9:
                params.fogColor = {0.08f, 0.15f, 0.18f};
                params.fogHorizonColor = {0.17f, 0.25f, 0.32f};
                break;
            case 12:
                params.fogColor = {0.18f, 0.18f, 0.17f};
                params.fogHorizonColor = {0.30f, 0.28f, 0.24f};
                break;
            case 13:
                params.fogColor = {0.16f, 0.12f, 0.19f};
                params.fogHorizonColor = {0.27f, 0.20f, 0.32f};
                break;
            case 14:
                params.fogColor = {0.14f, 0.20f, 0.22f};
                params.fogHorizonColor = {0.26f, 0.34f, 0.36f};
                break;
            default:
                params.fogColor = {0.18f, 0.18f, 0.17f};
                params.fogHorizonColor = {0.35f, 0.31f, 0.25f};
                break;
        }
        params.valeSkyBlend = 1.0f;
        params.fogDensity = 0.027f;
        params.lightColor = {0.98f, 0.92f, 0.82f};
        params.ambientColor = {0.46f, 0.47f, 0.51f};
    } else if (zone == ZONE_WIDOW_OSSUARY) {
        params.fogColor = {0.19f, 0.16f, 0.21f};
        params.fogHorizonColor = {0.28f, 0.22f, 0.33f};
        params.fogDensity = 0.033f;
    } else if (zone == ZONE_FLOODED_CLOISTER) {
        params.fogColor = {0.12f, 0.23f, 0.26f};
        params.fogHorizonColor = {0.25f, 0.36f, 0.40f};
        params.fogDensity = 0.038f;
        params.fogStart = 11.0f;
    } else if (zone == ZONE_CROWN_OVERLOOK) {
        params.fogColor = {0.21f, 0.16f, 0.27f};
        params.fogHorizonColor = {0.37f, 0.23f, 0.43f};
        params.fogDensity = 0.027f;
    } else if (zone == ZONE_CURSED_GRAVEYARD) {
        params.fogColor = {0.10f, 0.13f, 0.14f};
        params.fogHorizonColor = {0.18f, 0.22f, 0.24f};
        params.lightColor = {0.72f, 0.78f, 0.84f};
    } else if (zone == ZONE_WITCH_SWAMP) {
        params.fogColor = {0.07f, 0.22f, 0.11f};
        params.fogHorizonColor = {0.14f, 0.36f, 0.16f};
        params.lightColor = {0.72f, 0.88f, 0.68f};
    } else if (zone == ZONE_OBSIDIAN_SPIRE) {
        params.fogColor = {0.12f, 0.07f, 0.18f};
        params.fogHorizonColor = {0.22f, 0.12f, 0.30f};
        params.lightColor = {0.78f, 0.68f, 0.96f};
    } else {
        params.fogColor = cfg_.fogColorRgb;
    }

    renderer_.beginFrame(params);
    if (showingVale()) {
        valeLevel_.draw(renderer_, vale_, worldTimeSec_, player_.getPosition(),
                        gateOpening_ / ValeQuest::kGateOpeningSeconds);
    } else {
        castleLevel_.draw(renderer_, worldTimeSec_);
    }
    knights_.draw(renderer_, knightModel_);
    enemyRoster_.draw(renderer_, worldTimeSec_);
    projectiles_.draw(renderer_, worldTimeSec_);

    if (impactAge_ < 0.31f) renderer_.drawSparks(impactOrigin_, impactAge_, impactParry_);
    renderer_.beginFirstPersonPass();
    player_.drawFirstPerson(renderer_);

    renderer_.endFrameAndBlit();
}

void Engine::fillHudSnapshot(float hudOut[kHudFloatCount]) const {
    HudSnapshot snap;
    snap.playerHp = player_.getHp();
    snap.combatReady = player_.swordReady() && player_.guardReady();
    snap.playerMaxHp = player_.getMaxHp();
    snap.playerStamina = player_.getStamina();
    snap.playerMaxStamina = player_.getMaxStamina();
    snap.killsCount = static_cast<float>(killsCount_);
    snap.aliveKnightsCount = static_cast<float>(knights_.getAliveCount() + enemyRoster_.countAlive());
    snap.totalKnightsCount = static_cast<float>(knights_.getTotalCount() + static_cast<int>(enemyRoster_.getEnemies().size()));
    snap.comboStep = static_cast<float>(player_.getComboStep());
    snap.isParrying = player_.isParrying() ? 1.0f : 0.0f;
    snap.parryFlashTimer = parryFlashTimer_;
    snap.damageFlashTimer = damageFlashTimer_;
    snap.gameState = static_cast<float>(gameState_);
    snap.playerZone = static_cast<float>(CastleLevel::classifyZone(player_.getPosition()));
    snap.nearestKnightHpNorm = knights_.getNearestAliveHpNorm(player_.getPosition());
    snap.fps = smoothedFps_;
    snap.score = score_;
    snap.flaskCharges = static_cast<float>(flaskCharges_);
    snap.maxFlaskCharges = static_cast<float>(maxFlaskCharges_);
    const MissionStatus& ms = missions_.getStatus();
    snap.missionId = static_cast<float>(ms.currentMission);
    snap.missionProgress = static_cast<float>(ms.progress);
    snap.missionTarget = static_cast<float>(ms.target);
    snap.waypointDistMeters = ms.waypointDist;
    snap.waypointRelAngleRad = ms.waypointRelAngleRad;
    snap.activeBossHpNorm = activeBossHpNorm_;
    snap.activeBossType = static_cast<float>(activeBossType_);
    snap.relicsCollected = static_cast<float>(ms.relicsCollected);
    snap.campaignSave = enterFinale_ ? vale_.saveFlags() & ~ValeQuest::kFinale : vale_.saveFlags();
    snap.campaignMessage = static_cast<int>(vale_.message());
    const Vec3 position = player_.getPosition();
    for (const KnightEntity& knight : knights_.getKnights()) {
        if (knight.isAlive() && knight.aggroed) {
            snap.combatThreat = std::max(snap.combatThreat, 1.0f - (position - knight.pos).length() / 15.0f);
        }
    }
    for (const EnemyEntity& enemy : enemyRoster_.getEnemies()) {
        if (enemy.alive && enemy.animState != ANIM_IDLE) {
            snap.combatThreat = std::max(snap.combatThreat, 1.0f - (position - enemy.position).length() / 20.0f);
        }
    }
    if (activeBossType_ >= 0) snap.combatThreat = 0.9f;
    if (showingVale()) {
        const Vec3 waypoint = vale_.waypoint(position) - position;
        snap.playerZone = ValeLevel::district(position);
        snap.missionId = vale_.objective(position);
        snap.missionProgress = vale_.seals();
        snap.missionTarget = 2;
        snap.relicsCollected = vale_.secrets();
        const Vec3 side{std::cos(player_.getYawRad()), 0, -std::sin(player_.getYawRad())};
        auto measureSource = [&](Vec3 source, float range, float& volume, float& pan) {
            Vec3 offset = source - position;
            offset.y = 0.0f;
            const float distance = offset.length();
            const float near = clampf(1.0f - distance / range, 0.0f, 1.0f);
            volume = near * near;
            pan = Vec3::dot(side, offset.normalized()) * 0.8f;
        };
        measureSource(ValeQuest::kHearth, 16.0f, snap.hearthVolume, snap.hearthPan);
        measureSource(ValeLevel::nearestWater(position), 18.0f, snap.waterVolume, snap.waterPan);
        if (!enterFinale_) snap.interactSite = static_cast<int>(vale_.findTarget(position, player_.getYawRad()));
        snap.waypointDistMeters = std::hypot(waypoint.x, waypoint.z);
        snap.waypointRelAngleRad = wrapAngleRad(std::atan2(-waypoint.x, -waypoint.z) - player_.getYawRad());
    } else {
        const auto& objects = castleLevel_.getInteractables();
        const int target = castleLevel_.findInteractable(position, player_.getYawRad(), physics_);
        if (target >= 0) snap.interactSite = 17 + static_cast<int>(objects[static_cast<size_t>(target)].type);
#ifdef __EMSCRIPTEN__
        const int npc = missions_.findNpc(position, player_.getYawRad());
        if (npc >= 0) snap.interactSite = 20 + npc;
#endif
        const int side = static_cast<int>(snap.playerZone) - ZONE_WIDOW_OSSUARY;
        if (side >= 0 && side < 3 && !vale_.finaleCacheClaimed(side + 1)) {
            snap.missionId = 17 + side;
            const Vec3 point = CastleLevel::kWildCaches[side] - position;
            snap.waypointDistMeters = std::hypot(point.x, point.z);
            snap.waypointRelAngleRad = wrapAngleRad(std::atan2(-point.x, -point.z) - player_.getYawRad());
        }
        const Vec3 right{std::cos(player_.getYawRad()), 0, -std::sin(player_.getYawRad())};
        for (const auto& object : objects) {
            if (object.type != WorldInteractable::BONFIRE_REST) continue;
            const Vec3 delta = object.position - position;
            const float near = clampf(1.0f - delta.length() / 15.0f, 0, 1);
            if (near * near > snap.hearthVolume) {
                snap.hearthVolume = near * near;
                snap.hearthPan = 0.78f * Vec3::dot(right, delta.normalized());
            }
        }
        if (side == 1) {
            const Vec3 delta = CastleLevel::kWildCaches[1] - position;
            const float near = clampf(1.0f - std::hypot(delta.x, delta.z) / 27.0f, 0, 1);
            snap.waterVolume = near * near;
            snap.waterPan = 0.64f * Vec3::dot(right, delta.normalized());
        }
    }
    snap.writeToArray(hudOut);
}

#ifdef __EMSCRIPTEN__
int Engine::captureResume(float out[kResumeSize]) const {
    if (gameState_ != GAME_PLAYING) return -1;
    const Vec3 position = player_.getPosition();
    out[0] = position.x;
    out[1] = position.y;
    out[2] = position.z;
    out[3] = player_.getYawRad();
    out[4] = player_.getPitchRad();
    out[5] = player_.getHp();
    out[6] = static_cast<float>(flaskCharges_);
    out[7] = static_cast<float>(missions_.saveProgress());
    uint32_t objects = 0;
    if (!showingVale()) {
        const auto& interactables = castleLevel_.getInteractables();
        for (size_t i = 0; i < std::min<size_t>(interactables.size(), 16); ++i) {
            if (interactables[i].activated) objects |= 1u << i;
        }
    }
    out[8] = static_cast<float>(objects);
    out[9] = static_cast<float>(enterFinale_ ? vale_.saveFlags() & ~ValeQuest::kFinale : vale_.saveFlags());

    if (enterFinale_ || activeBossType_ >= 0 || damageFlashTimer_ > 0.0f) return 0;
    for (const auto& knight : knights_.getKnights()) {
        if (knight.isAlive() && knight.aggroed && (knight.pos - position).lengthSq() < 225.0f) return 0;
    }
    for (const auto& enemy : enemyRoster_.getEnemies()) {
        if (enemy.alive && enemy.animState != ANIM_IDLE &&
            (enemy.position - position).lengthSq() < 400.0f) return 0;
    }
    for (const auto& projectile : projectiles_.getProjectiles()) {
        if (projectile.active && projectile.hostile && (projectile.position - position).lengthSq() < 400.0f) return 0;
    }
    return player_.isGrounded() && physics_.isPlayablePosition(position) &&
        physics_.hasAuthoredFooting(position) ? 1 : 2;
}

void Engine::restoreResume(const float saved[kResumeSize], bool restorePosition) {
    for (int i = 0; i < kResumeSize; ++i) if (!std::isfinite(saved[i])) return;
    if (saved[9] != static_cast<float>(vale_.saveFlags())) return;
    if (!showingVale()) {
        missions_.restoreProgress(static_cast<uint32_t>(clampf(saved[7], 0, 2047)));
        auto& interactables = castleLevel_.getInteractables();
        const auto objects = static_cast<uint32_t>(clampf(saved[8], 0, 65535));
        for (size_t i = 0; i < std::min<size_t>(interactables.size(), 16); ++i) {
            interactables[i].activated = interactables[i].activated || (objects & (1u << i)) != 0;
        }
    }
    Vec3 position{saved[0], saved[1], saved[2]};
    const auto& cfg = player_.getConfig();
    bool hitWall = false;
    position = physics_.moveAlongWalls(position, {}, cfg.capsuleRadius, cfg.capsuleHeight,
                                       cfg.stairStepSnapHeight, hitWall);
    if (restorePosition && !hitWall && physics_.isPlayablePosition(position) &&
        physics_.hasAuthoredFooting(position)) {
        player_.restoreAt(position, saved[3], saved[4], saved[5]);
        lastSafeFooting_ = position;
    } else {
        player_.restoreAt(cfg.spawnPos, cfg.spawnYawRad, -0.03f, saved[5]);
    }
    flaskCharges_ = static_cast<int>(clampf(saved[6], 0.0f, static_cast<float>(maxFlaskCharges_)));
}

void Engine::retreatToRefuge() {
    const auto& cfg = player_.getConfig();
    Vec3 refuge = cfg.spawnPos;
    if (showingVale() && vale_.atCheckpoint()) {
        refuge = ValeQuest::kHearth + Vec3{2, 0, 0};
        refuge.y = ValeLevel::height(refuge.x, refuge.z);
    }
    player_.restoreAt(refuge, cfg.spawnYawRad, -0.03f, player_.getHp());
    lastSafeFooting_ = refuge;
    projectiles_.clear();
    hitstopTimer_ = damageFlashTimer_ = parryFlashTimer_ = 0.0f;
    activeBossHpNorm_ = -1.0f;
    activeBossType_ = -1;
}
#endif

int32_t Engine::stepAndRender(float dtSec, float hudOut[kHudFloatCount]) {
    if (rebuildLevel_ && renderer_.isInitialized()) buildCurrentLevel();
    const float clampedDt = clampf(dtSec, 0.0001f, cfg_.maxFrameDeltaSec);
    const float instFps = 1.0f / clampedDt;
    smoothedFps_ = lerpf(smoothedFps_, instFps, 0.12f);

    if (!paused_) {
        accumulator_ += clampedDt;
        int steps = 0;
        constexpr int kMaxSubsteps = 4;
        while (accumulator_ >= cfg_.fixedTimestepSec && steps < kMaxSubsteps) {
            stepFixed(cfg_.fixedTimestepSec);
            accumulator_ -= cfg_.fixedTimestepSec;
            ++steps;
            if (gateOpening_ >= ValeQuest::kGateOpeningSeconds) break;
        }
        if (steps == kMaxSubsteps && accumulator_ > cfg_.fixedTimestepSec) {
            accumulator_ = 0.0f;
        }
    } else {
        // Discard stale inputs accumulated while paused
        pendingInput_.lookDeltaX = 0.0f;
        pendingInput_.lookDeltaY = 0.0f;
        latchedAttack_ = false;
        latchedJump_ = false;
        latchedDodge_ = false;
        latchedFlask_ = false;
        latchedInteract_ = false;
    }

    if (gateOpening_ >= ValeQuest::kGateOpeningSeconds) {
        resetCurrentChapter();
        buildCurrentLevel();
        vale_.show(ValeMessage::Finale);
        pendingAudioFlags_ |= AUDIO_SHRINE_CLEANSE;
    }
    renderFrame();

    if (hudOut != nullptr) {
        fillHudSnapshot(hudOut);
    }

    const int32_t audio = pendingAudioFlags_;
    pendingAudioFlags_ = AUDIO_NONE;
    return audio;
}

}  // namespace psx
