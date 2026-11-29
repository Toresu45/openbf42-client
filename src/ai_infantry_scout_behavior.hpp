// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_infantry_scout.hpp"
#include "ai_bot_decisions.hpp"
#include "ai_infantry_fire_target.hpp"
#include "ai_fire_memory.hpp"
#include "ai_hearing_memory.hpp"
#include "ai_sense_directions.hpp"
namespace bf {
// InformationDummy is a separate original subclass, never a Real/Known alias.
// Its constructor copies unwritten Scout stack position; native storage keeps
// that position unknown until BBScout's real danger-position write.
struct AiScoutDummyInformation {
    const uint32_t types=0,flags=0x40;const int side=0;
    std::optional<V3> position;
};
// One original BBScout owns every bot slot's dummy, before bot spawning. The
// shared Information manager must outlive this owner. This does not claim the
// global console/factory construction order has been admitted by the viewer.
class AiScoutDummyWorld {
    AiLiveInformationWorld& world_;
    struct Entry {uint32_t handle;std::unique_ptr<AiScoutDummyInformation> info;};
    std::vector<Entry> slots_;
public:
    AiScoutDummyWorld(AiLiveInformationWorld&,const std::function<int()>& maximumBots);
    ~AiScoutDummyWorld();
    AiScoutDummyWorld(const AiScoutDummyWorld&)=delete;
    AiScoutDummyWorld& operator=(const AiScoutDummyWorld&)=delete;
    size_t size()const{return slots_.size();}
    uint32_t handle(unsigned)const;
    const AiScoutDummyInformation& information(unsigned)const;
    void setPosition(unsigned,V3);
};
struct AiInfantryScoutBehaviorState {
    bool changed=true;float urgency=0;
    float lastTime=0,duration=0,attention=100;
    int lastSector=-1;
    AiInfantryScoutGeneratorState generator;
};
struct AiInfantryScoutBehaviorServices {
    // Reuse the same actual Real/Known generation/component adapters as Fire.
    std::function<const AiFireTargetInformation*()> current;
    std::function<const AiFireTargetInformation*(uint32_t)> resolve;
    // Null is actual absent Mobile. Otherwise its admitted authored property.
    std::function<const AiMobileProperty*()> currentMobileProperty;
    AiSoldierArmament* armament=nullptr;
    AiSoldierControl* control=nullptr;
    const AiBotHearingMemory* hearing=nullptr;
    const AiIncomingFireMemory* incomingFire=nullptr;
    std::function<const std::vector<const AiSpottedObject*>&()> enemies;
    AiSenseDirectionsState* sensing=nullptr;
    AiBotPlanState* bot=nullptr;
    float* inverseAttention=nullptr;
    AiScoutDummyWorld* dummy=nullptr;unsigned botSlot=0;
    std::function<double()> time;
    std::function<float()> sharedUniform;
    std::function<float(unsigned)> radioValue;
    AiVehicleControl* vehicleControl=nullptr;
    std::function<bool()> vehicleAntiAircraft={};
};
// Independent helpers use the original loader vectors, FMA grouping and enum
// mapping. The random direction helper consumes one shared Rand uniform.
std::array<unsigned,2> originalAiScoutSectors(V3 origin,V3 target);
V3 originalAiScoutRandomDirection(unsigned sector,float sensingAge,const M4& own,
    const std::function<float()>& sharedUniform);
float originalAiInfantryScoutUrgency(AiInfantryScoutBehaviorState&,bool reevaluate,float weight,
    const AiInfantryScoutBehaviorServices&);
std::shared_ptr<AiDecisionBehavior> originalAiInfantryScoutBehavior(const AiBehaviorDeclaration&,
    AiInfantryScoutBehaviorServices,AiInfantryScoutPlanServices,
    AiInfantryScoutBehaviorState initialState={});
// Uses the common BBScout urgency and the fixed-mount branch of BBPScout.
std::shared_ptr<AiDecisionBehavior> originalAiVehicleScoutBehavior(const AiBehaviorDeclaration&,
    AiInfantryScoutBehaviorServices,AiInfantryScoutPlanServices,AiInfantryScoutBehaviorState initialState={});
// The same memories written by BotMain::sense/updateMemory and event_projectile.
// The declaration owns dummy; botSlot identifies this bot throughout its life.
struct AiInfantryScoutMemory {
    AiBotPlanState& plan;
    float& inverseAttention;
    AiSenseDirectionsState& directions;
    const AiBotHearingMemory& hearing;
    const AiIncomingFireMemory& incoming;
};
std::shared_ptr<AiDecisionBehavior> originalAiInfantryScoutDecision(
    const AiBehaviorDeclaration&,AiScoutDummyWorld&,unsigned botSlot,AiInfantryScoutMemory,
    const AiFireTargetServices& perception,const AiSoldierMobile&,AiInfantryScoutPlanServices);

}
