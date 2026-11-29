// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_aimer.hpp"
#include "ai_bot_runtime.hpp"
#include "ai_goto_waypoint.hpp"
#include "ai_plan_conditions.hpp"
namespace bf {
class AiVehicleControl;
// AIPlayer camera is read independently of Control's camera-relative transform,
// matching EntryMouseTurretLookAt. Null is a genuinely absent AIPlayer camera.
struct AiLookDirectionServices {
    AiLiveInformationWorld* information=nullptr;
    AiSoldierControl* control=nullptr;
    std::function<uint32_t()> currentHandle;
    std::function<std::optional<M4>()> playerCamera;
    AiVehicleControl* vehicleControl=nullptr;
};
class AiDirectionalLookPlan:public AiPlanStatement {
    AiLookDirectionServices services_;uint64_t controls_;
protected:
    AiDirectionalLookPlan(AiLookDirectionServices,float,AiPlanCondition,uint64_t,int);
    virtual std::optional<V3> lookDirection()const=0;
public:
    const float tolerance;AiPlanCondition stop;
    float yawError=0;V3 previousCameraForward{};
    unsigned id()const override{return 19;}
    uint64_t controls()const override{return controls_;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    bool executeEntry(AiPlanContext&,AiPlanFlow&);
    const AiLookDirectionServices& services()const{return services_;}
};
class AiLookInDirectionPlan final:public AiDirectionalLookPlan {
    std::optional<V3> lookDirection()const override{return direction;}
public:
    AiLookInDirectionPlan(AiLookDirectionServices,V3,float tolerance,
        AiPlanCondition stop,uint64_t controls,int behavior);
    const V3 direction;
};
// BBPGotoWaypointBoat's independent LookAhead, using BAPConFalse and five degrees.
std::shared_ptr<AiDirectionalLookPlan> originalAiBoatLookAhead(AiLookDirectionServices,uint64_t controls,int behavior);
// Own generation is checked before direction/camera. Horizontal tests normalize
// both horizontal vectors; the full-direction branch normalizes only direction.
AiPlanCondition originalAiLookDirectionDeviation(std::shared_ptr<AiLookInDirectionPlan>,
    float angle,bool horizontal);
class AiSensePlan final:public AiPlanStatement {
    AiPlanCondition when_,stop_;float& inverseAttention_;
public:
    AiSensePlan(AiPlanCondition when,AiPlanCondition stop,float& actualInverseAttention,int behavior);
    unsigned id()const override{return 18;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    bool executeEntry(AiPlanContext&,AiPlanFlow&);
};
// One original BBPScoutInfantery generator entry. Direction is produced by
// BBScout urgency; this component does not choose or synthesize that direction.
struct AiInfantryScoutGeneratorState {bool initiated=false;V3 direction{};};
void originalAiInfantryScoutInitialize(AiInfantryScoutGeneratorState&,V3);
class AiScoutInfoPlan final:public AiPlanStatement {
public:
    AiScoutInfoPlan(V3,std::shared_ptr<AiPlanStatement>,int behavior);
    const V3 direction;
    const std::shared_ptr<AiPlanStatement> child;
    unsigned id()const override{return 14;}
    unsigned infoType()const override{return 5;}
    uint64_t controls()const override{return child->controls();}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
};
struct AiInfantryScoutPlanServices {
    AiLookDirectionServices look;
    std::function<void()> clearContext,clearDebugger;
    AiWaypointPoseServices pose;
    std::function<float()> sharedUniform;
    std::function<bool()> turnableMount={};
    std::function<void()> resetScoutControls={}; // BBPScout direct reset, before checking for plan reuse.
    AiServerVehiclePositions* station=nullptr;
};
// Actual BotMain +23c and +38 are passed by reference and remain shared with
// plan reset, sensing and future urgency. No duplicate attention/scout state.
std::shared_ptr<AiPlanStatement> originalAiInfantryScoutPlan(
    AiInfantryScoutGeneratorState&,int behavior,AiBotPlanState&,float& inverseAttention,
    const AiInfantryScoutPlanServices&);
// Dispatch the common original Look ID for both existing LookAtObject and
// LookInDir statements. Registration stays with authored interpreter setup.
bool originalAiInfantryLookEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
bool originalAiSensePlanEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
}
