// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_bot_refresh.hpp"
namespace bf {namespace {
bool matches(const AiBehaviorDeclaration& a,const AiBehaviorDeclaration& b){
    return a.id==b.id&&a.priority==b.priority&&a.parallelMask==b.parallelMask&&
        a.name==b.name&&a.urgencyGenerator==b.urgencyGenerator&&a.planGenerator==b.planGenerator&&
        a.curve==b.curve&&a.inhibitors==b.inhibitors;
}
std::string missing(const AiBehaviorDeclaration& d){
    return "Original authored behavior factory is not admitted: "+d.urgencyGenerator+" / "+d.planGenerator+
        " at "+d.source.file+":"+std::to_string(d.source.line);
}
}
void AiBotBehaviorSet::admit(int equipment,std::shared_ptr<AiDecisionBehavior> behavior){
    demand(bool(behavior),"Null is not an admitted original behavior factory");
    const auto& declared=registry_.vehicle(equipment);const auto i=declared.find(behavior->definition.id);
    demand(i!=declared.end()&&matches(i->second,behavior->definition),"Behavior factory does not match original equipment declaration");
    auto& entries=entries_[equipment];
    demand(!entries.count(behavior->definition.id),"Duplicate per-bot equipment behavior admission");
    entries.emplace(behavior->definition.id,std::move(behavior));
}
std::shared_ptr<AiDecisionBehavior> AiBotBehaviorSet::find(int equipment,int id)const{
    const auto& declared=registry_.vehicle(equipment);const auto d=declared.find(id);
    if(d==declared.end())return {};
    const auto table=entries_.find(equipment);
    if(table==entries_.end())throw std::runtime_error(missing(d->second));
    const auto b=table->second.find(id);
    if(b==table->second.end())throw std::runtime_error(missing(d->second));
    demand(matches(d->second,b->second->definition),"Original behavior declaration changed after factory admission");
    return b->second;
}
void AiBotBehaviorSet::requireComplete(int equipment)const{
    demand(count()>=0&&count()<=256,"Original behavior count lacks valid allocation");
    for(const auto& [id,d]:registry_.vehicle(equipment)){
        (void)d;demand(id>=0&&id<count(),"Authored behavior outside original fixed allocation");(void)find(equipment,id);
    }
}
AiBotRefresh::AiBotRefresh(AiLiveInformationWorld& info,AiBotDecisions& decisions,
    AiInterpreterSetup& settings,AiBotBehaviorSet& behaviors,AiPlanInterpreter*& interpreter,
    AiBotWaypoints& waypoints,std::function<AiSoldierUnit&(const AiLiveInformation&)> unit):
    AiBotRefresh(info,decisions,settings,behaviors,interpreter,waypoints,
        [get=unit](const AiLiveInformation& info)->const AiUnitProperty&{
            auto& unit=get(info);demand(unit.hasInformation(info),"Original updateBot Unit belongs to another generation");
            return unit.property(info.handle);
        }){demand(bool(unit),"Original updateBot requires its actual soldier Unit");}
AiBotRefresh::AiBotRefresh(AiLiveInformationWorld& info,AiBotDecisions& decisions,
    AiInterpreterSetup& settings,AiBotBehaviorSet& behaviors,AiPlanInterpreter*& interpreter,
    AiBotWaypoints& waypoints,std::function<const AiUnitProperty&(const AiLiveInformation&)> unit):
    information_(info),decisions_(decisions),settings_(settings),behaviors_(behaviors),
    interpreter_(interpreter),waypoints_(waypoints),unitProperty_(std::move(unit)){
    demand(bool(unitProperty_),"Original updateBot requires its actual Unit component resolver");
}
const AiLiveInformation* AiBotRefresh::resolve()const{
    const auto* value=information_.handles().lookup(decisions_.currentEquipmentHandle());
    const auto* real=information_.identify(value);
    demand(!value||real,"Original updateBot cannot use a Known record as equipment");return real;
}
bool AiBotRefresh::update(){
    const auto* info=resolve();if(!info||!(info->flags&8u))return false;
    const int equipment=unitProperty_(*info).equipmentType;
    // Native preflight only: do not partially publish an equipment's behavior
    // array when its factory is missing. No original gameplay callback runs.
    behaviors_.requireComplete(equipment);
    demand(size_t(behaviors_.count())==decisions_.behaviors().size(),"Original behavior allocation changed");
    auto* interpreter=settings_.interpreter(equipment);
    demand(interpreter,"Original equipment lacks its initialized plan interpreter");
    interpreter_=interpreter;
    for(int id=0;id<behaviors_.count();++id){
        auto behavior=behaviors_.find(equipment,id);
        if(behavior&&!behavior->applicable(*info))behavior.reset();
        if(behavior)behavior->reset();
        decisions_.add(unsigned(id),behavior);
        // Actual generator virtual+8 is BBPPattern::unInit, not the named
        // concrete init overload. It clears the per-bot initiated flag.
        if(behavior&&behavior->hasPlanGenerator())behavior->resetGenerator();
    }
    decisions_.resetSelector();decisions_.memory.reset();
    info=resolve();demand(info,"Original updateBot lost current equipment before WPEmpty construction");
    const auto p=info->position();auto next=std::make_unique<AiEmptyWaypoints>(V3{p[0],p[1],p[2]});
    waypoints_.replace(std::move(next));return true;
}
}
