// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_plan_conditions.hpp"
namespace bf {
class AiWaitPlan final:public AiPlanStatement {
    AiPlanCondition condition_;
public:
    AiWaitPlan(AiPlanCondition condition,int behavior):AiPlanStatement(behavior),condition_(std::move(condition)){}
    unsigned id()const override{return 4;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
};
class AiIfPlan final:public AiPlanStatement {
    AiPlanCondition condition_;
    std::shared_ptr<AiPlanStatement> yes_,no_,selected_;
public:
    AiIfPlan(AiPlanCondition,std::shared_ptr<AiPlanStatement> yes,
        std::shared_ptr<AiPlanStatement> no,int behavior,bool reevaluate);
    unsigned id()const override{return 3;}
    uint64_t controls()const override;
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    bool reevaluate;
};
class AiParallelPlan final:public AiPlanStatement {
    std::vector<std::shared_ptr<AiPlanStatement>> children_;
    uint64_t controls_=0;
    // Retail stores each executed child's completion into the first bool-list
    // node (r31 never advances). It does not skip completed children next tick.
    bool firstCompletion_=false;
public:
    explicit AiParallelPlan(int behavior,bool waitForAll=true):AiPlanStatement(behavior),waitForAll(waitForAll){}
    unsigned id()const override{return 0;}
    uint64_t controls()const override{return controls_;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    void append(std::shared_ptr<AiPlanStatement>);
    bool waitForAll;
    bool firstCompletion()const{return firstCompletion_;}
};
}
