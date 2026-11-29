// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_infantry_take_cover_behavior.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class F,class... A>decltype(auto) call(const F& f,A&&... a){demand(bool(f),"Missing original TakeCover urgency provider");return f(std::forward<A>(a)...);}
struct View {
    const AiFireTargetInformation& value;
    explicit View(const AiFireTargetInformation& v):value(v){demand(bool(v.real)!=bool(v.known),"TakeCover needs one actual Real/Known generation");}
    const void* identity()const{return value.real?static_cast<const void*>(value.real):static_cast<const void*>(value.known);}
    uint32_t flags()const{return value.real?value.real->flags:value.known->flags();}
    int side()const{return value.real?value.real->side:value.known->side();}
    V3 position()const{const auto p=value.real?value.real->position():value.known->position();return {p[0],p[1],p[2]};}
    float security(const std::function<double()>& time)const{return value.real?1.f:value.known->security(time);}
};
float square(V3 v){return std::fma(float(v.z),float(v.z),std::fma(float(v.x),float(v.x),float(v.y*v.y)));}
float length(V3 v){return float(std::sqrt(double(square(v))));}
float minimumDistance(V3 v){const float d=length(v);return 2.f<d?d:2.f;}
const AiFireObject* checkedFire(const AiTakeCoverDanger& danger,const AiIncomingFireMemory& owner){
    // Retained FireDanger only compares its old pointer during equality. Any
    // position access must still refer to a live record in the actual owner.
    for(const auto* fire:owner.incoming())if(fire==danger.fire)return fire;
    throw std::runtime_error("Native guard: TakeCover FireDanger position outlived incoming FireObject");
}
std::optional<V3> dangerPosition(const AiTakeCoverDanger& danger,const AiInfantryTakeCoverBehaviorServices& s){
    if(danger.kind==AiTakeCoverDanger::Fire){if(!danger.fire)return {};demand(s.incoming,"TakeCover needs actual incoming-fire owner");const auto* f=checkedFire(danger,*s.incoming);return V3{f->first[0],f->first[1],f->first[2]};}
    if(danger.kind==AiTakeCoverDanger::Information){const auto* info=call(s.resolve,danger.information);if(info)return View(*info).position();return {};}
    throw std::runtime_error("Native guard: TakeCover dereferenced absent DangerObject");
}
bool sameDanger(const AiTakeCoverDanger& before,const AiTakeCoverDanger& next,const AiInfantryTakeCoverBehaviorServices& s){
    if(before.kind!=next.kind)return false;
    if(before.kind==AiTakeCoverDanger::Fire)return before.fire&&before.fire==next.fire;
    if(before.kind==AiTakeCoverDanger::Information){
        if(!call(s.resolve,before.information))return false;
        const auto* right=call(s.resolve,next.information);const auto* left=call(s.resolve,before.information);
        return (left?View(*left).identity():nullptr)==(right?View(*right).identity():nullptr);
    }return false;
}
const AiWeaponTemplate* lastWeapon(const AiTakeCoverInformation& info){
    return View(info).flags()&16u?call(info.lastFiredWeapon):nullptr;
}
const AiFireTargetInformation* sector(const AiTakeCoverInformation& info,const AiInfantryTakeCoverBehaviorServices& s){
    if(!(View(info).flags()&4u))return nullptr;return call(s.resolveSector,call(info.sector));
}
bool ordered(const AiInfantryTakeCoverBehaviorServices& s,uint8_t behavior){return call(s.isOrderedBehavior,behavior)&&call(s.isTakingOrders);}
}
void bindAiTakeCoverStrategicAreas(AiTakeCoverStrategicAreas& result,const std::vector<AiStrategicAreaRuntime*>& areas){
    result.clear();
    for(auto* area:areas)result[area].area=area;
    for(auto& [area,object]:result)
        for(auto* neighbor:area->neighbouringObjects)object.neighbors.push_back(&result.at(neighbor));
}
std::optional<AiSpawnPosition> originalAiTakeCoverStrategicDanger(const AiTakeCoverStrategicObject* object,const std::function<int()>& side){
    if(!object||object->type!=0)return {};
    demand(object->area,"Actual area-type strategic object has no area runtime");
    const int status=object->area->tacticalStatus(call(side));
    if(status==1||status==2)return object->area->spatial.sidePosition.at(size_t(call(side)-1));
    if(status!=0)return {};
    for(const auto* neighbor:object->neighbors){if(!neighbor||neighbor->type!=0)continue;
        demand(neighbor->area,"Actual neighbor area lacks its runtime");const int adjacent=neighbor->area->tacticalStatus(call(side));
        if(adjacent==1||adjacent==2)return object->area->spatial.sidePosition.at(size_t(call(side)-1));}
    return {};
}
void originalAiInfantryTakeCoverUninitialize(AiInfantryTakeCoverBehaviorState& state){
    if(state.generator.initiated){state.changed=true;state.generator.initiated=false;}
    state.changed=false;state.urgency=0;state.danger.kind=AiTakeCoverDanger::None;
}
float originalAiInfantryTakeCoverUrgency(AiInfantryTakeCoverBehaviorState& state,uint8_t behavior,bool reevaluate,float weight,const AiInfantryTakeCoverBehaviorServices& s){
    if(!reevaluate){state.changed=false;if(!state.generator.initiated)state.urgency=0;return state.urgency;}
    const int side=call(s.side);const auto* own=call(s.current);
    demand(own&&own->real&&own->mobile,"TakeCover requires actual current Soldier Physical/Mobile Information");const View self(*own);
    demand(s.incoming,"TakeCover requires actual incoming-fire owner");const auto fireObjects=s.incoming->incoming();
    const auto& enemies=call(s.enemies);demand(s.hearing,"TakeCover requires actual hearing owner");const auto& sounds=s.hearing->published();
    const auto* ownSector=sector(*own,s);const V3 ownPosition=self.position();
    const int strengthClass=call(own->strengthType);demand(strengthClass>=0&&strengthClass<6,"Native guard: TakeCover Physical strength index outside original array");
    std::array<float,8> dangerSum{},strongest{};std::array<AiTakeCoverDanger,8> sources{};float total=0;unsigned orderedCount=0;
    for(const auto* fire:fireObjects){demand(fire,"Native guard: null incoming FireObject");const auto indices=originalAiScoutSectors(ownPosition,V3{fire->first[0],fire->first[1],fire->first[2]});
        const float age=float(call(s.time)-double(fire->time));const float divisor=std::fma(fire->decay,age,1.f);
        float value=fire->strength[size_t(strengthClass)]/divisor;
        float fade=1.f-float(float(call(s.time)-double(fire->time))/3.f);if(0.f>fade)fade=0;else if(1.f<fade)fade=1;
        value*=fade;if(fire->amplified)value*=2.f;total+=value;
        dangerSum[indices[0]]+=value;dangerSum[indices[1]]+=value;
        if(strongest[indices[0]]<value){strongest[indices[0]]=value;sources[indices[0]]={AiTakeCoverDanger::Fire,fire,UINT32_MAX};}
        // Retail does not store strongest[second] for incoming FireObjects.
        if(strongest[indices[1]]<value)sources[indices[1]]={AiTakeCoverDanger::Fire,fire,UINT32_MAX};
    }
    for(const auto* sound:sounds){demand(sound,"Native guard: null sound-emitter record");const auto* target=call(s.resolve,sound->information);if(!target)continue;const View seen(*target);
        if(seen.side()==side||!(seen.flags()&8u))continue;
        const auto weapon=lastWeapon(*target);const auto indices=originalAiScoutSectors(ownPosition,seen.position());const float distance=minimumDistance(seen.position()-ownPosition);
        const float strength=call(target->unit).battle[size_t(strengthClass)];float value=float(seen.security(s.time)*strength)/distance;
        if(weapon){const float range=weapon->maximumRange;if(distance>=range)continue;value*=1.f-originalAiSCurve(distance/range);}
        total+=value;dangerSum[indices[0]]+=value;dangerSum[indices[1]]+=value;
        for(auto index:indices)if(strongest[index]<value){strongest[index]=value;sources[index]={AiTakeCoverDanger::Information,nullptr,sound->information};}
    }
    // r21 is saved but never initialized before the first root priority test.
    // Later child-loop tails write it and its value carries across root entries.
    std::optional<uint32_t> priorityRegister;
    for(const auto* spotted:enemies){demand(spotted,"Native guard: null spotted-enemy record");const auto* target=call(s.resolve,spotted->information);if(!target)continue;const View seen(*target);
        if(seen.side()==side)continue;const auto weapon=lastWeapon(*target);
        if((seen.flags()&8u)&&!call(target->unitIsOccupied))continue;
        const auto indices=originalAiScoutSectors(ownPosition,seen.position());const float distance=minimumDistance(seen.position()-ownPosition);
        uint32_t cursor=call(target->childrenCursor);const AiTakeCoverInformation* child=target;float value=0;
        while(child){demand(View(*child).flags()&8u,"Native guard: TakeCover secondary has no dereferenced Unit Information");
            const float strength=call(child->unit).battle[size_t(strengthClass)];float contribution=float(strength*strength)/distance;
            if(ordered(s,behavior)&&orderedCount<call(s.orderList,behavior).size()){
                // Original asks order list repeatedly; keep the actual reads.
                (void)call(s.orderList,behavior);const auto& list=call(s.orderList,behavior);
                demand(priorityRegister.has_value(),"Native guard: TakeCover first root priority lookup reads uninitialized PPC r21");
                const bool match=std::find(list.begin(),list.end(),*priorityRegister)!=list.end();(void)call(s.orderList,behavior);
                if(match){++orderedCount;contribution*=call(s.orderedMemoryFactor);}
            }
            value+=contribution;priorityRegister=call(target->nextChild,cursor,side);child=call(s.resolve,*priorityRegister);
        }
        if(spotted->lost){demand(spotted->lostTime.has_value(),"TakeCover lost target lacks actual observation timestamp");
            float age=float(call(s.time)-double(*spotted->lostTime));if(!(age<30.f))age=30;
            const float remaining=1.f-float(age/30.f);value=float(double(value)*std::fma(.5,double(remaining),.5));}
        if(weapon){const float range=weapon->maximumRange;if(distance>=range)continue;value*=1.f-originalAiSCurve(distance/range);}
        if(call(s.isOrderedObject,spotted->information,behavior)){++orderedCount;value*=call(s.orderedMemoryFactor);}
        total+=value;
        // Shipped code adds sector A twice and never adds sector B here.
        dangerSum[indices[0]]=float(float(dangerSum[indices[0]]+value)+value);
        for(auto index:indices)if(strongest[index]<value){strongest[index]=value;sources[index]={AiTakeCoverDanger::Information,nullptr,spotted->information};}
    }
    uint32_t selected=UINT32_MAX;V3 selectedPoint{};bool pointWritten=false;float rawDot=0,multiplier=0;
    bool equal=true;
    if(!(total>0)){
        if(call(s.strategicEnabled))if(const auto point=originalAiTakeCoverStrategicDanger(call(s.assignedStrategicObject),s.side)){
            const V3 danger={(*point)[0],call(s.terrainHeight,(*point)[0],(*point)[1]),(*point)[1]};
            demand(s.selection,"TakeCover strategic selection requires actual Cover query owner");
            pointWritten=originalAiSelectCoverObject(danger,nullptr,true,true,behavior,selected,selectedPoint,rawDot,multiplier,*s.selection);
            if(pointWritten){
                if(selected==UINT32_MAX){const float z=self.position().z-selectedPoint.z,x=self.position().x-selectedPoint.x;
                    if(std::fma(x,x,float(z*z))<4.f){state.urgency=0;return 0;}}
                else if(selected==call(own->sector)){state.urgency=0;return 0;}
                state.changed=state.danger.kind!=AiTakeCoverDanger::None||selected!=state.cover;state.cover=selected;state.danger.kind=AiTakeCoverDanger::None;
                originalAiInfantryTakeCoverInitialize(state.generator,danger,selectedPoint,state.cover);state.urgency=.2f;return state.urgency;
            }
        }
    }else{
        float maximum=0;AiTakeCoverDanger candidate;
        for(unsigned n=0;n<8;++n)if(maximum<dangerSum[n]){maximum=dangerSum[n];candidate=sources[n];}
        if(candidate.kind==AiTakeCoverDanger::None){originalAiInfantryTakeCoverUninitialize(state);return 0;}
        if(state.danger.kind!=AiTakeCoverDanger::None)equal=sameDanger(state.danger,candidate,s);
        state.danger=candidate;
        const AiFireTargetInformation* dangerSector=nullptr;
        if(candidate.kind==AiTakeCoverDanger::Information)if(const auto* target=call(s.resolve,candidate.information))dangerSector=sector(*target,s);
        const auto danger=dangerPosition(state.danger,s);if(!danger){originalAiInfantryTakeCoverUninitialize(state);return 0;}
        demand(s.selection,"TakeCover requires actual Cover selection owner");
        pointWritten=originalAiSelectCoverObject(*danger,dangerSector,false,false,behavior,selected,selectedPoint,rawDot,multiplier,*s.selection);
    }
    if(total<=0){originalAiInfantryTakeCoverUninitialize(state);return 0;}
    if(ordered(s,behavior)&&call(s.orderList,behavior).empty())total*=call(s.orderedMemoryFactor);
    state.changed=equal||selected==UINT32_MAX||selected!=state.cover;state.cover=selected;
    if(state.danger.kind==AiTakeCoverDanger::Information){
        const auto* target=call(s.resolve,state.danger.information);demand(target,"Native guard: TakeCover sight target vanished");
        const auto ownIdentity=call(s.objectAiIdentity,*own),targetIdentity=call(s.objectAiIdentity,*target);
        demand(ownIdentity&&targetIdentity,"TakeCover sight excludes actual AI identities");const bool coarse=call(s.lod)!=0;
        const V3 targetPosition=View(*target).position(),position=self.position();demand(s.sight,"TakeCover requires actual Environment sight");
        if(s.sight->collideLine(position,targetPosition,{ownIdentity,targetIdentity},coarse,1.f,true)){state.urgency=0;return 0;}
    }else demand(state.danger.kind==AiTakeCoverDanger::Fire,"Native guard: TakeCover absent DangerObject after unordered total");
    if(!state.changed)return state.urgency;
    const auto danger=dangerPosition(state.danger,s);demand(danger.has_value(),"Native guard: TakeCover danger position disappeared before generator init");
    // The original copies the unwritten selector output into generator storage.
    // No-cover terrain planning never consumes it; preserve that unknown value
    // until a selected-cover branch actually needs the trace start.
    const std::optional<V3> point=pointWritten?std::optional<V3>(selectedPoint):std::nullopt;
    if(state.danger.kind==AiTakeCoverDanger::Information)
        originalAiInfantryTakeCoverInitialize(state.generator,state.danger.information,point,state.cover,s.resolve);
    else{const auto second=dangerPosition(state.danger,s);demand(second.has_value(),"Native guard: TakeCover FireDanger position disappeared");
        originalAiInfantryTakeCoverInitialize(state.generator,*second,point,state.cover);}
    const float distance=length(self.position()-*danger);float clamped=2.f;
    if(!(2.f>distance)){clamped=100.f;if(!(100.f<distance))clamped=distance;}
    const float radio=1.f+call(s.radioValue,0x29u);const float distanceFactor=originalAiFireDecliningCurve(float(.01f*clamped));
    state.urgency=radio*float(weight*float(originalAiFireDecliningCurve(total)*distanceFactor));if(ownSector)state.urgency*=.5f;return state.urgency;
}
namespace {
class TakeCover final:public AiDecisionBehavior {
    AiInfantryTakeCoverBehaviorState state_;AiInfantryTakeCoverBehaviorServices services_;AiInfantryTakeCoverPlanServices plan_;
    bool initiated()const override{return state_.generator.initiated;}
    std::shared_ptr<AiPlanStatement> createPlan(AiBotPlanState& bot)override{return originalAiInfantryTakeCoverPlan(state_.generator,definition.id,bot,plan_);}
public:
    TakeCover(AiBehaviorDeclaration d,AiInfantryTakeCoverBehaviorServices s,AiInfantryTakeCoverPlanServices p,AiInfantryTakeCoverBehaviorState initial):
        AiDecisionBehavior(std::move(d)),state_(std::move(initial)),services_(std::move(s)),plan_(std::move(p)){urgency=state_.urgency;changed=state_.changed;}
    void calculate(bool full,float weight)override{urgency=originalAiInfantryTakeCoverUrgency(state_,definition.id,full,weight,services_);changed=state_.changed;}
    void resetGenerator()override{state_.generator.initiated=false;}
    void reset()override{resetGenerator();state_.cover=UINT32_MAX;state_.urgency=urgency=0;activeUrgency=1e-4f;state_.changed=changed=true;}
    void forceInitiated()override{state_.generator.initiated=true;}
};
}
std::shared_ptr<AiDecisionBehavior> originalAiInfantryTakeCoverBehavior(const AiBehaviorDeclaration& d,AiInfantryTakeCoverBehaviorServices s,AiInfantryTakeCoverPlanServices p,AiInfantryTakeCoverBehaviorState initial){
    demand(d.urgencyGenerator=="BBTakeCoverInfantry"&&d.planGenerator=="BBPTakeCoverInfantry","Unrecovered infantry TakeCover factory declaration");
    return std::make_shared<TakeCover>(d,std::move(s),std::move(p),std::move(initial));
}
}
