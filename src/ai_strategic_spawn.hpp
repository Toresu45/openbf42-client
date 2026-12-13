// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_spawn_selection.hpp"
#include <list>
namespace bf {
// SAI+194,+1ac,+1c4,+1dc. Constructor clears all four float arrays.
// These are Information/IPCUnit estimates, not Unit's integer template arrays.
struct AiStrategicStrengths {
    std::array<float,6> enemyBattle{},enemyCategories{},ownBattle{},ownCategories{};
};
struct AiStrategicInformation {
    bool unitType=false;
    std::function<int()> side;
    std::function<bool()> occupied;
    std::function<float()> security;
    std::function<const std::array<float,6>&()> battleStrengths;
    std::function<int()> physicalStrengthType;
    std::function<int()> firstSecondaryIterator;
    // Original primary object's virtual+78 advances the same cursor, then
    // resolves that secondary object's side-specific generation handle.
    std::function<const AiStrategicInformation*(int&,int)> nextSecondary;
};
// Caller supplies the original side's primary Information grid collection,
// already filtered by UnitPredicate; preserves that collection's order.
void originalAiUpdateStrategicStrengths(AiStrategicStrengths&,int side,
    const std::vector<const AiStrategicInformation*>& primaryUnitInformation);
class AiInformationGrid;
class AiInformationHandles;
void originalAiUpdateGridStrengths(AiStrategicStrengths&, int side, AiInformationGrid&,
    const std::function<uint32_t(void*)>& informationTypes, const AiInformationHandles*,
    const std::function<const AiStrategicInformation*(void*)>& information);
struct AiStrategicAliveBot {
    std::function<bool()> isDead;
    std::function<const AiStrategicInformation*()> currentEquipment;
};
// prepareUpdate's own-strength phase: clear, then COPY each admitted bot's
// battle estimate (last wins), increment its category. Enemy arrays untouched.
void originalAiPrepareOwnStrengths(AiStrategicStrengths&,
    const std::vector<const AiStrategicAliveBot*>& stableBotInfoSlots);
class AiSpawnReservations {
    std::map<int,int> values_;
public:
    void add(int group);
    int get(int group)const;
    void clearCounts(); // retained map entries become zero; not erased
    size_t pointCount()const{return values_.size();}
};
using AiPendingDeadBots=std::list<std::pair<int,int>>;
// Exact insertion-ordered dead-list phase of prepareUpdate, AFTER new/teleport/dead queues,
// reservation clear and own-strength preparation, BEFORE pending removals.
// Each pair is BotMain stable index and old strategic-object ID. Duplicates
// are retained; this original container is a list, not a map.
void originalAiSelectPendingDeadBotSpawns(AiPendingDeadBots& dead,
    const std::function<std::optional<AiBotSpawnSelection>(int)>& botByIndex,
    const std::function<bool()>& respawnAllowed,const AiSpawnEnvironment&,
    const AiKitRegistry&,const AiStrategicStrengths&,const std::array<float,6>& armour,
    AiSpawnSelectionScratch& sharedScratch);
}
