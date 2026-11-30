#pragma once

#include <string>
#include <vector>

#include "CastleLevel.h"
#include "GameTypes.h"

namespace psx {

enum MissionId : int32_t {
    MISSION_BREACH_CITADEL = 0,
    MISSION_CLEANSE_SHRINES = 1,
    MISSION_SLAY_BLOOD_WITCH = 2,
    MISSION_SLAY_ARCH_WIZARD = 3,
    MISSION_COMPLETE = 4
};

struct FriendlyNpc {
    std::string name;
    std::string dialogue;
    Vec3 position = {0.0f, 0.0f, 0.0f};
    float radius = 2.8f;
    bool spoken = false;
};

struct HiddenRelic {
    std::string name;
    std::string banner;
    Vec3 position = {0.0f, 0.0f, 0.0f};
    float radius = 2.4f;
    bool collected = false;
};

struct MissionStatus {
    MissionId currentMission = MISSION_BREACH_CITADEL;
    int progress = 0;
    int target = 2;
    Vec3 waypoint = {4.2f, 0.0f, -38.5f};
    float waypointDist = 0.0f;
    float waypointRelAngleRad = 0.0f;
    int relicsCollected = 0;
    int npcsSpoken = 0;
    int easterEggsFound = 0;
    std::string activeBanner;
    float bannerTimer = 0.0f;
    bool mireAltarCleansed = false;
    bool spiresCrownClaimed = false;
    bool justDiscoveredEvent = false;
};

class MissionSystem {
public:
    void reset();
    int findNpc(const Vec3& position, float yaw) const;
    void speakToNpc(int index);
    uint32_t saveProgress() const;
    void restoreProgress(uint32_t flags);

    void update(const Vec3& playerPos,
                float playerYawRad,
                int aliveCitadelKnights,
                const std::vector<WorldInteractable>& interactables,
                bool bloodWitchDefeated,
                bool archWizardDefeated,
                float dtSec = 0.016f, bool automaticDialogue = true);

    const MissionStatus& getStatus() const { return status_; }
    const std::vector<FriendlyNpc>& getNpcs() const { return npcs_; }
    const std::vector<HiddenRelic>& getHiddenRelics() const { return hiddenRelics_; }

private:
    MissionStatus status_{};
    std::vector<FriendlyNpc> npcs_;
    std::vector<HiddenRelic> hiddenRelics_;
};

}  // namespace psx
