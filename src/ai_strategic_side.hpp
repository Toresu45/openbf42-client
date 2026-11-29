// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_enemy_statistics.hpp"
#include "ai_radio_runtime.hpp"
#include "ai_strategic_roster.hpp"
#include "ai_strategic_schedule.hpp"
#include "ai_strategy.hpp"

namespace bf {
class AiStrategicSideMap;
struct AiStrategicMapUpdateSources;
struct AiStrategicAreaRuntime;
struct AiStrategicAreaUpdateSources;
struct AiStrategicStrategySources;
struct AiStrategicStateSources {
    // Resolve the original published environment each time. Control points
    // include every ObjectManager entry with that team, even a fixed point.
    std::function<int(int)> tickets,numberOfControlPoints;
    std::function<const AiMainClock*()> publishedTimer;
    // Complete ordered manager inventory. A non-area object must reject at
    // its original position instead of being omitted from this projection.
    std::function<const std::vector<AiStrategicAreaRuntime*>*()> strategicAreas;
};
struct AiStrategicSideServices {
    std::function<const AiBehaviorRegistry*()> behaviorManager;
    std::function<int()> behaviorCount;
    std::function<int()> maximumBots;
    std::function<bool()> hasActiveRenderer;
};

struct AiStrategicAllocation {
    int32_t attackStrength=0,defenceStrength=0,unallocatedStrength=0;
    bool releaseDefenders=false,releaseAttackers=false,changed=true; // +244..246
};

// SAI::C1 at 0x62182c. This owner covers the renderer-disabled branch.
// The renderer-active branch first needs the original debug texture/overlay
// backend. The factory caller must publish a side only after construction.
class AiStrategicSide {
    AiStrategicAllocation allocation_;
    int side_;
    uint32_t friendlyMask_,enemyMask_;
    AiStrategicSchedule schedule_;
    std::set<int> assignedOrAvailable_; // SAI+e4
    std::set<int> activeUnits_; // SAI+48, used by setBotIsAlive
    std::array<AiEnemyStatistics,2> statistics_;
    std::list<int> attacks_,defences_; // +22c and +220
    AiSpawnReservations reservations_;
    AiStrategyChoice strategies_;
    std::unique_ptr<AiStrategicSideMap> map_;
    bool mapUpdated_=false;
    bool beginObjectPass_=true,objectStatusChanged_=false;
    AiStrategicAreaRuntime* const* objectPassStorage_=nullptr;
    size_t objectCursor_=0;
    bool objectUpdateInterrupted_=false; // host guard against replaying partial mutations
    std::array<int,4> behaviorIds_;
    std::array<AiBotOrder,4> orders_;
    AiStrategicStrengths strengths_;
    std::optional<AiStrategicRoster> roster_;
public:
    AiStrategicSide(int side,int requestedWidth,int requestedHeight,
        std::array<float,2> minimum,std::array<float,2> maximum,const AiStrategicSideServices&);
    ~AiStrategicSide();
    AiStrategicSide(const AiStrategicSide&)=delete;
    AiStrategicSide& operator=(const AiStrategicSide&)=delete;
    int side()const{return side_;}
    uint32_t friendlyMask()const{return friendlyMask_;}
    uint32_t enemyMask()const{return enemyMask_;}
    AiStrategicSideMap& map(){return *map_;}
    const AiStrategicSideMap& map()const{return *map_;}
    void chooseStrategy(const AiStrategicStrategySources&);
    void modifyTemperatures(const AiStrategicAreaUpdateSources&);
    bool updateOneStrategicObject(const AiStrategicAreaUpdateSources&);
    size_t objectCursor()const{return objectCursor_;}
    bool beginsObjectPass()const{return beginObjectPass_;}
    bool updateMap(float scaledBudget,const AiStrategicMapUpdateSources&);
    bool mapUpdated()const{return mapUpdated_;}
    AiStrategicAllocation& allocation(){return allocation_;}
    AiStrategicSchedule& schedule(){return schedule_;}
    const AiStrategicSchedule& schedule()const{return schedule_;}
    AiStrategicRoster& roster(){return *roster_;}
    const AiStrategicRoster& roster()const{return *roster_;}
    void updateStates(AiStrategyValues& friendly,AiStrategyValues& enemy,
        const AiStrategicStateSources&)const;
    auto& attacks(){return attacks_;}
    auto& defences(){return defences_;}
    std::set<int>& assignedOrAvailable(){return assignedOrAvailable_;}
    std::set<int>& activeUnits(){return activeUnits_;}
    AiStrategicStrengths& strengths(){return strengths_;}
    AiSpawnReservations& reservations(){return reservations_;}
    AiStrategyChoice& strategies(){return strategies_;}
    const auto& statistics()const{return statistics_;}
    const auto& behaviorIds()const{return behaviorIds_;}
    const auto& orders()const{return orders_;}
};
}
