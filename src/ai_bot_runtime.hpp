// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_plan.hpp"
#include "ai_live_information.hpp"
#include "ai_sound_dispatch.hpp"
#include "ai_main_clock.hpp"
namespace bf {
struct AiPassedProjectile {
    std::array<float,3> before{},after{},target{};
    std::optional<float> maximumHeight; // FireCorrectionData+78 is unwritten until sampled.
};
// A first plan may conditionally store true from a fresh collision slot.
// Only a consumer that distinguishes the remaining byte values needs to stop.
class AiBotFeedbackFlag {
    std::optional<bool> value_;
public:
    AiBotFeedbackFlag()=default;
    AiBotFeedbackFlag(bool value):value_(value){}
    operator bool()const;
    void includeTrue();
};
struct AiBotProjectileMemory {
    AiPassedProjectile projectile;
    AiBotFeedbackFlag field05=false,field50=false,field51;
};
struct AiBotRequestedPose {
    int requested=1; // original SoldierPose; 1 standing, 2 crouched, 3 prone
    float lastRequest=-0x1.fffffep+127f; // original constructor -FLT_MAX
    bool pending=false;
};
// Current pose is AIObjectReal::getSoldierPose(), not an animation-state guess.
void originalAiPollSoldierPose(AiBotRequestedPose&,AiPlayerInput&,double time,
    const std::function<std::optional<int>()>& currentPose);
void originalAiBotResetControls(AiPlayerInput&,uint32_t currentObjectTypes,
    const std::function<bool()>& isDead,bool movement,bool look,bool actions);
struct AiBotPlanState {
    bool invalid=true,defaultPlan=false,locked=false;
    uint32_t changedTarget=0xffffffffu;
    bool field23c=false;
    std::shared_ptr<AiPlanStatement> plan;
    AiBotProjectileMemory projectileMemory;
};
struct AiBotDefaultBehavior {
    // Actual generator's per-bot initiated bit, followed by generatePlan.
    std::function<void()> forceInitiated;
    std::function<std::shared_ptr<AiPlanStatement>()> generatePlan;
};
struct AiBotPlanProviders {
    std::function<std::optional<AiPassedProjectile>()> passedProjectile;
    std::function<void()> removePassedProjectile;
    std::function<const AiLiveInformation*()> currentEquipment,currentObject;
    std::function<int(const AiLiveInformation&)> equipmentType;
    std::function<void(const AiLiveInformation&)> refreshUnit;
    std::function<std::optional<AiBotDefaultBehavior>(int)> defaultBehavior;
    std::function<bool()> isDead;
    // BFEnvironment::getAltitude delegates to terrainBase virtual+0x48.
    std::function<float(const std::array<float,3>&)> terrainAltitude;
    std::function<void()> pollRequestedPose;
};
// BotMain::planExecution. Existing interpreter runs the actual admitted plan;
// absence of a behavior is distinct from an absent behavior provider.
bool originalAiExecuteBotPlan(AiBotPlanState&,AiPlanContext&,const AiBotPlanProviders&);

struct AiBotScheduleConfig {
    std::array<uint32_t,3> lodTicks{3,2,1},lodPriority{3,2,1};
    std::array<double,3> plannedThreshold{.5,1,3},unplannedThreshold{.3,.8,2};
    uint32_t plannedInterleave=2,unplannedInterleave=2;
    double decisionQuotient=.2,pathQuotient=.4,senseQuotient=.5,memoryQuotient=.5;
    void setSystemQuotient(uint32_t decision,uint32_t path,uint32_t sensing);
    void setSensingQuotient(uint32_t sense,uint32_t memory);
};
struct AiBotRuntimeEntry:AiBotScheduleEntry {
    uint32_t sensingPriority=0,decisionEvaluations=0,planCalls=0,decisionCalls=0,sensingCalls=0;
    // BotInfo+0x0c; addBot/addUnspawnedBot initialize this to zero.
    uint32_t pathfindingPriority=0;
    // BotInfo+0x48/+0x49/+0x4c, initialized by both registration routines.
    bool lastPathfindingSucceeded=true,pathfindingStalled=false;
    double pathfindingRunTime=0;
    // BotInfo+54 starts at zero. +58 first receives a stable attacker slot
    // when registerDamageOnBot accumulates damage for this entry.
    float pendingDamage=0;
    std::optional<uint32_t> damageSourceSlot;
    // BotMain+0x28: pending is always written; busy is optional on resume.
    std::function<bool(const double&,bool& pending,bool* busy)> updatePathfinding;
    double planCpu=0,decisionCpu=0,sensingCpu=0;
    std::function<const AiLiveInformation*()> currentEquipment;
    std::function<void()> reset;
    std::function<void(uint32_t)> setCurrentEquipment;
    std::function<void(bool)> setPlayerAlive;
    std::function<int()> lod,side;
    std::function<void(const AiLiveInformation&,float,int)> rearm;
    std::function<void(double)> executePlan;
    std::function<bool()> hasPlan,hasDefaultPlan;
    std::function<void(bool)> updatePlayerAction;
    std::function<unsigned(double)> decisionMaking;
    std::function<void(double)> sense,updateMemory;
};
struct AiBotRuntimeProviders {
    std::function<double()> deltaTime,budgetTime;
    std::function<float()> botSkill;
    std::function<void()> buildObjectMap,updateDamages;
    // Required original remaining phases. No default success/no-op services.
    std::function<void(double)> pathfinding,hearing;
    // actionExecutePlan captures IAITimer once. Decision/sensing query the
    // published timer at their individual call sites through budgetTime.
    std::function<AiMainClock*()> capturePlanClock;
};
// Native storage keeps the original stable slot indices and linked-list order.
// Entries/callback captures outlive the manager. Registration/population and
// behavior factories remain separate from the recovered scheduling algorithm.
class AiBotRuntime {
    std::vector<AiBotRuntimeEntry*> entries_;
    std::list<unsigned> active_,dead_,inactive_; // BotManager+3c/+48/+54, separate lists.
    std::vector<AiBotRuntimeEntry*> planned_,unplanned_,sensing_;
public:
    AiBotScheduleConfig config;
    AiSoundDispatchState hearing; // BotManager+f8 cursor across frame actions.
    std::array<unsigned,3> lodCounts{};
    // BotManager constructor reserves the registered BotInfo pointer vector
    // before constructing its separate, unassigned BotMain pool. No entries
    // become registered, active or dead through this capacity operation.
    void reserveRegisteredSlots(uint32_t);
    unsigned add(AiBotRuntimeEntry&,bool dead);
    //7162e4..7163bc: append dead ID first, then the real BotInfo vector.
    unsigned addUnspawned(AiBotRuntimeEntry&);
    // BotManager::getBotFromId bounds/null semantics; no liveness filter.
    AiBotRuntimeEntry* registeredEntry(unsigned) const;
    // BotManager::getBotCount and getBot. Unlike getBotFromId, getBot assumes
    // an existing BotInfo slot. This native boundary guards the retail deref.
    unsigned registeredCount()const{return unsigned(entries_.size());}
    AiBotRuntimeEntry* botAt(unsigned)const;
    const std::list<unsigned>& active()const{return active_;}
    const std::list<unsigned>& dead()const{return dead_;}
    // Constructor-owned registered-inactive list. No synthetic population or
    // recycling API: original deactivation/rebinding is still unrecovered.
    const std::list<unsigned>& inactive()const{return inactive_;}
    const std::vector<AiBotRuntimeEntry*>& plannedQueue()const{return planned_;}
    const std::vector<AiBotRuntimeEntry*>& unplannedQueue()const{return unplanned_;}
    const std::vector<AiBotRuntimeEntry*>& sensingQueue()const{return sensing_;}
    void promoteLiving();
    void executePlans(double cpuBudget,const AiBotRuntimeProviders&);
    void makeDecisions(double cpuBudget,const AiBotRuntimeProviders&);
    void sense(double cpuBudget,const AiBotRuntimeProviders&);
    void action(double cpuBudget,const AiBotRuntimeProviders&);
};
}
