// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_infantry_scout_behavior.hpp"
#include "ai_vehicle_control.hpp"
#include <cmath>
#include <set>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class F,class... A> decltype(auto) call(const F& f,A&&... a){
    demand(bool(f),"Missing original Scout urgency provider");return f(std::forward<A>(a)...);
}
constexpr float diagonal=0x1.6a09e6p-1f;
constexpr std::array<unsigned,8> inertia{{0,2,1,3,4,6,5,7}}; // 0x7e5970
float dot(V3 a,V3 b){return std::fma(float(a.z),float(b.z),std::fma(float(a.x),float(b.x),float(a.y*b.y)));}
V3 cross(V3 a,V3 b){return {std::fma(float(a.y),float(b.z),-float(a.z*b.y)),
    std::fma(float(a.z),float(b.x),-float(a.x*b.z)),std::fma(float(a.x),float(b.y),-float(a.y*b.x))};}
V3 normalize(V3 v){const float square=dot(v,v);if(std::abs(float(square-1.f))<0x1p-23f)return v;
    if(std::abs(square)<0x1p-23f)return {};return v*float(1.f/float(std::sqrt(double(square))));}
struct View {
    const AiFireTargetInformation& object;
    explicit View(const AiFireTargetInformation& v):object(v){demand(bool(v.real)!=bool(v.known),"Scout requires exactly one Real/Known generation");}
    uint32_t types()const{return object.real?object.real->types:object.known->types();}
    uint32_t flags()const{return object.real?object.real->flags:object.known->flags();}
    V3 position()const{const auto p=object.real?object.real->position():object.known->position();return {p[0],p[1],p[2]};}
};
V3 point(const AiSpawnWorldPosition& p){return {p[0],p[1],p[2]};}
struct Danger {const AiFireObject* fire=nullptr;uint32_t information=UINT32_MAX;};
float uniform(const std::function<float()>& random){const float value=call(random);
    demand(std::isfinite(value)&&value>=0&&value<=1,"Native guard: invalid original Scout shared Rand value");return value;}
}
AiScoutDummyWorld::AiScoutDummyWorld(AiLiveInformationWorld& world,const std::function<int()>& maximumBots):world_(world){
    int expected=-1;
    try{for(unsigned i=0;;++i){const int count=call(maximumBots);
        demand(count>=0&&count<=65535,"Native guard: original Scout allocation exceeds Information pool");
        if(expected<0){expected=count;slots_.reserve(size_t(count));}else demand(count==expected,"Native guard: AISettings changed during Scout allocation");
        if(i>=unsigned(count))break;auto info=std::make_unique<AiScoutDummyInformation>();
        const auto handle=world_.handles_.add(info.get());demand(handle!=0,"Native guard: original Information pool exhausted by Scout");
        slots_.push_back({handle,std::move(info)});
    }}catch(...){for(auto& entry:slots_)world_.handles_.remove(entry.handle);throw;}
}
AiScoutDummyWorld::~AiScoutDummyWorld(){for(auto& entry:slots_){world_.handles_.remove(entry.handle);entry.info.reset();}}
uint32_t AiScoutDummyWorld::handle(unsigned slot)const{demand(slot<slots_.size(),"Native guard: original Scout bot slot outside allocation");return slots_[slot].handle;}
const AiScoutDummyInformation& AiScoutDummyWorld::information(unsigned slot)const{
    const auto h=handle(slot);const auto& entry=slots_[slot];demand(world_.handles_.lookup(h)==entry.info.get(),"Scout dummy generation is no longer published");return *entry.info;
}
void AiScoutDummyWorld::setPosition(unsigned slot,V3 p){information(slot);slots_[slot].info->position=p;}
std::array<unsigned,2> originalAiScoutSectors(V3 origin,V3 target){
    const V3 d=target-origin;
    const float a=dot(V3{diagonal,0,-diagonal},d),b=dot(V3{diagonal,0,diagonal},d);
    const float c=dot(V3{1,0,0},d),e=dot(V3{0,0,1},d);
    // Raw bge branches test !LT, including unordered values.
    return {{b<0?(a<0?3u:1u):(a<0?0u:2u),e<0?(c<0?5u:6u):(c<0?7u:4u)}};
}
V3 originalAiScoutRandomDirection(unsigned sector,float age,const M4& own,const std::function<float()>& random){
    float clamped=age;if(age<0)clamped=0;else if(age>25)clamped=25;
    const float spread=1.f-float(clamped/30.f);
    const float angle=0x1.921fb6p-2f*float(std::fma(std::fma(2.f,spread,-0.f),uniform(random),0.f)-spread);
    const float bounded=angle>1000?1000:angle<-1000?-1000:angle;
    const float cosine=float(std::cos(double(bounded))),sine=float(std::sin(double(bounded)));
    const std::array<V3,8> directions{{{-1,0,0},{1,0,0},{0,0,1},{0,0,-1},
        {-diagonal,0,diagonal},{diagonal,0,-diagonal},{diagonal,0,diagonal},{-diagonal,0,-diagonal}}};
    if(sector>=directions.size())return {};const auto base=directions[sector];
    const V3 rotated{std::fma(cosine,float(base.x),-float(sine*base.z)),0,
        std::fma(sine,float(base.x),float(cosine*base.z))};
    return cross(own.columns[1].xyz,rotated);
}
float originalAiInfantryScoutUrgency(AiInfantryScoutBehaviorState& state,bool reevaluate,float weight,const AiInfantryScoutBehaviorServices& s){
    (void)weight; // f1 is never saved/consumed by retail BBScout::calculateUrgency.
    if(!reevaluate){state.changed=false;if(!state.generator.initiated){state.changed=state.urgency!=0;state.urgency=0;}return state.urgency;}
    const auto* own=call(s.current);demand(own&&own->real,"Scout requires actual own-side current Information");const View self(*own);
    const auto h=own->real->handle;
    if(s.vehicleControl)demand(s.vehicleControl->hasInformation(*own->real),"Scout lost its vehicle Control");
    else demand((self.types()&0x400000u)&&s.control&&s.control->hasInformation(*own->real),"Scout lost its soldier Control");
    auto validate=[&](V3 direction){
        return s.vehicleControl?s.vehicleControl->validateDirection(h,direction):s.control->validateDirection(h,direction);
    };
    const auto* mobile=call(s.currentMobileProperty);const bool turnable=mobile&&mobile->isTurnable;
    const V3 position=self.position();bool canTrackAir=bool(self.types()&0x10u);
    if(!canTrackAir&&(self.flags()&16u)){
        if(s.vehicleControl)canTrackAir=call(s.vehicleAntiAircraft);
        else{
            demand(s.armament&&s.armament->hasInformation(*own->real),"Scout Armament flag lacks actual same-generation component");
            canTrackAir=s.armament->isAntiAircraft(h);
        }
    }
    const int category=call(own->strengthType);demand(category>=0&&category<6,"Native guard: Scout Physical class outside original array");
    demand(s.bot&&s.sensing&&s.inverseAttention&&s.hearing&&s.incomingFire&&s.dummy,"Scout requires actual BotMain plan/sensing/memory/dummy state");
    float scale=.01f;if(s.bot->plan&&s.bot->plan->id()==14){const auto type=s.bot->plan->infoType();if(type==6)scale=.005f;else if(type==0)scale=0;}
    const float elapsed=float(call(s.time)-double(state.lastTime));state.duration=state.changed?elapsed:float(state.duration+elapsed);
    state.lastTime=float(call(s.time));
    if(s.bot->field23c&&state.lastSector!=-1&&state.duration>5.f){
        demand(state.lastSector>=0&&state.lastSector<8,"Native guard: invalid original previous Scout sector");
        s.sensing->ages[inertia[size_t(state.lastSector)]]=0;state.attention=0;state.duration=0;
    }else state.attention*=*s.inverseAttention;
    if(*s.inverseAttention==0){*s.inverseAttention=1;state.duration=0;}
    std::array<float,8> scores{},best{},multipliers;std::array<Danger,8> dangers{};multipliers.fill(.75f);
    for(unsigned i=0;i<8;++i)scores[i]=scale*s.sensing->ages[inertia[i]];
    const auto add=[&](std::array<unsigned,2> pair,float value,Danger danger,bool attacker){for(const auto i:pair){
        scores[i]+=value;if(value>best[i]){best[i]=value;dangers[i]=danger;if(attacker)multipliers[i]=1;}
    }};
    // The original copies the list of borrowed FireObject pointers first.
    const auto incoming=s.incomingFire->incoming();
    const auto strength=[&](const AiFireObject& fire){return fire.strength[size_t(category)]/std::fma(fire.decay,float(call(s.time)-double(fire.time)),1.f);};
    for(const auto* fire:incoming){float value=strength(*fire);if(!(value>.1f))value=.1f;
        add(originalAiScoutSectors(position,point(fire->first)),value,{fire,UINT32_MAX},false);}
    for(const auto* heard:s.hearing->published()){
        demand(heard,"Native guard: null Scout hearing record");const auto* target=call(s.resolve,heard->information);
        if(!target||!target->unit)continue;const View seen(*target);if(!canTrackAir&&(seen.types()&0x10u))continue;
        float value=call(target->unit).battle[size_t(category)];if(!heard->heard)value*=float(float(call(s.time)-double(heard->time))/30.f);
        add(originalAiScoutSectors(position,heard->position),value,{nullptr,heard->information},false);
    }
    std::set<uint32_t> lost;
    for(const auto* spotted:call(s.enemies)){
        demand(spotted,"Native guard: null Scout enemy record");if(!spotted->lost)continue;const auto* target=call(s.resolve,spotted->information);
        if(!target||!target->unit)continue;const View seen(*target);if((!canTrackAir&&(seen.types()&0x10u))||!(seen.flags()&8u))continue;
        lost.insert(spotted->information);float value=call(target->unit).battle[size_t(category)];const V3 d=seen.position()-position;
        const float length=float(std::sqrt(double(dot(d,d))));value*=1.f/std::fma(.01f,length,1.f);
        demand(spotted->lostTime.has_value(),"Scout lost sighting lacks original timestamp");value*=float(call(s.time)-double(*spotted->lostTime));
        add(originalAiScoutSectors(position,seen.position()),value,{nullptr,spotted->information},false);
    }
    for(const auto& [handle,fire]:s.incomingFire->attackers())if(!lost.count(handle)){
        const auto pair=originalAiScoutSectors(position,point(fire->first));add(pair,10.f*strength(*fire),{fire,UINT32_MAX},true);
    }
    float sum=0;for(unsigned i=1;i<8;++i)sum+=scores[i]; // Original excludes sector zero.
    float maximum=scores[0];std::vector<unsigned> candidates{0};bool previousFound=false;
    for(unsigned i=1;i<8;++i){if(scores[i]>maximum){maximum=scores[i];candidates={i};previousFound=int(i)==state.lastSector;}
        else if(scores[i]==maximum){candidates.push_back(i);if(int(i)==state.lastSector)previousFound=true;}}
    unsigned selected=candidates.front();if(previousFound)selected=unsigned(state.lastSector);
    else if(candidates.size()>1){const float high=float(double(float(candidates.size()))-.01);const int index=int(std::fma(high,uniform(s.sharedUniform),0.f));
        demand(index>=0&&size_t(index)<candidates.size(),"Native guard: Scout tie index outside original candidates");selected=candidates[size_t(index)];}
    const auto danger=dangers[selected];V3 direction{};
    const auto* target=danger.information==UINT32_MAX?nullptr:call(s.resolve,danger.information);
    if(!danger.fire&&!target){direction=originalAiScoutRandomDirection(selected,s.sensing->ages[inertia[selected]],own->real->transformation(),s.sharedUniform);}
    else {
        V3 targetPosition;
        if(danger.fire)targetPosition=point(danger.fire->first);
        else {target=call(s.resolve,danger.information);demand(target,"Native guard: Scout InfoDanger vanished between getPointer/getPosition; original writes unwritten stack position");targetPosition=View(*target).position();}
        s.dummy->setPosition(s.botSlot,targetPosition);direction=normalize(targetPosition-position);
        if(!turnable&&!validate(direction)){
            const V3 perpendicular=normalize(cross(own->real->transformation().columns[1].xyz,direction));
            direction=cross(perpendicular,own->real->transformation().columns[1].xyz);
        }
    }
    const auto camera=s.vehicleControl?s.vehicleControl->cameraTransformation(h):s.control->cameraTransformation(h);
    // Retail examines camera UP and RIGHT columns, not forward alignment.
    if(std::abs(dot(camera.columns[1].xyz,direction))<.087f&&std::abs(dot(camera.columns[0].xyz,direction))<.087f){
        state.lastSector=-1;state.changed=true;state.urgency=0;return 0;
    }
    state.changed=state.lastSector!=int(selected);state.lastSector=int(selected);
    if(!turnable&&!validate(direction)){state.urgency=0;return 0;}
    originalAiInfantryScoutInitialize(state.generator,direction);
    float radio=1.f+call(s.radioValue,0x34u);for(unsigned command=0xf;command<=0x15;++command)radio*=1.f+call(s.radioValue,command);
    state.urgency=originalAiFireDecliningCurve(float(float(radio*std::fma(.1f,sum,float(.2f*state.attention)))*multipliers[selected]));
    return state.urgency;
}
namespace {
class Scout final:public AiDecisionBehavior {
    AiInfantryScoutBehaviorState state_;AiInfantryScoutBehaviorServices services_;AiInfantryScoutPlanServices plan_;
    bool initiated()const override{return state_.generator.initiated;}
    std::shared_ptr<AiPlanStatement> createPlan(AiBotPlanState& bot)override{
        demand(&bot==services_.bot&&services_.inverseAttention,"Scout urgency/plan require the same actual BotMain state");
        return originalAiInfantryScoutPlan(state_.generator,definition.id,bot,*services_.inverseAttention,plan_);
    }
public:
    Scout(AiBehaviorDeclaration d,AiInfantryScoutBehaviorServices s,AiInfantryScoutPlanServices p,AiInfantryScoutBehaviorState initial):
        AiDecisionBehavior(std::move(d)),state_(std::move(initial)),services_(std::move(s)),plan_(std::move(p)){urgency=state_.urgency;changed=state_.changed;}
    void calculate(bool full,float weight)override{urgency=originalAiInfantryScoutUrgency(state_,full,weight,services_);changed=state_.changed;}
    void resetGenerator()override{state_.generator.initiated=false;}
    void reset()override{resetGenerator();state_.urgency=urgency=0;activeUrgency=1e-4f;state_.changed=changed=true;}
    void forceInitiated()override{state_.generator.initiated=true;}
};
}
std::shared_ptr<AiDecisionBehavior> originalAiInfantryScoutBehavior(const AiBehaviorDeclaration& d,AiInfantryScoutBehaviorServices s,AiInfantryScoutPlanServices p,AiInfantryScoutBehaviorState initial){
    demand(d.urgencyGenerator=="BBScout"&&d.planGenerator=="BBPScoutInfantery","Unrecovered Scout factory");
    demand(s.dummy&&s.bot&&s.inverseAttention,"Scout factory requires actual shared dummy/plan/attention owners");s.dummy->information(s.botSlot);
    return std::make_shared<Scout>(d,std::move(s),std::move(p),std::move(initial));
}
std::shared_ptr<AiDecisionBehavior> originalAiVehicleScoutBehavior(const AiBehaviorDeclaration& d,
        AiInfantryScoutBehaviorServices s,AiInfantryScoutPlanServices p,AiInfantryScoutBehaviorState initial){
    demand(d.urgencyGenerator=="BBScout"&&d.planGenerator=="BBPScout"&&s.vehicleControl&&
        p.look.vehicleControl==s.vehicleControl&&s.dummy&&s.bot&&s.inverseAttention,
        "Vehicle Scout requires its declared generators, controlled station and bot state");
    p.turnableMount=[property=s.currentMobileProperty]{const auto* m=call(property);return m&&m->isTurnable;};
    s.dummy->information(s.botSlot);
    return std::make_shared<Scout>(d,std::move(s),std::move(p),std::move(initial));
}
std::shared_ptr<AiDecisionBehavior> originalAiInfantryScoutDecision(
    const AiBehaviorDeclaration& d,AiScoutDummyWorld& dummy,unsigned slot,AiInfantryScoutMemory memory,
    const AiFireTargetServices& perception,const AiSoldierMobile& mobile,AiInfantryScoutPlanServices plan){
    demand(perception.current&&perception.resolve&&perception.enemies&&perception.time&&perception.radioValue,
        "Infantry Scout requires live observation, enemy classification, timer and radio providers");
    demand(plan.look.currentHandle&&plan.look.control&&plan.look.information&&plan.sharedUniform,
        "Infantry Scout requires its controlled soldier and shared random stream");
    AiInfantryScoutBehaviorServices scout;
    scout.current=perception.current;scout.resolve=perception.resolve;scout.enemies=perception.enemies;
    scout.armament=perception.armament;scout.time=perception.time;scout.radioValue=perception.radioValue;
    scout.currentMobileProperty=[&mobile,current=plan.look.currentHandle]{return &mobile.property(current());};
    scout.control=plan.look.control;scout.sharedUniform=plan.sharedUniform;
    scout.hearing=&memory.hearing;scout.incomingFire=&memory.incoming;scout.sensing=&memory.directions;
    scout.bot=&memory.plan;scout.inverseAttention=&memory.inverseAttention;
    scout.dummy=&dummy;scout.botSlot=slot;
    return originalAiInfantryScoutBehavior(d,std::move(scout),std::move(plan));
}

}
