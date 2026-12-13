// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_plan_combiners.hpp"
#include "binary.hpp"
namespace bf {
bool AiWaitPlan::executeDefault(AiPlanContext& context,AiPlanFlow& flow){
    demand(bool(condition_),"Original CWait requires its condition");
    flow.done=condition_(context);flow.proceed=true;return true;
}
AiIfPlan::AiIfPlan(AiPlanCondition condition,std::shared_ptr<AiPlanStatement> yes,
    std::shared_ptr<AiPlanStatement> no,int behavior,bool recheck):AiPlanStatement(behavior),
    condition_(std::move(condition)),yes_(std::move(yes)),no_(std::move(no)),reevaluate(recheck){
    demand(bool(condition_),"Original If plan requires a condition");
}
uint64_t AiIfPlan::controls()const{
    const uint64_t no=no_?no_->controls():0;
    const uint64_t yes=yes_?yes_->controls():0;return yes|no;
}
bool AiIfPlan::executeDefault(AiPlanContext& context,AiPlanFlow& flow){
    if(reevaluate||!selected_)selected_=condition_(context)?yes_:no_;
    if(!selected_){flow.proceed=flow.done=true;return true;}
    context.interpreter.execute(*selected_,context,flow);
    if(flow.done)selected_.reset();return true;
}
void AiParallelPlan::append(std::shared_ptr<AiPlanStatement> child){
    demand(bool(child),"Original Parallel plan requires a child");
    children_.push_back(std::move(child));controls_|=children_.back()->controls();
}
bool AiParallelPlan::executeDefault(AiPlanContext& context,AiPlanFlow& flow){
    flow.done=waitForAll;flow.proceed=true;uint64_t used=0;
    for(const auto& child:children_){
        const auto mask=child->controls();if(used&mask)continue;used|=mask;
        AiPlanFlow local;context.interpreter.execute(*child,context,local);
        flow.proceed=flow.proceed&&local.proceed;
        flow.done=waitForAll?(flow.done&&local.done):(flow.done||local.done);
        firstCompletion_=local.done;
    }
    return true;
}
}
