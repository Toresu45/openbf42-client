// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_plan_conditions.hpp"
#include "ai_soldier_armament_runtime.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class F,class... A> auto call(const F& f,A&&... a)->decltype(f(std::forward<A>(a)...)){
    demand(bool(f),"Original plan condition requires its actual provider");return f(std::forward<A>(a)...);
}
float distanceSquared(V3 target,V3 own){
    const float y=target.y-own.y,x=target.x-own.x,z=target.z-own.z;
    return std::fma(z,z,std::fma(x,x,float(y*y)));
}
std::function<bool()> distance(uint32_t handle,float minimumSquared,float maximumSquared,bool estimated,
    bool horizontal,AiConditionObjects objects,std::function<uint32_t()> current){
    return [=]{
        const auto target=call(objects,handle);if(!target)return true;
        const auto own=call(objects,call(current));
        demand(bool(own),"Native guard: ObjectDistance has stale current equipment Information");
        float squared;
        if(estimated){
            const V3 p=target->mobileEstimate?target->mobileEstimate():call(target->position);
            if(horizontal){const float ownZ=call(own->position).z,ownX=call(own->position).x;
                const float z=p.z-ownZ,x=p.x-ownX;squared=std::fma(x,x,float(z*z));}
            else squared=distanceSquared(p,call(own->position));
        }else if(horizontal){
            // Preserve the four virtual calls and their original order.
            const float ownZ=call(own->position).z,ownX=call(own->position).x;
            const float targetZ=call(target->position).z,targetX=call(target->position).x;
            const float z=targetZ-ownZ,x=targetX-ownX;squared=std::fma(x,x,float(z*z));
        }else{const V3 p=call(target->position);squared=distanceSquared(p,call(own->position));}
        return minimumSquared<=squared&&squared<=maximumSquared;
    };
}
}
AiPlanCondition originalAiTimeCondition(float period,bool previous,bool started,std::function<double()> time){
    struct State{float deadline,period;bool started,previous;std::function<double()> time;};
    auto state=std::make_shared<State>(State{float(double(period)+call(time)),period,started,previous,std::move(time)});
    return [state](AiPlanContext&){auto& s=*state;
        if(!s.started){s.deadline=float(double(s.period)+call(s.time));s.started=true;}
        const float deadline=s.deadline;
        // fcmpo/cror(gt,eq) rejects unordered, unlike decompiled !(now<deadline).
        if(!(call(s.time)>=double(deadline)))return false;
        s.deadline=s.previous?float(double(deadline)+double(s.period)):float(double(s.period)+call(s.time));return true;
    };
}
AiPlanCondition originalAiPositionCondition(V3 target,float radius,std::function<std::optional<V3>()> current){
    const float squared=radius*radius;
    return [=](AiPlanContext&){const auto own=call(current);return !own||distanceSquared(*own,target)<=squared;};
}
std::function<bool()> originalAiPositionXZ(std::array<float,2> target,float radius,std::function<std::optional<V3>()> current){
    const float squared=radius*radius;
    return [=]{const auto own=call(current);if(!own)return true;
        const float z=own->z-target[1],x=own->x-target[0];return std::fma(x,x,float(z*z))<=squared;};
}
AiPlanCondition originalAiPositionCondition(std::array<float,2> target,float radius,std::function<std::optional<V3>()> current){
    return [test=originalAiPositionXZ(target,radius,std::move(current))](AiPlanContext&){return test();};
}
AiPlanCondition originalAiOrCondition(std::vector<AiPlanCondition> children){
    for(const auto& c:children)demand(bool(c),"Original Or condition requires each child");
    return [children=std::move(children)](AiPlanContext& c){for(const auto& child:children)if(child(c))return true;return false;};
}
AiPlanCondition originalAiAndCondition(std::vector<AiPlanCondition> children){
    for(const auto& c:children)demand(bool(c),"Original And condition requires each child");
    return [children=std::move(children)](AiPlanContext& c){for(const auto& child:children)if(!child(c))return false;return true;};
}
AiPlanCondition originalAiNotCondition(AiPlanCondition child){
    demand(bool(child),"Original Not condition requires its single child");return [child=std::move(child)](AiPlanContext& c){return !child(c);};
}
AiSharedPlanCondition originalAiSharedCondition(AiPlanCondition child){
    demand(bool(child),"Original shared condition requires its producer");
    auto result=std::make_shared<bool>(false);
    return {[child=std::move(child),result](AiPlanContext& c){*result=child(c);return *result;},
        [result](AiPlanContext&){return *result;}};
}
AiPlanCondition originalAiObjectExistsCondition(uint32_t handle,AiConditionObjects objects){
    return [=](AiPlanContext&){return bool(call(objects,handle));};
}
AiPlanCondition originalAiObjectHealthCondition(uint32_t handle,float maximum,AiConditionObjects objects){
    return [=](AiPlanContext&){const auto object=call(objects,handle);return object&&call(object->health)<=maximum;};
}
std::function<bool()> originalAiObjectDistanceTest(uint32_t handle,float maximum,bool estimated,bool horizontal,
    AiConditionObjects objects,std::function<uint32_t()> current){
    return distance(handle,-1.e20f,float(maximum*maximum),estimated,horizontal,std::move(objects),std::move(current));
}
AiPlanCondition originalAiObjectDistanceCondition(uint32_t handle,float maximum,bool estimated,bool horizontal,
    AiConditionObjects objects,std::function<uint32_t()> current){
    return [test=originalAiObjectDistanceTest(handle,maximum,estimated,horizontal,std::move(objects),std::move(current))](AiPlanContext&){return test();};
}
AiPlanCondition originalAiObjectDistanceCondition(uint32_t handle,float minimum,float maximum,bool estimated,bool horizontal,
    AiConditionObjects objects,std::function<uint32_t()> current){
    return [test=distance(handle,float(minimum*minimum),float(maximum*maximum),estimated,horizontal,std::move(objects),std::move(current))](AiPlanContext&){return test();};
}
AiPlanCondition originalAiWeaponMagazineCondition(std::function<std::shared_ptr<AiFireWeapon>()> variable,
    std::function<int()> threshold,bool notEqual){
    return [=](AiPlanContext&){
        const auto weapon=[&]{auto w=call(variable);demand(bool(w),"Native guard: original magazine condition has null weapon");return w;};
        const auto firstRound=[&]{const auto& rounds=weapon()->magazineRounds();demand(!rounds.empty(),"Native guard: positive magazine count with empty rounds");return rounds.front();};
        if(notEqual){
            if(weapon()->magazines()==0)return call(threshold)!=0;
            if(weapon()->magazines()<0)return false;
            const auto rounds=firstRound();return call(threshold)!=rounds;
        }
        if(weapon()->magazines()<0)return false;
        if(weapon()->magazines()==0)return true;
        if(firstRound()<0)return false;
        const auto rounds=firstRound();return rounds<=call(threshold);
    };
}
}
