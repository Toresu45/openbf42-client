// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_plane_fire.hpp"
#include "ai_server_vehicle_positions.hpp"
#include "ai_waypoints.hpp"
#include <algorithm>
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf { namespace {
template<class F,class... A> decltype(auto) read(const F& f,A&&... a){
    demand(bool(f),"Missing original aircraft target provider");return f(std::forward<A>(a)...);
}
struct View {
    const AiFireTargetInformation& i;
    uint32_t handle()const{return i.real?i.real->handle:i.knownHandle;}
    uint32_t types()const{return i.real?i.real->types:i.known->types();}
    uint32_t flags()const{return i.real?i.real->flags:i.known->flags();}
    int side()const{return i.real?i.real->side:i.known->side();}
    float temperature()const{return i.real?i.real->temperature:i.known->temperature();}
    V3 position()const{const auto p=i.real?i.real->position():i.known->position();return {p[0],p[1],p[2]};}
};
int category(const AiFireTargetInformation& i){const int n=read(i.strengthType);demand(n>=0&&n<6,"Aircraft target Physical class outside original table");return n;}
float dot(V3 a,V3 b){return std::fma(float(a.z),float(b.z),std::fma(float(a.x),float(b.x),float(a.y*b.y)));}
float length(V3 p){return float(std::sqrt(double(dot(p,p))));}
bool ordered(const AiFireTargetServices& s,uint8_t b){return read(s.isOrderedBehavior,b)&&read(s.isTakingOrders);}
}
float originalAiPlaneFireUrgency(AiFireTargetState& state,AiPlaneFireGenerator& generator,uint8_t behavior,
        bool reevaluate,float weight,const AiPlaneFireServices& service){
    const auto& s=service.urgency;
    auto clear=[&](bool changed,bool invalidate){state.changed=changed;read(s.setFiringTarget,UINT32_MAX);
        generator.initiated=false;state.urgency=0;if(invalidate)state.target=UINT32_MAX;return 0.f;};
    if(!reevaluate){
        if(!generator.initiated){state.changed=false;return state.urgency=0;}
        if(!read(s.resolve,state.target))return clear(true,false);
        state.changed=false;read(s.addFireInclination,state.urgency);return state.urgency;
    }
    const double now=read(s.time);const auto& armour=read(s.armourClassValues);
    demand(s.shared,"Plane Fire requires the shared BBFire3d feedback owner");auto& shared=*s.shared;
    if(float(now-double(shared.feedbackSweep))>60.f){
        for(auto i=shared.feedback.begin();i!=shared.feedback.end();)if(!read(s.resolve,i->first))i=shared.feedback.erase(i);else ++i;
        shared.feedbackSweep=float(now);
    }
    const auto* own=read(s.current);
    demand(own&&own->real&&own->mobile&&own->unit&&s.station&&(View{*own}.types()&0x10u),
        "Plane Fire requires actual aircraft Unit/Mobile/Armament");
    const View self{*own};const int ownClass=category(*own),side=self.side();const V3 ownPosition=self.position();
    const auto* area=read(s.assignedArea);const float ownArea=area&&!originalAiStrategicAreaContains(*area,ownPosition)?.75f:1.f;
    const uint32_t previous=state.target;const int previousWeapon=state.weapon;
    bool previousFound=false;float previousScore=0,best=0,harmlessBest=0,potentialSum=0,potentialBest=0;
    uint32_t harmlessTarget=UINT32_MAX,potentialTarget=UINT32_MAX;
    int candidateWeapon=-1,harmlessWeapon=-1,potentialWeapon=-1;unsigned orderCount=0;
    std::optional<float> lastRegion;
    auto orderMatch=[&](uint32_t h){
        if(!ordered(s,behavior))return false;const auto& list=read(s.orderList,behavior);
        if(list.size()<=orderCount||std::find(list.begin(),list.end(),h)==list.end())return false;
        ++orderCount;return true;
    };
    auto orderWeight=[&](uint32_t h){return orderMatch(h)?read(s.orderedMemoryFactor):1.f;};
    auto record=[&](uint32_t h,float score,int slot){
        if(h==previous){previousFound=true;previousScore=score;}
        if(score>best){best=score;state.target=h;candidateWeapon=slot;}
    };
    auto scan=[&](uint32_t h,const AiSpottedObject* spotted){
        const auto* target=read(s.resolve,h);if(!target)return;
        const View seen{*target};
        if(seen.side()==side||!(seen.flags()&1u)||(seen.types()&(0x40000u|0x200000u|0x1000000u))||read(target->health)<=0)return;
        if(float(now-double(shared.feedbackFor(h)))<20.f)return;
        const auto* primary=read(service.conditions.primaryInformation,h,side);
        demand(primary,"Plane Fire target has no original primary Information");
        const auto& moving=primary->mobile;
        const V3 point=moving?read(moving->positionEstimate):(spotted?spotted->worldPoint:seen.position());
        V3 direction=point-ownPosition;const float distance=std::max(length(direction),.5f);direction*=1.f/distance;
        float bestWeapon=0,maxRange=0;int slot=-1;
        for(int n=0;n<8;++n)if(const auto weapon=s.station->fireWeapon(self.handle(),n)){
            const auto& d=weapon->definition();int ammo=weapon->ammunition();if(ammo==-1)ammo=65536;
            const float cost=spotted?std::fma(20.f,spotted->estimates[size_t(n)]-spotted->previousEstimates[size_t(n)],10.f):10.f;
            const float score=ammo>0?float(d.battleStrength[size_t(category(*target))])/(1.f+cost/float(ammo)):0;
            if(score>bestWeapon){bestWeapon=score;slot=n;}if(d.maximumRange>maxRange)maxRange=d.maximumRange;
        }
        if(bestWeapon==0)return;
        float movement=1;
        if(moving){
            const V3 velocity=read(moving->velocity);
            if(distance>maxRange){
                if(read(moving->maximumSpeed)-read(own->mobile->maximumSpeed)<=5.f)movement=.25f;
                else {
                    const V3 ownVelocity=read(own->mobile->velocity),sideways={direction.z,0,-direction.x};
                    const float forward=std::max(dot(direction,velocity)-dot(direction,ownVelocity),0.f);
                    const float lateral=std::max(dot(sideways,velocity)-dot(sideways,ownVelocity),0.f);
                    movement=.25f/std::fma(.5f,length(velocity),std::fma(2.f,lateral,std::fma(2.f,forward,1.f)));
                }
            }else movement=1.f/std::fma(.5f,length(velocity),1.f);
        }
        if(!spotted&&distance>.89f*maxRange&&read(service.validPosition,seen.position()))return;
        float attacker=1;
        if(const auto stamp=read(s.attackingSince,h))attacker=std::fma(-.5f,std::clamp(float(now-double(*stamp))/30.f,0.f,1.f),1.5f);
        const bool air=View{*primary}.types()&0x10u;
        const float range=air?std::max(0.f,float(1.-double(distance)/(1.5*double(maxRange)))):
            std::min(1.f,float(double(distance)/(3.*double(maxRange))));
        const float heading=.5f*std::max(.5f,1.f+dot(direction,own->real->transformation().columns[2].xyz));
        float factor=range*heading;factor=bestWeapon*factor;
        if(spotted){
            float lost=1;if(spotted->lost){demand(spotted->lostTime.has_value(),"Plane Fire lost target lacks timestamp");
                lost=1.f/std::fma(.05f,float(now-double(*spotted->lostTime)),1.f);}
            factor=lost*factor;lastRegion=ownArea;
        }
        factor=movement*factor;factor=attacker*factor;
        if(seen.types()&0x20000000u){
            // Mac 6c5bd8 consumes f19 without initialization when there was no
            // eligible personal sighting. Every defined ITAir producer at
            // 6c48a0..6c4930 yields ownArea; initialize that otherwise undefined
            // case deterministically rather than stopping the shared match.
            const float region=lastRegion.value_or(ownArea);
            const int targetClass=category(*target);
            const float rating=(armour[size_t(targetClass)]*seen.temperature())*read(own->unit).battle[size_t(targetClass)];
            float score=region*(orderWeight(h)*rating);
            if(air&&s.station->isAntiAircraft(self.handle()))score*=2.f;
            record(h,score*factor,slot);return;
        }
        if(!spotted&&((seen.types()&0x80000u)||(target->unit&&!read(target->occupied,side)))){
            const float potentialRange=std::min(1.f,distance/(3.f*maxRange));
            float score=bestWeapon*((potentialRange*heading)*seen.temperature());score*=orderWeight(h);
            potentialSum+=score;if(score>potentialBest){potentialBest=score;potentialTarget=h;potentialWeapon=slot;}return;
        }
        if(!(seen.flags()&8u)||(spotted&&!read(target->occupied,side)))return;
        const int targetClass=category(*target);uint32_t cursor=read(target->childrenCursor);
        float score=0,threatSum=0;
        for(const auto* child=target;child;child=read(s.resolve,read(target->nextChild,cursor,side))){
            const View view{*child};const float threat=read(child->unit).battle[size_t(ownClass)];threatSum+=threat;
            if(spotted){
                const float both=(read(own->unit).battle[size_t(targetClass)]+view.temperature())+threat;
                const float rating=(orderWeight(view.handle())*armour[size_t(targetClass)])*both;
                score=std::fma(ownArea,rating,score);
            }else {
                // 6c5c94..6c5cf4: the expression is tested against zero;
                // its value is not added to the score. Preserve that branch.
                const float product=(float(orderMatch(view.handle()))*view.temperature())*
                    (threat+read(own->unit).battle[size_t(category(*child))]);
                score+=product!=0?read(s.orderedMemoryFactor):1.f;
            }
        }
        if(spotted&&air&&s.station->isAntiAircraft(self.handle()))score*=2.f;
        score*=factor;
        if(spotted){if(threatSum<=float(read(s.harmlessThreshold)))score*=.33f;record(h,score,slot);}
        else if(threatSum>float(read(s.harmlessThreshold)))record(h,score,slot);
        else if(score>harmlessBest){harmlessBest=score;harmlessTarget=h;harmlessWeapon=slot;}
    };
    for(const auto* spotted:read(s.enemies)){demand(spotted,"Plane Fire has a null personal observation");scan(spotted->information,spotted);}
    if(!previousFound)for(const auto h:read(service.enemyObjects))if(!read(service.conditions.aim.spotted,h))scan(h,nullptr);
    float radio=1.f+read(s.radioValue,0x25u);radio*=1.f+read(s.radioValue,0x2bu);radio*=1.f-read(s.radioValue,0x26u);
    auto initialize=[&](int weapon,bool flag){read(s.setFiringTarget,state.target);generator={true,flag,flag,state.target,weapon};};
    if(best>0){
        const bool retained=previousFound&&1.2f*previousScore>best;
        if(retained){state.target=previous;state.weapon=previousWeapon;}else candidateWeapon=state.weapon;
        initialize(candidateWeapon,false);
        if(ordered(s,behavior)&&read(s.orderList,behavior).empty())best*=read(s.orderedMemoryFactor);
        state.changed=!retained;state.urgency=(radio*weight)*originalAiFireDecliningCurve(2.f*best);
        read(s.addFireInclination,state.urgency);return state.urgency;
    }
    state.changed=!previousFound;float selected=0;
    if(harmlessBest>0){state.target=harmlessTarget;selected=harmlessBest;initialize(harmlessWeapon,false);}
    else if(potentialSum>0){state.target=potentialTarget;selected=potentialSum;initialize(potentialWeapon,true);}
    else return clear(!previousFound,true);
    state.urgency=(radio*selected)*originalAiFireDecliningCurve(2.f*(harmlessBest+potentialSum));
    read(s.addFireInclination,state.urgency);
    if(ordered(s,behavior)&&read(s.orderList,behavior).empty())state.urgency*=read(s.orderedMemoryFactor);
    return state.urgency;
}
}
