// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_bot_runtime.hpp"
#include "binary.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
AiBotRuntimeEntry* AiBotRuntime::botAt(unsigned index)const{
    demand(index<entries_.size()&&entries_[index],"Original BotManager::getBot requires an existing BotInfo slot");return entries_[index];
}
namespace {
void setInput(AiPlayerInput& input,unsigned id,float value){if(input.admits(id))input.values[id]=value;}
template<class F> void require(const F& value,const char* why){demand(bool(value),why);}
unsigned lodOf(AiBotRuntimeEntry& e){require(e.lod,"Missing original bot LOD provider");const int lod=e.lod();demand(lod>=0&&lod<3,"Unsupported original bot LOD");return unsigned(lod);}
using Queue=std::vector<AiBotRuntimeEntry*>;
uint32_t priority(const AiBotRuntimeEntry& e,bool sensing){return sensing?e.sensingPriority:e.field08;}
void push(Queue& q,AiBotRuntimeEntry* e,bool sensing){
    size_t hole=q.size();q.push_back(e);
    while(hole){const size_t parent=(hole-1)/2;if(priority(*q[parent],sensing)>=priority(*e,sensing))break;q[hole]=q[parent];hole=parent;}
    q[hole]=e;
}
AiBotRuntimeEntry* pop(Queue& q,bool sensing){
    demand(!q.empty(),"Empty original bot priority queue");auto* result=q.front();auto* value=q.back();q.pop_back();
    if(q.empty())return result;
    size_t hole=0;
    // Original insert_heap_down selects right on equal child priority, but
    // stops immediately if the saved last value ties that selected child.
    while(hole*2+1<q.size()){
        size_t child=hole*2+2;
        if(child==q.size()||priority(*q[child],sensing)<priority(*q[child-1],sensing))--child;
        if(priority(*value,sensing)>=priority(*q[child],sensing))break;
        q[hole]=q[child];hole=child;
    }
    q[hole]=value;return result;
}
}
AiBotFeedbackFlag::operator bool()const{
    demand(value_.has_value(),"Unresolved original FireCorrectionData feedback byte");return *value_;
}
void AiBotFeedbackFlag::includeTrue(){
    if(value_!=true)value_.reset();
}
void originalAiPollSoldierPose(AiBotRequestedPose& state,AiPlayerInput& input,double now,
    const std::function<std::optional<int>()>& currentPose){
    if(state.requested!=3&&!state.pending&&now<double(float(10.f+state.lastRequest))){setInput(input,28,0);return;}
    require(currentPose,"Missing original AI object soldier-pose provider");const auto current=currentPose();if(!current)return;
    if(*current<1||*current>3){state.requested=1;state.pending=false;return;}
    if(state.requested<1||state.requested>3){demand(*current==1,"Original AI unknown requested soldier pose");return;}
    if(*current==1){
        setInput(input,29,state.requested==2?1:0);setInput(input,28,state.requested==3?1:0);
    }else if(*current==2){
        // Crouched -> standing clears prone first, then crouch. Other branches
        // write crouch first, preserving the original input mutation order.
        if(state.requested==1){setInput(input,28,0);setInput(input,29,0);}
        else {setInput(input,29,state.requested==2?1:0);setInput(input,28,state.requested==3?1:0);}
    }else{
        setInput(input,29,state.requested==2?1:0);setInput(input,28,state.requested==1?1:0);
    }
    if(state.requested==*current)state.pending=false;
    else {state.lastRequest=float(now);state.pending=true;}
}
void originalAiBotResetControls(AiPlayerInput& input,uint32_t types,const std::function<bool()>& dead,bool movement,bool look,bool actions){
    if(movement){for(auto id:{0u,1u,2u})setInput(input,id,0);if(!(types&0x10))setInput(input,3,0);}
    if(look)for(auto id:{4u,5u})setInput(input,id,0);
    if(actions){
        for(auto id:{8u,23u,14u,15u,16u,17u,18u,19u})setInput(input,id,0);
        require(dead,"Missing original bot death provider");if(dead()||!(types&0x400000)){setInput(input,29,0);setInput(input,28,0);}
        setInput(input,10,0);setInput(input,24,0);
    }
}
bool originalAiExecuteBotPlan(AiBotPlanState& state,AiPlanContext& context,const AiBotPlanProviders& p){
    require(p.passedProjectile,"Missing original passed-projectile provider");
    require(p.currentEquipment,"Missing original current-equipment provider");require(p.currentObject,"Missing original current-object provider");
    require(p.pollRequestedPose,"Missing original requested-pose consumer");
    state.changedTarget=0xffffffffu;state.field23c=false;
    if(const auto passed=p.passedProjectile()){
        require(p.removePassedProjectile,"Missing original passed-projectile removal provider");
        state.projectileMemory.projectile=*passed;state.projectileMemory.field05=state.projectileMemory.field50=state.projectileMemory.field51=true;
        p.removePassedProjectile();
    }
    if(state.invalid||!state.plan){
        state.plan.reset();
        if(const auto* equipment=p.currentEquipment();equipment&&(equipment->flags&8)){
            require(p.equipmentType,"Missing original Unit equipment-type provider");require(p.refreshUnit,"Missing original IPIUnit time consumer");
            const int type=p.equipmentType(*equipment);p.refreshUnit(*equipment);
            require(p.defaultBehavior,"Missing original default-behavior registry");
            if(auto behavior=p.defaultBehavior(type)){
                require(behavior->forceInitiated,"Missing original default generator initialization");require(behavior->generatePlan,"Missing original default plan generator");
                behavior->forceInitiated();state.plan=behavior->generatePlan();
                if(state.plan){state.defaultPlan=true;state.invalid=false;}
            }
        }
    }
    if(!state.invalid){
        demand(bool(state.plan),"Original valid plan has no statement");AiPlanFlow flow;
        context.interpreter.execute(*state.plan,context,flow);state.invalid=flow.done||!flow.proceed;
        if(state.invalid){state.locked=false;const auto* object=p.currentObject();demand(object,"Missing live original current-object Information");originalAiBotResetControls(context.input,object->types,p.isDead,true,true,true);}
    }
    const auto* object=p.currentObject();demand(object,"Missing live original current-object Information");
    if(object->types&0x400000){
        require(p.terrainAltitude,"Missing original terrain altitude provider");
        if(p.terrainAltitude(object->position())>5.f)setInput(context.input,22,1);
    }else setInput(context.input,22,0);
    p.pollRequestedPose();return !state.invalid;
}
void AiBotScheduleConfig::setSystemQuotient(uint32_t decision,uint32_t path,uint32_t sensing){
    const uint32_t total=decision+path+sensing;if(total){decisionQuotient=double(decision)/double(total);pathQuotient=double(path)/double(total);}
}
void AiBotScheduleConfig::setSensingQuotient(uint32_t sense,uint32_t memory){
    const uint32_t total=sense+memory;if(total){senseQuotient=double(sense)/double(total);memoryQuotient=1.-senseQuotient;}
}
void AiBotRuntime::reserveRegisteredSlots(uint32_t count){
    demand(count<=0x3fffffffu,"Native guard: original BotInfo pointer reserve exceeds 32-bit length limit");
    entries_.reserve(count);
}
unsigned AiBotRuntime::add(AiBotRuntimeEntry& entry,bool dead){
    demand(std::find(entries_.begin(),entries_.end(),&entry)==entries_.end(),"Duplicate native bot schedule entry");
    require(entry.isDead,"Missing original bot death provider");const unsigned id=unsigned(entries_.size());entries_.push_back(&entry);(dead?dead_:active_).push_back(id);return id;
}
unsigned AiBotRuntime::addUnspawned(AiBotRuntimeEntry& entry){
    demand(std::find(entries_.begin(),entries_.end(),&entry)==entries_.end(),"Duplicate native bot schedule entry");
    require(entry.isDead,"Missing original bot death provider");
    const unsigned id=unsigned(entries_.size());dead_.push_back(id);entries_.push_back(&entry);return id;
}
AiBotRuntimeEntry* AiBotRuntime::registeredEntry(unsigned id) const{
    return id<entries_.size()?entries_[id]:nullptr;
}
void AiBotRuntime::promoteLiving(){
    std::vector<AiBotScheduleEntry*> base(entries_.begin(),entries_.end());originalAiPromoteLivingBots(dead_,active_,base);
}
void AiBotRuntime::executePlans(double budget,const AiBotRuntimeProviders& p){
    AiMainClock* timer=p.capturePlanClock?p.capturePlanClock():nullptr;
    if(p.capturePlanClock)demand(timer,"Missing captured original plan-execution timer");
    if(!timer){require(p.budgetTime,"Missing original AI CPU timer");require(p.deltaTime,"Missing original AI delta timer");}
    require(p.botSkill,"Missing original AI skill provider");
    const auto cpuTime=[&]{return timer?timer->updateTime():p.budgetTime();};
    const auto deltaTime=[&]{return timer?timer->timeIncrease():p.deltaTime();};
    const double deadline=cpuTime()+budget;planned_.clear();unplanned_.clear();sensing_.clear();lodCounts={};
    const double delta=deltaTime();const float refill=float(double(std::fma(.1f,p.botSkill(),.1f))*delta);
    const size_t count=active_.size();auto it=active_.begin();
    for(size_t n=0;n<count;++n){
        const unsigned id=*it;auto& e=*entries_.at(id);require(e.currentEquipment,"Missing original current-equipment provider");const auto* info=e.currentEquipment();
        if(e.isDead()){
            e.field04=2;require(e.reset,"Missing original BotMain reset");require(e.setCurrentEquipment,"Missing original equipment mutation");require(e.setPlayerAlive,"Missing original AIPlayer alive mutation");
            e.reset();e.setCurrentEquipment(0xffffffffu);e.setPlayerAlive(false);dead_.push_back(id);it=active_.erase(it);continue;
        }
        if(!info){++it;continue;}
        if(info->flags&0x10){require(e.rearm,"Missing original Armament rearm consumer");require(e.side,"Missing original bot side provider");const int side=e.side();e.rearm(*info,refill,side);}
        e.field18+=deltaTime();const double before=cpuTime();const bool over=deadline<=before;
        if(!over){require(e.executePlan,"Missing original plan-execution consumer");e.executePlan(0.);e.planCpu+=cpuTime()-before;++e.planCalls;}
        const unsigned lod=lodOf(e);e.field08+=config.lodTicks[lod];e.sensingPriority+=config.lodTicks[lod];++lodCounts[lod];
        require(e.hasPlan,"Missing original hasPlan provider");bool planned=e.hasPlan();if(planned){require(e.hasDefaultPlan,"Missing original hasDefaultPlan provider");planned=!e.hasDefaultPlan();}
        const double threshold=(planned?config.plannedThreshold:config.unplannedThreshold)[lod];
        if(threshold<e.field18)push(planned?planned_:unplanned_,&e,false);push(sensing_,&e,true);
        require(e.updatePlayerAction,"Missing original AIPlayer action consumer");e.updatePlayerAction(over);
        if(over)++it;else {it=active_.erase(it);active_.push_back(id);}
    }
}
void AiBotRuntime::makeDecisions(double budget,const AiBotRuntimeProviders& p){
    require(p.budgetTime,"Missing original AI CPU timer");const double deadline=p.budgetTime()+budget;
    std::vector<AiBotRuntimeEntry*> selected;std::array<uint32_t,3> count{};
    const auto extra=config.plannedInterleave>planned_.size()?config.plannedInterleave-uint32_t(planned_.size()):0u;
    const uint32_t unplannedLimit=config.unplannedInterleave+extra;
    auto select=[&](Queue& q){auto* e=pop(q,false);++count[lodOf(*e)];selected.push_back(e);};
    while(!unplanned_.empty()&&selected.size()<unplannedLimit)select(unplanned_);
    for(uint32_t i=0;!planned_.empty()&&i<config.plannedInterleave;++i)select(planned_);
    const uint32_t total=count[1]*config.lodPriority[1]+count[2]*config.lodPriority[2]+count[0]*config.lodPriority[0];
    if(selected.empty()||!total)return;const double unit=budget/double(total);
    for(auto* e:selected){
        const double share=unit*double(config.lodPriority[lodOf(*e)]);
        if(share>0){require(e->decisionMaking,"Missing original decision-making consumer");const double before=p.budgetTime();e->decisionEvaluations+=e->decisionMaking(share);e->decisionCpu+=p.budgetTime()-before;++e->decisionCalls;e->field18=0;}
        e->field08=0;if(deadline<p.budgetTime())break;
    }
}
void AiBotRuntime::sense(double budget,const AiBotRuntimeProviders& p){
    require(p.budgetTime,"Missing original AI CPU timer");const double deadline=p.budgetTime()+budget;
    std::vector<AiBotRuntimeEntry*> selected;std::array<uint32_t,3> count{};
    while(!sensing_.empty()&&selected.size()<2){auto* e=pop(sensing_,true);require(e->currentEquipment,"Missing original current-equipment provider");if(e->currentEquipment()){++count[lodOf(*e)];selected.push_back(e);}}
    // The original uses highest-LOD weight for all three categories here.
    const uint32_t total=config.lodPriority[0]*(count[0]+count[1]+count[2]);if(!total)return;
    const double unit=budget/double(total);
    for(auto* e:selected){
        (void)lodOf(*e);const double share=unit*double(config.lodPriority[0]);
        if(share>0){require(e->sense,"Missing original sensing consumer");require(e->updateMemory,"Missing original bot-memory consumer");const double before=p.budgetTime();e->sense(share*config.senseQuotient);e->updateMemory(share*config.memoryQuotient);e->sensingCpu+=p.budgetTime()-before;++e->sensingCalls;e->sensingPriority=0;}
        if(deadline<p.budgetTime())break;
    }
}
void AiBotRuntime::action(double budget,const AiBotRuntimeProviders& p){
    require(p.buildObjectMap,"Missing original AI object-map producer");require(p.updateDamages,"Missing original AI damage producer");require(p.pathfinding,"Missing original pathfinding scheduler");require(p.hearing,"Missing original hearing scheduler");
    promoteLiving();p.buildObjectMap();p.updateDamages();executePlans(.4*budget,p);
    const double rest=.6*budget;makeDecisions(rest*config.decisionQuotient,p);p.pathfinding(rest*config.pathQuotient);
    p.hearing((.1*rest)*((1.-config.pathQuotient)-config.decisionQuotient));
    sense((.9*rest)*((1.-config.pathQuotient)-config.decisionQuotient),p);
}
}
