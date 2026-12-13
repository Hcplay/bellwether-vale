#pragma once

#include <array>
#include <cstdint>
#include "GameTypes.h"

namespace psx {

enum class ValeSite : int {
    None, Keeper, Hearth, Inscription, MoonBell, AshBell, ThornBell,
    Ferryman, Locket, WatchChest, Shortcut, Lantern, Echo, Gate, MillSeal, OrchardSeal, Monastery, FireBasin = 23, Beacon, Pilgrim
};

enum class ValeMessage : int {
    None, Arrival, Keeper, Rested, Inscription, BellOne, BellTwo, BellWrong,
    BellSeal, Ferryman, FoundLocket, RiverSeal, WatchLocked, WatchReward,
    Shortcut, Lantern, Echo, GateLocked, Finale, RoadWarden, RoadCleared, GateOpening, MillRecovered, OrchardRecovered,
    MonasteryLocked, MonasteryBlessing, OssuaryCache, CloisterCache, SpireCache, FootingRestored, Aldric, Morwen, Vaelen,
    FireRested, RelicChest, Shrine, MoonRelic, Chalice, CrownRelic, Mire, WitchFalls, CantorFalls, WardenGift,
    FlameLit, FlameReturned, FireMissing, NeedCantor, PilgrimSaved, SpiritReleased
};

struct ValePoint {
    ValeSite site;
    Vec3 position;
};

class ValeQuest {
public:
    static constexpr Vec3 kSpawn = {0.0f, 0.0f, 12.8f};
    static constexpr Vec3 kHearth = {-5.0f, 0.0f, 2.0f};
    static constexpr Vec3 kWatchKnight = {-30.0f, 0.0f, -55.0f};
    static constexpr uint32_t kFinale = 1u << 10;
    static constexpr uint32_t kSaveMask = (1u << 24) - 1;
    static constexpr int kRoadWardenId = 104;
    static constexpr Vec3 kRoadWarden = {4.4f, 0.0f, -13.0f};
    static constexpr float kGateOpeningSeconds = 1.55f;
    static constexpr Vec3 kMill{-77.0f, 0.0f, -19.0f};
    static constexpr Vec3 kOrchard{73.0f, 0.0f, -49.0f};
    static constexpr Vec3 kMonastery{-51.0f, 0.0f, -103.0f};
    static const std::array<ValePoint, 16> kPoints;

    // Each road has a fork, a guardian and a north beacon. Pick the route
    // once per campaign. All three stages use the same coordinates as the HUD.
    void setRoute(unsigned seed) { route_ = seed % 128; }
    int route() const { return route_; }
    Vec3 basin() const { return route_ & 1 ? Vec3{-11,0,-10} : Vec3{12,0,-10}; }
    Vec3 cantor() const { return route_ & 2 ? Vec3{-6,0,-35} : Vec3{7,0,-33}; }
    Vec3 beacon() const { return route_ & 4 ? Vec3{-7,0,-62} : Vec3{8,0,-61}; }
    bool lit() const { return has(1u << 21); }
    bool silenced() const { return has(1u << 22); }
    bool rekindled() const { return has(1u << 23); }
    void defeatCantor() { flags_ |= 1u << 22; show(ValeMessage::CantorFalls); }
    void restore(uint32_t flags);
    void tick(float dt);
    int bellProgress() const { return bellProgress_; }
    bool readStone() const { return has(kReadStone); }
    bool seeksLocket() const { return has(kTalkedFerryman) && !locketFound(); }
    int messageSerial() const { return messageSerial_; }
    ValeSite findTarget(const Vec3& position, float yaw) const;
    void activate(ValeSite site, bool watchKnightDefeated);
    void encounterRoadWarden();
    bool defeatRoadWarden();
    float bellRingTime(int bell) const { return bellRingTimes_[bell]; }
    float shortcutLift() const { return shortcutLift_; }

    bool inFinale() const { return has(kFinale); }
    bool atCheckpoint() const { return has(kRested); }
    bool shortcutOpen() const { return has(kShortcut); }
    bool finaleCacheClaimed(int cacheId) const;
    bool claimFinaleCache(int cacheId);
    bool millFound() const { return has(kMillSeal); }
    bool orchardFound() const { return has(kOrchardSeal); }
    bool monasteryBlessed() const { return has(kMonasterySeal); }
    bool roadCleared() const { return has(kRoadCleared); }
    bool hasUpgrade() const { return has(kWatchReward); }
    bool locketFound() const { return has(kLocket); }
    bool echoFound() const { return has(kEcho); }
    bool healthReward() const { return has(kLantern); }
    bool chapelComplete() const { return has(kBellSeal); }
    bool riverComplete() const { return has(kRiverSeal); }
    int seals() const { return chapelComplete() + riverComplete(); }
    int secrets() const { return has(kLantern) + has(kEcho); }
    uint32_t saveFlags() const { return flags_; }
    ValeMessage message() const { return message_; }
    Vec3 waypoint(const Vec3& playerPosition) const;
    int objective(const Vec3& playerPosition) const;
    void show(ValeMessage message);

private:
    static constexpr uint32_t kTalkedKeeper = 1u << 0;
    static constexpr uint32_t kRested = 1u << 1;
    static constexpr uint32_t kBellSeal = 1u << 2;
    static constexpr uint32_t kTalkedFerryman = 1u << 3;
    static constexpr uint32_t kLocket = 1u << 4;
    static constexpr uint32_t kRiverSeal = 1u << 5;
    static constexpr uint32_t kWatchReward = 1u << 6;
    static constexpr uint32_t kShortcut = 1u << 7;
    static constexpr uint32_t kLantern = 1u << 8;
    static constexpr uint32_t kEcho = 1u << 9;
    static constexpr uint32_t kRoadCleared = 1u << 11;
    static constexpr uint32_t kMillSeal = 1u << 12;
    static constexpr uint32_t kOrchardSeal = 1u << 13;
    static constexpr uint32_t kMonasterySeal = 1u << 14;

    static constexpr uint32_t kReadStone = 1u << 18;
    static constexpr uint32_t kBellSteps = 3u << 19;
    int messageSerial_ = 0;
    bool has(uint32_t mask) const { return (flags_ & mask) != 0; }
    bool isAvailable(ValeSite site) const;
    int route_ = 0;
    uint32_t flags_ = 0;
    int bellProgress_ = 0;
    std::array<float, 3> bellRingTimes_{};
    float shortcutLift_ = 0.0f;
    bool roadWardenAnnounced_ = false;
    ValeMessage message_ = ValeMessage::None;
    float messageTime_ = 0.0f;
};

}  // namespace psx
