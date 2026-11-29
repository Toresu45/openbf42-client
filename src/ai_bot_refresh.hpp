// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_decisions.hpp"
#include "ai_interpreter_setup.hpp"
#include "ai_soldier_unit_runtime.hpp"
namespace bf {
// Concrete per-bot behavior instances, indexed by the original equipment and
// behavior IDs. Every authored declaration requires factory admission before
// that equipment may be refreshed. Missing native factories are not null
// original settings entries and are not replaced with Idle/zero urgency.
class AiBotBehaviorSet {
    const AiBehaviorRegistry& registry_;
    std::map<int,std::map<int,std::shared_ptr<AiDecisionBehavior>>> entries_;
public:
    explicit AiBotBehaviorSet(const AiBehaviorRegistry& registry):registry_(registry){}
    void admit(int equipment,std::shared_ptr<AiDecisionBehavior>);
    void requireComplete(int equipment)const;
    std::shared_ptr<AiDecisionBehavior> find(int equipment,int behavior)const;
    int count()const{return registry_.behaviorCount();}
};
// BotMain::updateBot0x703a5c with the actual retained decision state, selector,
// memory, interpreter and WaypointList owner. The Unit resolver must return the
// existing component for that Information generation, never a template-only
// replacement. Equipment may belong to a soldier or a vehicle position.
class AiBotRefresh {
    AiLiveInformationWorld& information_;AiBotDecisions& decisions_;
    AiInterpreterSetup& settings_;AiBotBehaviorSet& behaviors_;
    AiPlanInterpreter*& interpreter_;AiBotWaypoints& waypoints_;
    std::function<const AiUnitProperty&(const AiLiveInformation&)> unitProperty_;
    const AiLiveInformation* resolve()const;
public:
    AiBotRefresh(AiLiveInformationWorld&,AiBotDecisions&,AiInterpreterSetup&,
        AiBotBehaviorSet&,AiPlanInterpreter*&,AiBotWaypoints&,
        std::function<AiSoldierUnit&(const AiLiveInformation&)> actualUnit);
    AiBotRefresh(AiLiveInformationWorld&,AiBotDecisions&,AiInterpreterSetup&,
        AiBotBehaviorSet&,AiPlanInterpreter*&,AiBotWaypoints&,
        std::function<const AiUnitProperty&(const AiLiveInformation&)> actualUnitProperty);
    bool update();
};
}
