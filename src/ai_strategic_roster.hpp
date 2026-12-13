// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_strategic_spawn.hpp"
#include <list>
#include <memory>
namespace bf {
struct AiStrategicBot {
    std::function<int()> id;
    std::function<bool()> isDead;
    std::function<void(bool)> setInTransition;
    std::function<const AiStrategicInformation*()> currentEquipment;
    // Fresh BFPlayer requested-group/side values and retained setters.
    std::function<AiBotSpawnSelection()> spawnSelection;
    std::function<uint32_t()> equipmentHandle={};
};
struct AiStrategicBotInfo {
    AiStrategicBot* bot=nullptr;
    int assignedObject=-1,lastOrderedSquare=-1,presentObject=-1;
    float elapsed=0,field14=0;
};
struct AiStrategicRosterProviders {
    // Exact SAI::setBotIsAlive, handleTeleportingBot and BotInfo::remove
    // producers. Required when their branches run; no guessed area assignment.
    std::function<void(int)> setAlive,handleTeleport;
    std::function<void(AiStrategicBotInfo&)> removeFromAreas;
};
// Owns original SAI BotInfo records, not BotMain/BFPlayer/Soldier actors.
// Stable slot capacity is supplied by original maxBots; it never renumbers.
class AiStrategicRoster {
public:
    explicit AiStrategicRoster(size_t capacity):slots_(capacity){}
    void addBot(AiStrategicBot*); // null ignored, admission deferred to prepare.
    void setDead(int,const AiStrategicRosterProviders&);
    // SAI::handleTeleportingBot: reserves a group, transitions strategic
    // membership, then asks the server to move the existing living player.
    bool teleport(int slot,int side,const AiSpawnEnvironment&,const AiStrategicRosterProviders&,
        const std::function<void(int)>& setSpawnGroup,const std::function<void()>& serverTransfer);
    void removeBot(AiStrategicBot&,const AiStrategicRosterProviders&);
    AiStrategicBotInfo* info(int)const;
    int currentObject(int slot)const{
        const auto* record=info(slot);
        return record?record->presentObject:-22;
    }
    // SAI::getBotOrderedPos (627c20). The assigned strategic object and the
    // last issued waypoint are independent. A missing BotInfo returns -44.
    int orderedObject(int slot)const{
        const auto* record=info(slot);
        return record?record->assignedObject:-44;
    }
    size_t slotCount()const{return slots_.size();}
    std::vector<float*> elapsedSlots()const;
    AiPendingDeadBots& pendingDead(){return dead_;}
    const AiPendingDeadBots& pendingDead()const{return dead_;}
    // These are the original deferred queues, distinct from synchronous
    // setDead/removeBot. Exposed for their recovered owning call sites.
    std::list<int> pendingTeleport,deadNotifications;
    std::vector<AiStrategicBot*> pendingRemoval;
    void prepare(AiStrategicStrengths&,AiSpawnReservations&,
        const AiStrategicRosterProviders&,const std::function<bool()>& respawnAllowed,
        const AiSpawnEnvironment&,const AiKitRegistry&,
        const std::array<float,6>& armour,AiSpawnSelectionScratch&);
private:
    std::vector<std::unique_ptr<AiStrategicBotInfo>> slots_;
    std::vector<AiStrategicBot*> pendingAdd_;
    AiPendingDeadBots dead_;
    size_t checked(int)const;
};
}
