// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_infantry_fire_plan.hpp"
#include "ai_fire_conditions.hpp"
#include "ai_move_to_object.hpp"
namespace bf {
// BAPIWFire, carrying the original information fields. infoType0 is Fire;
// statement ID14 and execute/controls are inherited from BAPInfoWrapper.
class AiInfantryFireInfoPlan final:public AiPlanStatement {
public:
    AiInfantryFireInfoPlan(uint32_t,std::optional<bool>,bool,int,std::shared_ptr<AiPlanStatement>,int);
    const uint32_t target;
    // Generator +0x14 is copied to wrapper +0x24 but the primary-fire
    // interpreter does not consume it. Preserve unknown construction state.
    const std::optional<bool> flag24;
    const bool flag25;
    const int weaponType;
    int field20=-1,field28=-1;
    const std::shared_ptr<AiPlanStatement> child;
    unsigned id()const override{return 14;}
    unsigned infoType()const override{return 0;}
    uint64_t controls()const override{return child->controls();}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
};
struct AiInfantryFireInternalServices {
    AiInfantryFirePlanServices final;
    std::function<void()> clearDebugger,clearContext;
    std::function<double()> time;
    std::function<void(float)> setHadPrecisionTime;
    std::function<int()> side;
    AiSoldierMobile* mobile=nullptr;
    const AiPathfindingSetup* navigation=nullptr;
    AiFireConditionServices conditions;
    std::function<std::shared_ptr<AiMoveToFindingPlan>(AiMoveToFindingArguments)> createMoveToPoint;
    std::function<std::shared_ptr<AiMoveToObjectFindingPlan>(AiMoveToObjectFindingArguments)> createMoveToObject;
};
// createPlanInternal0x699028 ordinary Mobile mode1, selected firing-point
// approaches (including thrown weapons) and no-movement branches.
// Movement requires the actual navigation, conditions and MoveToObjectFinding
// services. Mounted disjoint controls also require both navigation and turret
// aim providers. Cover-assisted firing remains unfinished. The final bool
// is the original createPlanInternal argument, separate from generator byte14.
std::shared_ptr<AiInfantryFireInfoPlan> originalAiInfantryCreatePlanInternal(
    AiInfantryFiringState&,std::optional<bool> generatorFlag14,int behavior,
    std::shared_ptr<AiPlanStatement>& current,const AiInfantryFireInternalServices&,
    bool originalLineOfFireFlag=false);
float originalAiInfantryAwayRange(const AiWeaponTemplate&);
}
