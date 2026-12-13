// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_runtime.hpp"
#include "ai_strategic_membership.hpp"
#include "player_ownership.hpp"
namespace bf {
// Retained BotMain/SAI identity for an actual independently owned player. This
// joins existing lifecycle consumers; it does not replace AIMain population,
// behavior construction, the server soldier factory or strategic scheduling.
// The binding and supplied owners must outlive both manager and roster.
class AiInfantryLifecycle {
    SoldierPlayerOwner& owner_;
    AiBotRuntime& manager_;
    AiStrategicRoster* roster_=nullptr;
    bool strategicAdmissionQueued_=false;
    int side_;
    std::optional<unsigned> slot_;
    AiBotRuntimeEntry entry_;
    AiStrategicBot strategic_;
    void validateRegistration()const;
public:
    AiInfantryLifecycle(SoldierPlayerOwner&,AiBotRuntime&,AiStrategicRoster&,
        std::function<const AiStrategicInformation*()> actualEquipment);
    // Registration constructs the binding before Main selects its optional SAI.
    AiInfantryLifecycle(SoldierPlayerOwner&,AiBotRuntime&,int side,
        std::function<const AiStrategicInformation*()> actualEquipment);
    AiInfantryLifecycle(const AiInfantryLifecycle&)=delete;
    AiInfantryLifecycle& operator=(const AiInfantryLifecycle&)=delete;
    AiBotRuntimeEntry& schedule(){return entry_;}
    AiStrategicBot& strategic(){return strategic_;}
    unsigned index()const;
    int side()const{return side_;}
    SoldierPlayerOwner& player()const{return owner_;}
    // Existing AIMain max-bot/morale/behavior admission must precede this call.
    // Registers the stable dead slot, then queues SAI admission. Transition
    // remains false until the real roster.prepare dead-admission branch.
    unsigned registerUnspawned();
    unsigned registerUnspawnedManager();
    void queueStrategicAdmission();
    void queueStrategicAdmission(AiStrategicRoster*);
    // Final server notification after ownership, alive, Kit and final pose.
    // Uses both actual BotMain refresh operations supplied by the caller.
    bool spawned(ObjectNode* controlled,const AiLiveInformationWorld&,
        const AiBotSpawnProviders&,const AiStrategicAliveProviders&);
    // Called after the actual server clears alive and publishes its death
    // camera. Uses the original synchronous SAI death consumer, not the
    // unrelated deferred deadNotifications queue.
    void killed(const std::function<bool()>& strategicEnabled,
        const AiStrategicRosterProviders&);
};
}
