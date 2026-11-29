// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_bot_decisions.hpp"
#include "ai_plane_control.hpp"
#include "binary.hpp"
#include "ai_infantry_fire.hpp"
#include <cmath>
#include <cctype>
namespace bf {namespace {
template<class F,class... A> auto call(const F& f,A&&... a)->decltype(f(std::forward<A>(a)...)){
    demand(bool(f),"Original decision consumer requires its actual provider");return f(std::forward<A>(a)...);
}
std::string lower(std::string s){for(char& c:s)c=char(std::tolower(static_cast<unsigned char>(c)));return s;}
int number(const std::string& s){size_t n=0;long v=std::stol(s,&n);demand(n==s.size()&&v>=INT32_MIN&&v<=INT32_MAX,"Invalid behavior integer");return int(v);}
float scalar(const std::string& s){size_t n=0;float v=std::stof(s,&n);demand(n==s.size()&&std::isfinite(v),"Invalid finite behavior scalar");return v;}
class Idle final:public AiDecisionBehavior {
    bool initiated_=false;AiIdleBehaviorServices services_;
    bool initiated()const override{return initiated_;}
    std::shared_ptr<AiPlanStatement> createPlan(AiBotPlanState& p)override{
        return originalAiInfantryIdlePlan(initiated_,definition.id,!p.invalid,p.plan,services_.clearContext,services_.clearDebugger);
    }
public:
    Idle(AiBehaviorDeclaration d,AiIdleBehaviorServices s):AiDecisionBehavior(std::move(d)),services_(std::move(s)){urgency=1;changed=false;}
    void calculate(bool,float weight)override{initiated_=true;urgency=weight;}
    void reset()override{urgency=1;} // BBIdle overrides the base reset.
    void resetGenerator()override{initiated_=false;}
    void forceInitiated()override{initiated_=true;}
};
class Goto final:public AiDecisionBehavior {
    AiGotoWaypointState state_;std::shared_ptr<AiMoveToWaypoints> fixedWaypoints_;
    AiBotWaypoints* ownedWaypoints_=nullptr;
    AiWaypointList& waypoints()const{return ownedWaypoints_?ownedWaypoints_->require():*fixedWaypoints_;}
    AiGotoWaypointUrgencyServices urgencyServices_;AiGotoWaypointPlanServices planServices_;
    bool initiated()const override{return state_.initiated;}
    std::shared_ptr<AiPlanStatement> createPlan(AiBotPlanState& p)override{
        if(definition.planGenerator=="BBPGotoWaypoint3d")return originalAiGotoAltitudeWaypointPlan(state_,waypoints(),definition.id,p,planServices_);
        if(definition.planGenerator=="BBPGotoWaypoint2d")
            return originalAiGotoWaypoint2dPlan(state_,waypoints(),definition.id,p,planServices_);
        if(definition.planGenerator=="BBPGotoWaypointBoat")
            return originalAiGotoWaypointBoatPlan(state_,waypoints(),definition.id,p,planServices_);
        auto* move=dynamic_cast<AiMoveToWaypoints*>(&waypoints());
        demand(move,"Original Goto plan requires the recovered WPMoveTo branch");
        return originalAiGotoWaypointSoldierPlan(state_,*move,definition.id,!p.invalid,p.plan,planServices_);
    }
public:
    Goto(AiBehaviorDeclaration d,std::shared_ptr<AiMoveToWaypoints> w,AiGotoWaypointUrgencyServices u,AiGotoWaypointPlanServices p):
        AiDecisionBehavior(std::move(d)),fixedWaypoints_(std::move(w)),urgencyServices_(std::move(u)),planServices_(std::move(p)){
        demand(bool(fixedWaypoints_),"Original Goto behavior requires actual owned waypoints");
    }
    Goto(AiBehaviorDeclaration d,AiBotWaypoints& w,AiGotoWaypointUrgencyServices u,AiGotoWaypointPlanServices p):
        AiDecisionBehavior(std::move(d)),ownedWaypoints_(&w),urgencyServices_(std::move(u)),planServices_(std::move(p)){}
    const char* missingPlanProvider()const override{
        if(definition.planGenerator=="BBPGotoWaypoint3d"&&state_.initiated){
            const auto id=waypoints().id();if(id==5||id==7)return "Aircraft ordered a directed object or position waypoint";
        }
        return nullptr;
    }
    void calculate(bool full,float weight)override{urgency=originalAiGotoWaypointUrgency(state_,waypoints(),definition.id,full,weight,urgencyServices_);changed=state_.changed;}
    void resetGenerator()override{state_.initiated=false;}
    void reset()override{resetGenerator();state_.urgency=urgency=0;activeUrgency=1e-4f;state_.changed=changed=true;}
    void forceInitiated()override{state_.initiated=true;}
};
}
float AiUrgencyCurve::calculate(float t)const{
    if(kind==Constant)return values[0];
    float result=kind==Linear?std::fma(values[0],t,values[1]):float(values[3]+float(values[0]/std::fma(values[2],t,values[1])));
    return result<0?0:result;
}
AiBehaviorRegistry::AiBehaviorRegistry(std::function<int(const std::string&)> vehicle,
        std::function<void(int,const AiBehaviorDeclaration&)> constructed)
    :vehicle_(std::move(vehicle)),constructed_(std::move(constructed)){}
int AiBehaviorRegistry::behavior(const std::string& name)const{auto i=names_.find(name);return i==names_.end()?-1:i->second;}
const std::map<int,AiBehaviorDeclaration>& AiBehaviorRegistry::vehicle(int id)const{static const std::map<int,AiBehaviorDeclaration> empty;auto i=vehicles_.find(id);return i==vehicles_.end()?empty:i->second;}
int AiBehaviorRegistry::defaultBehavior(int id)const{auto i=defaults_.find(id);return i==defaults_.end()?-1:i->second;}
std::shared_ptr<const std::vector<float>> AiBehaviorRegistry::modifiers(const std::string& name)const{auto i=modifiers_.find(name);return i==modifiers_.end()?nullptr:i->second;}
std::shared_ptr<const std::vector<float>> AiBehaviorRegistry::personality(int side)const{auto i=personalities_.find(side);return i==personalities_.end()?nullptr:i->second;}
AiStartupCommandResult AiBehaviorRegistry::dispatch(const AiStartupCommand& c){
    const auto n=lower(c.name);const auto& a=c.args;const auto ok=[](){return AiStartupCommandResult{AiStartupCommandStatus::Applied,{}};};
    try{
        if(n=="aisettings.setnbehaviours"){demand(a.size()==1,"setNBehaviours arguments");const int v=number(a[0]);demand(v>=0&&v<=256,"Native behavior byte/array allocation guard");count_=v;botBehaviorCount_=uint8_t(v);return ok();}
        if(n=="aisettings.setbehaviour"){
            demand(a.size()==2,"setBehaviour arguments");const int id=number(a[0]);if(count_!=-1&&id<=count_){demand(id>=0&&id<count_,"Native guard for retail behavior-count off-by-one write");reverseNames_.resize(size_t(id)+1);reverseNames_[id]=a[1];names_[a[1]]=id;}return ok();
        }
        if(n=="aisettings.createbehaviourmodifiers"){
            demand(a.size()==1,"createBehaviourModifiers arguments");if(count_!=-1&&modifiers_.find(a[0])==modifiers_.end()){active_=std::make_shared<std::vector<float>>(count_,0);modifiers_[a[0]]=active_;}return ok();
        }
        if(n=="aisettings.setactivebehaviourmodifiers"){
            demand(a.size()==1,"setActiveBehaviourModifiers arguments");if(count_!=-1){auto i=modifiers_.find(a[0]);if(i!=modifiers_.end())active_=i->second;}return ok();
        }
        if(n=="aisettings.setbehaviourmodifier"){
            demand(a.size()==2,"setBehaviourModifier arguments");const int id=behavior(a[0]);if(count_!=-1&&active_&&id!=-1){demand(size_t(id)<active_->size(),"Behavior modifiers allocation changed");(*active_)[id]=scalar(a[1]);}return ok();
        }
        if(n=="aisettings.setbasicbotweights"||n=="aisettings.setstandardpersonality"){
            const bool basic=n=="aisettings.setbasicbotweights";demand(a.size()==(basic?1:2),"Behavior weight arguments");auto i=modifiers_.find(a[0]);if(i!=modifiers_.end()){if(basic)basic_=i->second;else personalities_[number(a[1])]=i->second;}return ok();
        }
        if(n=="aisettings.createucconstant"||n=="aisettings.createuclinear"||n=="aisettings.createucxinverse"){
            const auto kind=n=="aisettings.createucconstant"?AiUrgencyCurve::Constant:n=="aisettings.createuclinear"?AiUrgencyCurve::Linear:AiUrgencyCurve::XInverse;
            const size_t count=kind==AiUrgencyCurve::Constant?1:kind==AiUrgencyCurve::Linear?2:4;
            demand(a.size()==count+1,"Original urgency curve arguments");auto curve=std::make_shared<AiUrgencyCurve>();curve->kind=kind;
            for(size_t i=0;i<count;++i)curve->values[i]=scalar(a[i+1]);curves_[a[0]]=std::move(curve);return ok();
        }
        if(n=="aisettings.setvehicledefaultbehaviour"){
            demand(a.size()==2,"setVehicleDefaultBehaviour arguments");int v=call(vehicle_,a[0]),b=behavior(a[1]);if(v!=-1&&b!=-1)defaults_[v]=b;return ok();
        }
        if(n=="aisettings.setvehiclebehaviour"){
            demand(a.size()==8,"setVehicleBehaviour arguments");const int v=call(vehicle_,a[0]),b=behavior(a[1]);auto m=modifiers_.find(a[7]);
            if(v==-1||m==modifiers_.end())return ok();demand(b>=0,"Unknown original behavior name");auto curve=curves_.find(a[6]);
            demand(curve!=curves_.end(),"Original behavior urgency curve missing");
            AiBehaviorDeclaration declaration{uint8_t(b),uint8_t(number(a[4])),uint32_t(number(a[5])),a[1],a[2],a[3],curve->second,m->second,c.source};
            if(constructed_)constructed_(v,declaration); // original factory before settings table publication
            vehicles_[v][b]=std::move(declaration);return ok();
        }
        return {};
    }catch(const std::exception& e){return {AiStartupCommandStatus::Rejected,e.what()};}
}
AiDecisionBehavior::AiDecisionBehavior(AiBehaviorDeclaration d):definition(std::move(d)){
    demand(definition.curve&&definition.inhibitors,"Original behavior lacks curve/inhibitors");
}
bool AiDecisionBehavior::quotientChanged(float low,float high)const{
    if(activeUrgency==0)return urgency>0;if(urgency==0)return true;
    const float quotient=urgency/activeUrgency;return quotient<low||quotient>high;
}
std::shared_ptr<AiPlanStatement> AiDecisionBehavior::generatePlan(AiBotPlanState& p){
    if(p.locked)return p.plan;if(!initiated()){p.plan.reset();return {};}
    return createPlan(p);
}
std::shared_ptr<AiDecisionBehavior> originalAiInfantryIdleBehavior(const AiBehaviorDeclaration& d,AiIdleBehaviorServices s){
    demand(d.urgencyGenerator=="BBIdle"&&d.planGenerator=="BBPIdleInfantery","Unrecovered Idle factory");return std::make_shared<Idle>(d,std::move(s));
}
std::shared_ptr<AiDecisionBehavior> originalAiInfantryGotoBehavior(const AiBehaviorDeclaration& d,std::shared_ptr<AiMoveToWaypoints> w,AiGotoWaypointUrgencyServices u,AiGotoWaypointPlanServices p){
    demand(d.urgencyGenerator=="BBMoveTo"&&d.planGenerator=="BBPGotoWaypointInfantery","Unrecovered MoveTo factory");return std::make_shared<Goto>(d,std::move(w),std::move(u),std::move(p));
}
std::shared_ptr<AiDecisionBehavior> originalAiInfantryGotoBehavior(const AiBehaviorDeclaration& d,AiBotWaypoints& w,AiGotoWaypointUrgencyServices u,AiGotoWaypointPlanServices p){
    demand(d.urgencyGenerator=="BBMoveTo"&&d.planGenerator=="BBPGotoWaypointInfantery","Unrecovered MoveTo factory");return std::make_shared<Goto>(d,w,std::move(u),std::move(p));
}
std::shared_ptr<AiDecisionBehavior> originalAiVehicleGotoBehavior(const AiBehaviorDeclaration& d,AiBotWaypoints& w,AiGotoWaypointUrgencyServices u,AiGotoWaypointPlanServices p){
    demand(d.urgencyGenerator=="BBMoveTo"&&(d.planGenerator=="BBPGotoWaypointBoat"||d.planGenerator=="BBPGotoWaypoint2d"||d.planGenerator=="BBPGotoWaypoint3d"),"Unrecovered vehicle MoveTo factory");
    return std::make_shared<Goto>(d,w,std::move(u),std::move(p));
}
void AiBotInclinations::step(){movement=std::fma(.2f,pendingMovement,float(movement*.8f));pendingMovement=0;fire=std::fma(.2f,pendingFire,float(fire*.8f));pendingFire=0;}
AiBotDecisionStorage::AiBotDecisionStorage(std::vector<float> values):generatorCount(int(values.size())),weights(std::move(values)){
    demand(weights.size()<=256,"Native behavior count guard");
    behaviors.assign(weights.size(),std::shared_ptr<AiDecisionBehavior>{});generators=behaviors;
}
AiBotDecisionBindings AiBotDecisionStorage::binding(){return {behaviors,generators,generatorCount,weights,chosen,equipment,memory,inclinations,invalidatePending};}
AiBotDecisions::AiBotDecisions(std::vector<float> values):AiBotDecisions(std::make_unique<AiBotDecisionStorage>(std::move(values))){}
AiBotDecisions::AiBotDecisions(std::unique_ptr<AiBotDecisionStorage> own):owned_(std::move(own)),
    behaviors_(owned_->behaviors),generators_(owned_->generators),generatorCount_(owned_->generatorCount),
    weights_(owned_->weights),chosen_(owned_->chosen),equipment_(owned_->equipment),memory(owned_->memory),
    inclinations(owned_->inclinations),invalidatePending(owned_->invalidatePending){}
AiBotDecisions::AiBotDecisions(AiBotDecisionBindings b):behaviors_(b.behaviors),generators_(b.generators),
    generatorCount_(b.generatorCount),weights_(b.weights),chosen_(b.chosen),equipment_(b.equipment),
    memory(b.memory),inclinations(b.inclinations),invalidatePending(b.invalidatePending){}
const std::shared_ptr<AiDecisionBehavior>& AiBotDecisions::behavior(unsigned i)const{
    demand(i<behaviors_.size()&&behaviors_[i].has_value(),"Original BotMain behavior pointer is unwritten/outside allocation");return *behaviors_[i];
}
const std::shared_ptr<AiDecisionBehavior>& AiBotDecisions::generator(unsigned i)const{
    demand(i<generators_.size()&&generators_[i].has_value(),"Original urgency generator pointer is unwritten/outside allocation");return *generators_[i];
}
void AiBotDecisions::setWeights(std::vector<float> values){demand(values.size()==weights_.size(),"Original bot weights allocation changed");for(size_t i=0;i<values.size();++i)weights_.set(i,values[i]);}
void AiBotDecisions::add(unsigned slot,std::shared_ptr<AiDecisionBehavior> behavior){
    demand(slot<behaviors_.size(),"Original behavior slot outside allocation");
    if(behavior){const auto& d=behavior->definition;demand(d.id<behaviors_.size(),"Original behavior ID outside allocation");
        if(bins_.size()<=d.priority)bins_.resize(unsigned(d.priority)+1);
        if(!this->behavior(d.id))bins_[d.priority].push_back(d.id);
    }
    demand(slot<generators_.size(),"Original urgency generator slot outside allocation");
    behaviors_[slot]=behavior;generators_[slot]=std::move(behavior);
}
void AiBotDecisions::resetSelector(){for(int i=0;i<generatorCount_;++i)if(const auto& b=generator(unsigned(i)))b->reset();}
void AiBotDecisions::bindStableEquipment(const AiLiveInformation& info){demand(info.handle!=0xffffffffu,"Decision binding requires a published real Information handle");equipment_=info.handle;}
void AiBotDecisions::requireComplete(const std::map<int,AiBehaviorDeclaration>& declarations)const{
    for(const auto& [id,d]:declarations)demand(id>=0&&size_t(id)<behaviors_.size()&&behavior(unsigned(id))&&behavior(unsigned(id))->definition.urgencyGenerator==d.urgencyGenerator&&behavior(unsigned(id))->definition.planGenerator==d.planGenerator,"Original authored behavior factory is not implemented");
}
AiBotDefaultBehavior AiBotDecisions::defaultBehavior(unsigned id,AiBotPlanState& plan){
    demand(id<behaviors_.size()&&bool(behavior(id)),"Original default behavior factory missing");auto b=behavior(id);
    return {[b]{b->forceInitiated();},[b,&plan]{return b->generatePlan(plan);}};
}
unsigned AiBotDecisions::decide(double budget,AiBotPlanState& plan,const AiBotDecisionServices& s,
        const AiDecisionEquipmentServices& change){
    demand(std::isfinite(budget),"Native decision budget guard");
    const int previous=memory.behavior; // Loaded before the inclinations and any updateBot reset.
    inclinations.step();
    if(!updateEquipmentRequested){
        const auto handle=call(change.controlledHandle);
        if(!handle)equipment_=UINT32_MAX;
        updateEquipmentRequested=!handle||*handle!=equipment_;
    }
    if(updateEquipmentRequested){
        bool noAI=false;
        if(call(change.updateVehicle,&noAI)){
            if(plan.plan){plan.plan.reset();plan.invalid=true;}
            // 6fa728..6fa77c branches to the temporary driver-key Trigger
            // when the output byte is ZERO or the new generation is missing.
            if(!noAI||!call(change.published,equipment_)){
                plan.plan=std::make_shared<AiFireTriggerPlan>(14,false,
                    [](AiPlanContext&){return true;},[](AiPlanContext&){return false;},AiFireCondition{},0x4000,-1);
                temporaryEquipmentPlan_=true;equipment_=UINT32_MAX;
                // 6faba4 returns before clearing the +58 byte or reading the budget clock.
                return 0;
            }
            call(change.refreshBehaviors);call(change.notifyStrategy);
        }else if(temporaryEquipmentPlan_){
            call(change.refreshBehaviors);temporaryEquipmentPlan_=false;call(change.notifyStrategy);
        }
        updateEquipmentRequested=false;
    }
    return choosePlan(budget,plan,s,previous);
}
unsigned AiBotDecisions::decideStableEquipment(double budget,AiBotPlanState& plan,const AiBotDecisionServices& s){
    demand(std::isfinite(budget),"Native decision budget guard");
    const int previous=memory.behavior;inclinations.step();
    const auto* info=call(s.currentEquipment);
    demand(!updateEquipmentRequested&&info&&equipment_!=UINT32_MAX&&info->handle==equipment_,
        "Stable-equipment decision requires the original equipment transition services");
    return choosePlan(budget,plan,s,previous);
}
unsigned AiBotDecisions::choosePlan(double budget,AiBotPlanState& plan,const AiBotDecisionServices& s,int previous){
    const double deadline=call(s.budgetTime)+budget;
    if(invalidatePending){plan.invalid=true;invalidatePending=false;}
    if(plan.invalid){memory.behavior=-1;memory.changedAt=call(s.gameTime);}
    const auto weight=[&](unsigned id,bool full){float w=weights_.get(id);if(!plan.invalid){
        demand(previous>=0&&size_t(previous)<behaviors_.size()&&behavior(unsigned(previous)),"Original active behavior missing");const auto& inhibitors=*behavior(unsigned(previous))->definition.inhibitors;
        demand(id<inhibitors.size()&&memory.changedAt,"Original active behavior timer/inhibitors missing");const double time=call(s.gameTime);
        const float multiplier=memory.behavior==int(id)?behavior(id)->definition.curve->calculate(float(time-*memory.changedAt)):1.f;
        w=full?float(w*float(multiplier*inhibitors[id])):float(float(w*multiplier)*inhibitors[id]);
    }return w;};
    std::vector<unsigned> evaluated;unsigned count=0;bool exhausted=false;
    for(unsigned bin=0;bin<bins_.size()&&!exhausted;++bin){
        while(!bins_[bin].empty()){
            const unsigned id=bins_[bin].front();auto b=behavior(id);
            if(!b)bins_[bin].pop_front();
            else {const float w=weight(id,true);if(w>0){++count;b->calculate(true,w);}bins_[bin].pop_front();evaluated.push_back(id);}
            // The original always evaluates/removes one entry before its CPU
            // comparison, even with a zero or already expired budget.
            if(deadline<=call(s.budgetTime)){
                for(unsigned lowerBin=bin==0?1:bin;lowerBin<bins_.size();++lowerBin){
                    auto& queue=bins_[lowerBin];for(auto it=queue.begin();it!=queue.end();){auto candidate=behavior(*it);
                        if(!candidate){it=queue.erase(it);continue;}const float w=weight(*it,false);if(w>0)candidate->calculate(false,w);++it;
                    }
                    bins_[lowerBin-1].splice(bins_[lowerBin-1].end(),queue);
                }
                exhausted=true;break;
            }
        }
    }
    bool refresh=plan.invalid||deferredLastDecision_;
    deferredLastDecision_=false;
    if(!refresh)for(int i=0;i<generatorCount_;++i){const auto& b=generator(unsigned(i));if(b&&(b->quotientChanged()||b->changed)){refresh=true;break;}}
    if(refresh){
        float maximum=0;chosen_.reset();
        for(int i=0;i<generatorCount_;++i){
            const auto& b=generator(unsigned(i));if(!b)continue;
            if(const char* reason=b->missingUrgencyProvider()){
                if(reportDeferredPlan)reportDeferredPlan(b->definition.name,reason);
                continue;
            }
            b->activeUrgency=b->urgency;
            if(b->activeUrgency>maximum){maximum=b->activeUrgency;chosen_=b;}
        }
    }
    demand(bool(chosen_),"Original urgency merger has no positive behavior (retail would dereference null)");
    if(reportDeferredPlan&&!plan.locked){
        if(const char* reason=chosen_->missingPlanProvider()){
            reportDeferredPlan(chosen_->definition.name,reason);
            // No input or plan-side effects from an unavailable winner. Compare
            // the other live generators in the same slot order, including ties.
            float maximum=0;
            chosen_.reset();
            for(int i=0;i<generatorCount_;++i){
                const auto& candidate=generator(unsigned(i));
                if(candidate&&candidate->urgency>maximum&&!candidate->missingUrgencyProvider()&&!candidate->missingPlanProvider()){
                    maximum=candidate->urgency;chosen_=candidate;
                }
            }
            demand(bool(chosen_),"No executable positive behavior in hosted preview");
            deferredLastDecision_=true;
        }
    }
    memory.behavior=chosen_->definition.id;memory.changedAt=call(s.gameTime);
    if(plan.plan&&plan.invalid)plan.plan.reset();
    const auto executing=chosen_;
    auto result=executing->generatePlan(plan);
    if(plan.plan!=result){plan.plan.reset();call(s.resetAllControls);}
    plan.plan=std::move(result);if(plan.plan){plan.invalid=false;plan.defaultPlan=false;}else plan.invalid=true;
    for(unsigned id:evaluated){
        // Ship Change can transfer the bot synchronously while generating its
        // plan, refreshing this array and removing a previously evaluated
        // behavior. Apply the same absent-slot removal as the queue's earlier
        // scan instead of reproducing retail6fb138's null dereference. A live
        // replacement still supplies its current authored priority.
        if(const auto& current=behavior(id))bins_[current->definition.priority].push_back(uint16_t(id));
    }
    return count;
}
}
