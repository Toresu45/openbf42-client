// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_infantry_decision.hpp"
namespace bf {
namespace {
class InfantryFire final:public AiDecisionBehavior {
    AiInfantryFireDecisionServices services_;
    AiFireTargetState target_;
    AiInfantryFireGeneratorState generator_;
    AiInfantryFireSelectionHistory history_;
    bool initiated()const override{return generator_.initiated;}
    std::shared_ptr<AiPlanStatement> createPlan(AiBotPlanState& current)override{
        demand(bool(services_.bindTarget)&&services_.selection&&services_.internal,
            "Infantry Fire requires the current soldier and observed-target plan services");
        if(!services_.bindTarget(generator_.requestedTarget)){
            // 695acc..695b10: missing Information, Physical or Spotted clears
            // the generator's initiated byte and returns the current plan.
            resetGenerator();return current.plan;
        }
        auto selection=*services_.selection;
        selection.currentPlanBehavior=[&]()->std::optional<int>{
            if(current.plan)return current.plan->behaviorId;
            return {};
        };
        demand(bool(selection.targetLod),"Fire requires the actual target BotManager lookup");
        const auto lod=selection.targetLod();
        selection.targetLod=[lod]{return lod;};
        const auto action=originalAiSelectInfantryPrimaryFireState(generator_,history_,definition.id,selection);
        if(action==AiFireSelectionAction::KeepCurrent)return current.plan;
        if(action==AiFireSelectionAction::ClearCurrent)return {};
        return originalAiInfantryCreatePlanInternal(generator_.firing,std::nullopt,definition.id,current.plan,
            *services_.internal,lod&&*lod>0);
    }
public:
    const char* missingPlanProvider()const override{
        return initiated()&&services_.unavailableTargetPlan?
            services_.unavailableTargetPlan(generator_.requestedTarget,generator_.requestedWeapon):nullptr;
    }
    InfantryFire(const AiBehaviorDeclaration& declaration,AiInfantryFireDecisionServices services)
        :AiDecisionBehavior(declaration),services_(std::move(services)){
        auto& u=services_.urgency;
        u.generatorInitiated=[this]{return initiated();};
        u.resetGenerator=[this]{resetGenerator();};
        u.initializeGenerator=[this](uint32_t target,int slot){originalAiInfantryFireInitialize(generator_,target,slot);};
    }
    void resetGenerator()override{generator_.initiated=false;}
    void forceInitiated()override{generator_.initiated=true;}
    void reset()override{
        resetGenerator();urgency=target_.urgency=0;activeUrgency=1e-4f;changed=target_.changed=true;
        target_.target=UINT32_MAX;
    }
    void calculate(bool reevaluate,float weight)override{
        urgency=originalAiInfantryFireTargetUrgency(target_,definition.id,reevaluate,weight,services_.urgency);
        changed=target_.changed;
    }
};
}
std::shared_ptr<AiDecisionBehavior> originalAiInfantryFireBehavior(const AiBehaviorDeclaration& d,AiInfantryFireDecisionServices s){
    demand(d.urgencyGenerator=="BBFireInfantery"&&d.planGenerator=="BBPFireInfantery","Unsupported infantry Fire declaration");
    return std::make_shared<InfantryFire>(d,std::move(s));
}
}
