#include "MissionSystem.h"

#include <algorithm>
#include <cmath>

namespace psx {

namespace {
constexpr Vec3 kMireAltarPos = {0.0f, -0.35f, -162.0f};
constexpr float kMireAltarRadius = 3.0f;
constexpr Vec3 kSpiresCrownPos = {0.0f, 4.5f, -242.0f};
constexpr float kSpiresCrownRadius = 3.0f;
constexpr float kBannerDurationSec = 5.0f;
}  // namespace

void MissionSystem::reset() {
    status_ = MissionStatus{};
    status_.currentMission = MISSION_BREACH_CITADEL;
    status_.progress = 0;
    status_.target = 2;
    status_.waypoint = {4.2f, 0.0f, -38.5f};

    npcs_ = {
        {
            "Wounded Knight Aldric",
            "Aldric: 'The gate is breached, traveler. Seek the Ash Graveyard shrines—not every battle need be fought.'",
            {4.2f, 0.0f, -38.5f},
            2.8f,
            false
        },
        {
            "Swamp Hermit Morwen",
            "Morwen: 'The Mire Altar weeps. Cleanse it quietly, and the Blood Witch may leave you be.'",
            {-14.0f, -0.35f, -148.0f},
            2.8f,
            false
        },
        {
            "Keeper Vaelen",
            "Vaelen: 'Ascend the Causeway. Claim the Spire's Crown—or test your steel against Malakor.'",
            {5.5f, 1.2f, -206.0f},
            2.8f,
            false
        }
    };

    hiddenRelics_ = {
        {
            "Moonlight Greatsword",
            "Discovered Relic: Moonlight Greatsword — 'A pale blade of guidance.'",
            {-28.0f, 0.0f, -92.0f},
            2.4f,
            false
        },
        {
            "Ashen Estus Chalice",
            "Discovered Relic: Ashen Estus Chalice — 'Warmth for the long dark.'",
            {26.0f, 0.0f, -118.0f},
            2.4f,
            false
        },
        {
            "Crown of the First King",
            "Discovered Relic: Crown of the First King — 'Forgotten majesty.'",
            {18.0f, 3.0f, -225.0f},
            2.4f,
            false
        }
    };
}

int MissionSystem::findNpc(const Vec3& position, float yaw) const {
    const Vec3 forward{-std::sin(yaw), 0.0f, -std::cos(yaw)};
    int index = -1;
    float best = 3.0f;
    for (size_t i = 0; i < npcs_.size(); ++i) {
        const FriendlyNpc& npc = npcs_[i];
        if (std::fabs(position.y - npc.position.y) > 2.5f) continue;
        const Vec3 delta = npc.position - position;
        const float distance = std::hypot(delta.x, delta.z);
        if (distance > npc.radius || distance >= best ||
            (distance > 0.8f && Vec3::dot(delta, forward) < distance * 0.42f)) continue;
        best = distance;
        index = static_cast<int>(i);
    }
    return index;
}

void MissionSystem::speakToNpc(int index) {
    npcs_[static_cast<size_t>(index)].spoken = true;
}

uint32_t MissionSystem::saveProgress() const {
    uint32_t flags = static_cast<uint32_t>(status_.currentMission);
    for (size_t i = 0; i < npcs_.size(); ++i) if (npcs_[i].spoken) flags |= 1u << (3 + i);
    for (size_t i = 0; i < hiddenRelics_.size(); ++i) if (hiddenRelics_[i].collected) flags |= 1u << (6 + i);
    if (status_.mireAltarCleansed) flags |= 1u << 9;
    if (status_.spiresCrownClaimed) flags |= 1u << 10;
    return flags;
}

void MissionSystem::restoreProgress(uint32_t flags) {
    status_.currentMission = static_cast<MissionId>(std::min(flags & 7u, 4u));
    for (size_t i = 0; i < npcs_.size(); ++i) npcs_[i].spoken = (flags & (1u << (3 + i))) != 0;
    for (size_t i = 0; i < hiddenRelics_.size(); ++i) hiddenRelics_[i].collected = (flags & (1u << (6 + i))) != 0;
    status_.mireAltarCleansed = (flags & (1u << 9)) != 0;
    status_.spiresCrownClaimed = (flags & (1u << 10)) != 0;
}

void MissionSystem::update(const Vec3& playerPos,
                           float playerYawRad,
                           int aliveCitadelKnights,
                           const std::vector<WorldInteractable>& interactables,
                           bool bloodWitchDefeated,
                           bool archWizardDefeated,
                           float dtSec, bool automaticDialogue) {
    (void)aliveCitadelKnights;
    status_.justDiscoveredEvent = false;

    if (status_.bannerTimer > 0.0f) {
        status_.bannerTimer -= dtSec;
        if (status_.bannerTimer <= 0.0f) {
            status_.bannerTimer = 0.0f;
            status_.activeBanner.clear();
        }
    }

    // Check friendly NPCs (2.8m proximity)
    int spokenCount = 0;
    for (auto& npc : npcs_) {
        const float d = std::hypot(playerPos.x - npc.position.x, playerPos.z - npc.position.z);
        if (automaticDialogue && d <= npc.radius && !npc.spoken) {
            npc.spoken = true;
            status_.activeBanner = npc.dialogue;
            status_.bannerTimer = kBannerDurationSec;
            status_.justDiscoveredEvent = true;
        }
        if (npc.spoken) ++spokenCount;
    }
    status_.npcsSpoken = spokenCount;

    // Check hidden dark fantasy Easter eggs / relics (2.4m proximity)
    int eggCount = 0;
    Vec3 nextEggPos = hiddenRelics_.empty() ? Vec3{-28.0f, 0.0f, -92.0f} : hiddenRelics_[0].position;
    bool foundUncollectedEgg = false;
    for (auto& relic : hiddenRelics_) {
        const float d = std::hypot(playerPos.x - relic.position.x, playerPos.z - relic.position.z);
        if (d <= relic.radius && !relic.collected) {
            relic.collected = true;
            status_.activeBanner = relic.banner;
            status_.bannerTimer = kBannerDurationSec;
            status_.justDiscoveredEvent = true;
        }
        if (relic.collected) {
            ++eggCount;
        } else if (!foundUncollectedEgg || (relic.position-playerPos).lengthSq() <
                   (nextEggPos-playerPos).lengthSq()) {
            nextEggPos = relic.position;
            foundUncollectedEgg = true;
        }
    }
    status_.easterEggsFound = eggCount;

    int shrinesCleansed = 0;
    int totalShrines = 0;
    int relics = 0;
    Vec3 nextShrine = {0.0f, 0.0f, -106.0f};
    bool foundUncleansed = false;

    for (const auto& obj : interactables) {
        if (obj.type == WorldInteractable::CURSED_SHRINE) {
            ++totalShrines;
            if (obj.activated) {
                ++shrinesCleansed;
            } else if (!foundUncleansed || (obj.position-playerPos).lengthSq() <
                       (nextShrine-playerPos).lengthSq()) {
                nextShrine = obj.position;
                foundUncleansed = true;
            }
        } else if (obj.type == WorldInteractable::RELIC_CHEST && obj.activated) {
            ++relics;
        }
    }
    status_.relicsCollected = relics + eggCount;

    // Stage 0: Speak with Wounded Knight Aldric & step through the Breached Gate
    if (status_.currentMission == MISSION_BREACH_CITADEL) {
        const bool aldricSpoken = !npcs_.empty() && npcs_[0].spoken;
        const bool passedGate = playerPos.z < -41.5f;
        status_.progress = (aldricSpoken ? 1 : 0) + (passedGate ? 1 : 0);
        status_.target = 2;
        status_.waypoint = aldricSpoken ? Vec3{0.0f, 0.0f, -42.5f} : npcs_[0].position;
        if (aldricSpoken && passedGate) {
            status_.currentMission = MISSION_CLEANSE_SHRINES;
        }
    }

    // Stage 1: Light 3 Cursed Shrines & discover at least 1 Hidden Relic in the Ash Graveyard
    if (status_.currentMission == MISSION_CLEANSE_SHRINES) {
        const int shrineTarget = totalShrines > 0 ? totalShrines : 3;
        const bool hasOneRelic = status_.relicsCollected >= 1;
        status_.progress = shrinesCleansed + (hasOneRelic ? 1 : 0);
        status_.target = shrineTarget + 1;
        status_.waypoint = foundUncleansed ? nextShrine : nextEggPos;
        if (totalShrines > 0 && shrinesCleansed >= totalShrines && hasOneRelic) {
            status_.currentMission = MISSION_SLAY_BLOOD_WITCH;
        }
    }

    // The Drowned Choir can lead a player here before the main quest.
    const float dAltar = std::hypot(playerPos.x - kMireAltarPos.x, playerPos.z - kMireAltarPos.z);
    if (dAltar <= kMireAltarRadius && !status_.mireAltarCleansed) {
        status_.mireAltarCleansed = true;
        status_.activeBanner = "Mire Altar cleansed! The swamp's curse lifts.";
        status_.bannerTimer = kBannerDurationSec;
        status_.justDiscoveredEvent = true;
    }

    // Stage 2: Meet Swamp Hermit Morwen & cleanse the Mire Altar (Witch encounter is optional)
    if (status_.currentMission == MISSION_SLAY_BLOOD_WITCH) {
        const bool morwenSpoken = npcs_.size() > 1 && npcs_[1].spoken;
        const bool altarDone = status_.mireAltarCleansed || bloodWitchDefeated;
        status_.progress = (morwenSpoken ? 1 : 0) + (altarDone ? 1 : 0);
        status_.target = 2;
        status_.waypoint = morwenSpoken ? kMireAltarPos : (npcs_.size() > 1 ? npcs_[1].position : kMireAltarPos);
        if (morwenSpoken && altarDone) {
            status_.currentMission = MISSION_SLAY_ARCH_WIZARD;
        }
    }

    // Stage 3: Ascend the Obsidian Causeway & claim the Spire's Crown (or challenge Arch-Wizard Malakor)
    if (status_.currentMission == MISSION_SLAY_ARCH_WIZARD) {
        const float dCrown = std::hypot(playerPos.x - kSpiresCrownPos.x, playerPos.z - kSpiresCrownPos.z);
        if (dCrown <= kSpiresCrownRadius && !status_.spiresCrownClaimed) {
            status_.spiresCrownClaimed = true;
            status_.activeBanner = "Spire's Crown claimed! The realm is yours to roam.";
            status_.bannerTimer = kBannerDurationSec;
            status_.justDiscoveredEvent = true;
        }
        const bool crownDone = status_.spiresCrownClaimed || archWizardDefeated;
        status_.progress = crownDone ? 1 : 0;
        status_.target = 1;
        status_.waypoint = kSpiresCrownPos;
        if (crownDone) {
            status_.currentMission = MISSION_COMPLETE;
        }
    }

    // Stage 4: Realm Explored — Free Roam & Secret Hunting
    if (status_.currentMission == MISSION_COMPLETE) {
        status_.progress = status_.easterEggsFound;
        status_.target = static_cast<int>(hiddenRelics_.size());
        status_.waypoint = foundUncollectedEgg ? nextEggPos : kSpiresCrownPos;
    }

    const float dx = status_.waypoint.x - playerPos.x;
    const float dz = status_.waypoint.z - playerPos.z;
    status_.waypointDist = std::hypot(dx, dz);

    // Relative angle to player's look direction (0 = straight ahead)
    const float targetYaw = std::atan2(-dx, -dz);
    status_.waypointRelAngleRad = wrapAngleRad(targetYaw - playerYawRad);
}

}  // namespace psx
