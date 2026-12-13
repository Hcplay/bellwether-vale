#pragma once

#include <android/asset_manager.h>

#include <cstdint>
#include <string>

#include "CastleLevel.h"
#include "EnemyRoster.h"
#include "GameTypes.h"
#include "KnightAI.h"
#include "KnightModel.h"
#include "MissionSystem.h"
#include "PhysicsWorld.h"
#include "PlayerSword.h"
#include "ProjectileSystem.h"
#include "Renderer.h"
#include "ValeLevel.h"

namespace psx {

struct EngineConfig {
    float fixedTimestepSec = 1.0f / 60.0f;
    float maxFrameDeltaSec = 0.05f;
    float gravity = 22.0f;

    int defaultPresetIndex = 2;
    bool vertexSnapEnabled = false;
    bool ditherEnabled = true;
    float fovDegrees = 68.0f;
    float nearPlane = 0.15f;
    float farPlane = 220.0f;
    float fogStart = 14.0f;
    Vec3 fogColorRgb = {0.106f, 0.322f, 0.122f};

    float hitstopSec = 0.040f;
    float parryHitstopSec = 0.065f;
    float riposteDamageMultiplier = 1.50f;
    float cameraTraumaOnHit = 0.32f;
    float cameraTraumaOnHurt = 0.50f;
    float cameraTraumaOnParry = 0.45f;

    PlayerConfig player{};
    KnightConfig knight{};
};

/**
 * Top-level C++17 native game simulation & OpenGL ES 3.0 coordinator.
 * Owns fixed-60Hz simulation loop, combat resolution, HUD snapshot emission,
 * audio event flags, and PSX renderer orchestration.
 */
class Engine {
public:
    Engine() = default;
    ~Engine();

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    void init(AAssetManager* assetManager, const std::string& configJson, uint32_t campaignSave);
    void onSurfaceCreated();
    void onSurfaceChanged(int width, int height);
    void setInput(const PlayerInputState& input);

    int32_t stepAndRender(float dtSec, float hudOut[kHudFloatCount]);

    void setPsxPreset(int presetIndex);
    void setPsxOptions(bool vertexSnapEnabled, bool ditherEnabled, float fovDegrees);
    void setPaused(bool paused);
    bool graphicsReady() const { return renderer_.isInitialized(); }
    void resetGame();
#ifdef __EMSCRIPTEN__
    static constexpr int kResumeSize = 16;
    void setRoute(unsigned seed) { vale_.setRoute(seed); }
    void setComfort(int difficulty, bool reducedMotion) {
        player_.setDamageScale(difficulty==0 ? .48f : difficulty==2 ? 1.42f : 1.f);
        reducedMotion_ = reducedMotion;
        player_.setMotion(reducedMotion ? 0 : 1);
    }
    int captureResume(float out[kResumeSize]) const;
    void restoreResume(const float saved[kResumeSize], bool restorePosition);
    void retreatToRefuge();
#endif
    void shutdown();

private:
    void parseConfigJson(const std::string& json);
    void stepFixed(float dt);
    void resetCurrentChapter();
    bool restoreFootingIfOutside();
    void buildCurrentLevel();
    void restoreFinaleCaches();
    void interactFinale(const Vec3& position);
    void updateVale(const Vec3& position, bool interactPressed, float dt);
    void resolvePlayerAttack(const PlayerStepResult& playerStep);
    void resolveKnightStrikes(const KnightStepResult& knightStep);
    void renderFrame();
    void fillHudSnapshot(float hudOut[kHudFloatCount]) const;

    AAssetManager* assetManager_ = nullptr;
    EngineConfig cfg_{};

    Renderer renderer_;
    PhysicsWorld physics_;
    CastleLevel castleLevel_;
    ValeLevel valeLevel_;
    ValeQuest vale_;
    KnightModel knightModel_;
    KnightManager knights_;
    EnemyRoster enemyRoster_;
    ProjectileSystem projectiles_;
    MissionSystem missions_;
    PlayerController player_;
    Vec3 lastSafeFooting_{};

    PlayerInputState pendingInput_{};
    bool latchedAttack_ = false;
    bool latchedJump_ = false;
    bool latchedDodge_ = false;
    bool latchedFlask_ = false;
    bool latchedInteract_ = false;
    bool latchedPulse_ = false;
    float resonance_ = 40;
    float pulseAge_ = 1;
    Vec3 pulseOrigin_{};
    bool reducedMotion_ = false;
    // Store the two completed vows in the high bits of the mission save word.
    static constexpr unsigned kVowMask = 3u << 11;
    unsigned vows_ = 0;
    struct Vow {
        int id, step;
        Vec3 target;
        unsigned bit;
    };
    Vow currentVow() const;
    bool canFinishVow(Vec3 player) const;
    void finishVow();
    int checkpoint_ = 0;
    Vec3 refuge() const;
    uint32_t objectFlags() const;
    void charge(float amount);
    void ringBell();
    bool enterFinale_ = false;
    float gateOpening_ = 0.0f;
    bool showingVale() const { return enterFinale_ || !vale_.inFinale(); }
    bool rebuildLevel_ = false;

    int flaskCharges_ = 3;
    int maxFlaskCharges_ = 3;
    float activeBossHpNorm_ = -1.0f;
    int activeBossType_ = -1;
    bool bloodWitchDefeated_ = false;
    bool archWizardDefeated_ = false;

    bool paused_ = false;

    float accumulator_ = 0.0f;
    float worldTimeSec_ = 0.0f;
    float hitstopTimer_ = 0.0f;
    float parryFlashTimer_ = 0.0f;
    float damageFlashTimer_ = 0.0f;
    Vec3 impactOrigin_{};
    float impactAge_ = 1.0f;
    bool impactParry_ = false;
    float smoothedFps_ = 60.0f;

    GameState gameState_ = GAME_PLAYING;
    int killsCount_ = 0;
    float score_ = 0.0f;
    int32_t pendingAudioFlags_ = AUDIO_NONE;
};

}  // namespace psx
