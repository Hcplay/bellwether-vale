#include "ValeQuest.h"

#include <cmath>

namespace psx {

const std::array<ValePoint, 16> ValeQuest::kPoints = {{
    {ValeSite::Keeper,      {  0.0f, 0.0f,  -0.5f}},
    {ValeSite::Hearth,      kHearth},
    {ValeSite::Inscription, { -27.0f, 0.0f, -20.0f}},
    {ValeSite::MoonBell,    { -32.5f, 0.0f, -25.0f}},
    {ValeSite::AshBell,     { -27.0f, 0.0f, -28.0f}},
    {ValeSite::ThornBell,   { -21.5f, 0.0f, -25.0f}},
    {ValeSite::Ferryman,    {  26.0f, 0.0f, -20.0f}},
    {ValeSite::Locket,      {  40.0f, 0.0f, -38.0f}},
    {ValeSite::WatchChest,  { -30.0f, 0.0f, -61.0f}},
    {ValeSite::Shortcut,    { -16.0f, 0.0f, -40.2f}},
    {ValeSite::Lantern,     { -45.0f, 0.0f, -32.0f}},
    {ValeSite::Echo,        {  43.0f, 0.0f, -61.0f}},
    {ValeSite::Gate,        {   0.0f, 0.0f, -71.0f}},
    {ValeSite::MillSeal,    kMill},
    {ValeSite::OrchardSeal, kOrchard},
    {ValeSite::Monastery,   kMonastery},
}};

namespace {

Vec3 positionOf(ValeSite site) {
    for (const ValePoint& point : ValeQuest::kPoints) {
        if (point.site == site) return point.position;
    }
    return {};
}

float distanceSquared(const Vec3& a, const Vec3& b) {
    const float dx = a.x - b.x;
    const float dz = a.z - b.z;
    return dx * dx + dz * dz;
}

}  // namespace

void ValeQuest::restore(uint32_t flags) {
    flags_ = flags & kSaveMask;
    bellProgress_ = 0;
    bellRingTimes_.fill(0.0f);
    shortcutLift_ = shortcutOpen() ? 1.0f : 0.0f;
    roadWardenAnnounced_ = roadCleared();
    show(flags_ == 0 ? ValeMessage::Arrival : ValeMessage::None);
}

void ValeQuest::show(ValeMessage message) {
    message_ = message;
    messageTime_ = 5.5f;
}

void ValeQuest::encounterRoadWarden() {
    if (roadWardenAnnounced_) return;
    roadWardenAnnounced_ = true;
    show(ValeMessage::RoadWarden);
}

bool ValeQuest::defeatRoadWarden() {
    if (roadCleared()) return false;
    flags_ |= kRoadCleared;
    show(ValeMessage::RoadCleared);
    return true;
}

bool ValeQuest::finaleCacheClaimed(int cacheId) const {
    return cacheId >= 1 && cacheId <= 3 && has(1u << (14 + cacheId));
}

bool ValeQuest::claimFinaleCache(int cacheId) {
    if (!inFinale() || cacheId < 1 || cacheId > 3 || finaleCacheClaimed(cacheId)) return false;
    flags_ |= 1u << (14 + cacheId);
    show(static_cast<ValeMessage>(static_cast<int>(ValeMessage::OssuaryCache) + cacheId - 1));
    return true;
}

void ValeQuest::tick(float dt) {
    for (float& time : bellRingTimes_) time = std::max(0.0f, time - dt);
    if (shortcutOpen()) shortcutLift_ = std::min(1.0f, shortcutLift_ + dt * 1.2f);
    messageTime_ -= dt;
    if (messageTime_ <= 0.0f) message_ = ValeMessage::None;
}

bool ValeQuest::isAvailable(ValeSite site) const {
    switch (site) {
        case ValeSite::MoonBell:
        case ValeSite::AshBell:
        case ValeSite::ThornBell: return !chapelComplete();
        case ValeSite::Locket: return !has(kLocket);
        case ValeSite::WatchChest: return !hasUpgrade();
        case ValeSite::Shortcut: return !shortcutOpen();
        case ValeSite::Lantern: return !healthReward();
        case ValeSite::Echo: return !has(kEcho);
        case ValeSite::MillSeal: return !millFound();
        case ValeSite::OrchardSeal: return !orchardFound();
        case ValeSite::Monastery: return !monasteryBlessed();
        case ValeSite::None: return false;
        default: return true;
    }
}

ValeSite ValeQuest::findTarget(const Vec3& position, float yaw) const {
    ValeSite closest = ValeSite::None;
    float closestDistance = 3.4f * 3.4f;
    const Vec3 facing{-std::sin(yaw), 0.0f, -std::cos(yaw)};
    for (const ValePoint& point : kPoints) {
        if (!isAvailable(point.site) || std::fabs(position.y - point.position.y) > 2.2f) continue;
        const float distance = distanceSquared(position, point.position);
        const Vec3 direction = point.position - position;
        const float dot = direction.x * facing.x + direction.z * facing.z;
        if (distance < closestDistance && (distance < 0.85f * 0.85f || dot > std::sqrt(distance) * 0.55f)) {
            closest = point.site;
            closestDistance = distance;
        }
    }
    return closest;
}

void ValeQuest::activate(ValeSite site, bool watchKnightDefeated) {
    if (!isAvailable(site)) return;
    switch (site) {
        case ValeSite::Keeper:
            flags_ |= kTalkedKeeper;
            show(ValeMessage::Keeper);
            break;
        case ValeSite::Hearth:
            flags_ |= kRested;
            show(ValeMessage::Rested);
            break;
        case ValeSite::Inscription:
            show(ValeMessage::Inscription);
            break;
        case ValeSite::MoonBell:
        case ValeSite::AshBell:
        case ValeSite::ThornBell: {
            const int bell = static_cast<int>(site) - static_cast<int>(ValeSite::MoonBell);
            bellRingTimes_[bell] = 1.25f;
            constexpr ValeSite order[] = {ValeSite::MoonBell, ValeSite::AshBell, ValeSite::ThornBell};
            if (site != order[bellProgress_]) {
                bellProgress_ = 0;
                show(ValeMessage::BellWrong);
            } else if (++bellProgress_ == 3) {
                bellProgress_ = 0;
                flags_ |= kBellSeal;
                show(ValeMessage::BellSeal);
            } else {
                show(bellProgress_ == 1 ? ValeMessage::BellOne : ValeMessage::BellTwo);
            }
            break;
        }
        case ValeSite::Ferryman:
            flags_ |= kTalkedFerryman;
            if (has(kLocket)) {
                flags_ |= kRiverSeal;
                show(ValeMessage::RiverSeal);
            } else {
                show(ValeMessage::Ferryman);
            }
            break;
        case ValeSite::Locket:
            flags_ |= kLocket;
            show(ValeMessage::FoundLocket);
            break;
        case ValeSite::WatchChest:
            if (watchKnightDefeated) flags_ |= kWatchReward;
            show(watchKnightDefeated ? ValeMessage::WatchReward : ValeMessage::WatchLocked);
            break;
        case ValeSite::Shortcut:
            flags_ |= kShortcut;
            show(ValeMessage::Shortcut);
            break;
        case ValeSite::Lantern:
            flags_ |= kLantern;
            show(ValeMessage::Lantern);
            break;
        case ValeSite::Echo:
            flags_ |= kEcho;
            show(ValeMessage::Echo);
            break;
        case ValeSite::Gate:
            if (seals() == 2) flags_ |= kFinale;
            show(inFinale() ? ValeMessage::Finale : ValeMessage::GateLocked);
            break;
        case ValeSite::MillSeal:
            flags_ |= kMillSeal;
            show(ValeMessage::MillRecovered);
            break;
        case ValeSite::OrchardSeal:
            flags_ |= kOrchardSeal;
            show(ValeMessage::OrchardRecovered);
            break;
        case ValeSite::Monastery:
            if (millFound() && orchardFound()) flags_ |= kMonasterySeal;
            show(monasteryBlessed() ? ValeMessage::MonasteryBlessing : ValeMessage::MonasteryLocked);
            break;
        case ValeSite::None:
            break;
    }
}

int ValeQuest::objective(const Vec3& playerPosition) const {
    if (!has(kTalkedKeeper) && seals() == 0 && !roadCleared()) return 10;
    if (!roadCleared() && seals() == 0 && std::fabs(playerPosition.x) < 13.0f &&
        playerPosition.z > -22.0f) return 20;
    if (!millFound() && playerPosition.x < -55.0f && playerPosition.z > -70.0f) return 14;
    if (!orchardFound() && playerPosition.x > 53.0f) return 15;
    if (!monasteryBlessed() && playerPosition.z < -84.0f) {
        if (!millFound()) return 14;
        if (!orchardFound()) return 15;
        return 16;
    }
    if (seals() == 2) return 13;
    if (chapelComplete()) return 12;
    if (riverComplete()) return 11;
    return distanceSquared(playerPosition, positionOf(ValeSite::Inscription)) <
                   distanceSquared(playerPosition, positionOf(ValeSite::Ferryman)) ? 11 : 12;
}

Vec3 ValeQuest::waypoint(const Vec3& playerPosition) const {
    switch (objective(playerPosition)) {
        case 10: return positionOf(ValeSite::Keeper);
        case 11: return positionOf(ValeSite::Inscription);
        case 12: return positionOf(has(kTalkedFerryman) && !has(kLocket)
                                       ? ValeSite::Locket : ValeSite::Ferryman);
        case 14: return kMill;
        case 15: return kOrchard;
        case 16: return kMonastery;
        case 20: return kRoadWarden;
        default: return positionOf(ValeSite::Gate);
    }
}

}  // namespace psx
