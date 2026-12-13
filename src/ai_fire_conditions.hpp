// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_aimer.hpp"
#include "ai_plan_conditions.hpp"
#include "ai_sight_query.hpp"
namespace bf {
struct AiConditionPlayer {
    std::function<M4()> cameraTransformation;
    std::function<float()> viewDistance;
};
struct AiFireConditionServices {
    AiAimServices aim;
    // Bot::getAIPlayer remains a separate lazy lookup from the camera/view
    // getters. Empty is the actual missing-player result, not missing setup.
    std::function<std::optional<AiConditionPlayer>()> player;
    std::function<float(uint32_t)> objectRadius;
    std::function<int()> side;
    // Actual AIObject::getPrimaryObject/getInformation(side) plus generation
    // resolution; it must retain Known observations on the observer's side.
    // Return nullptr only for genuine absent/stale Information, never an
    // unimplemented mapping. That retail-invalid branch rejects natively.
    std::function<const AiFireTargetInformation*(uint32_t,int)> primaryInformation;
    // Fixed-position LineOfFire uses the actual Environment sight owner and
    // exact own AIObject identity. Neither absence is an unobstructed ray.
    AiSightQueryWorld* sight=nullptr;
    std::function<AiSightIdentity(ObjectNode&)> objectAiIdentity;
    std::function<int()> lod;
};
// Three original constructors used by ordinary createPlanInternal mode1.
// No guessed visibility or generic sight ray replaces the Spotted lookup.
AiPlanCondition originalAiLineOfFireCondition(uint32_t target,bool constructorFlag,
    AiFireConditionServices);
// The object constructor stores this pose, but the shared original evaluate
// body never reads it: it still checks the actual Spotted record's lost byte.
AiPlanCondition originalAiLineOfFireCondition(uint32_t target,bool constructorFlag,
    int originalSoldierPose,AiFireConditionServices);
AiPlanCondition originalAiLineOfFireCondition(V3 target,bool constructorFlag,
    AiFireConditionServices);
AiPlanCondition originalAiLineOfFireCondition(V3 target,bool constructorFlag,
    int originalSoldierPose,AiFireConditionServices);
AiPlanCondition originalAiInsideFrustumCondition(uint32_t target,int transformType,
    AiFireConditionServices);
AiPlanCondition originalAiLookDeviationCondition(std::shared_ptr<AiLookAtObjectPlan>,
    float angle,bool horizontal,AiFireConditionServices);

class AiTankTurnToPlan final:public AiPlanStatement {
    std::optional<uint32_t> target_;V3 direction_{};uint64_t controls_;float tolerance_;
    AiFireConditionServices services_;
public:
    AiTankTurnToPlan(uint32_t,float tolerance,uint64_t controls,int behavior,AiFireConditionServices);
    AiTankTurnToPlan(V3,float tolerance,uint64_t controls,int behavior,AiFireConditionServices);
    unsigned id()const override{return 20;}
    uint64_t controls()const override{return controls_;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    bool executeEntry(AiPlanContext&,AiPlanFlow&);
};
bool originalAiTankTurnToEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
// BAPWrapperAiming supplies its retained result to dependent yaw/pitch conditions.
class AiMountedAimSolution final:public AiPlanStatement {
    uint32_t current_,target_;
    AiFireConditionServices services_;
    AiAimer aimer_;
public:
    V3 direction{};bool valid=false;
    AiMountedAimSolution(uint32_t current,uint32_t target,int behavior,AiFireConditionServices);
    unsigned id()const override{return 15;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    AiPlanCondition validate(bool yaw,bool pitch);
};
// Retained Aimer belongs to the condition. A single script variable does
// not bypass internal aiming.
class AiValidAimingCondition {
    uint32_t target_;AiFireConditionServices services_;AiAimer aimer_;
    std::function<bool()> validVariable_;
    std::function<V3()> directionVariable_;
    bool internal(V3&);
public:
    AiValidAimingCondition(uint32_t,AiFireConditionServices,
        std::function<bool()> validVariable={},std::function<V3()> directionVariable={});
    bool evaluate();
    const AiAimer& aimer()const{return aimer_;}
};
AiPlanCondition originalAiValidAimingCondition(uint32_t target,AiFireConditionServices,
    std::function<bool()> validVariable={},std::function<V3()> directionVariable={});
}
