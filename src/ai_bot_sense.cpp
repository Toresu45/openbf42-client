// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_bot_sense.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
float originalAiSenseRotationThreshold(bool obstructed,unsigned range){
    demand(range<3,"Native sense guard: invalid angle-table index");
    constexpr double quarterAngles[2][3]={{0x1.becde5a000000p-2,0x1.0c15236000000p-2,0x1.0c15236000000p-3},
        {0x1.4f1a6c3800000p-2,0x1.921fb51000000p-3,0x1.0c15236000000p-4}};
    // Native libm is used, as for existing trigonometric components. Static
    // input equality is established; cross-libm bit equality is not claimed.
    return float(std::cos(quarterAngles[obstructed][range]));
}
void originalAiPropagateFirstSighting(const AiVisionInformation& observer,
    const AiVisionInformation& target,V3 local,uint32_t index,const AiVisionRevisitServices& p){
    demand(p.isPrimary&&p.botSide&&p.botForInformation&&p.firstChild&&p.nextChild,
        "First sight lacks actual primary/side/BotManager/child providers");
    const AiVisionInformation* primary=&observer;
    if(!p.isPrimary(observer)){demand(bool(p.parentInformation),"First sight lacks actual secondary-parent resolver");
        primary=p.parentInformation(observer,p.botSide());demand(primary,"First sight reached unavailable primary Information");}
    auto publish=[&](const AiVisionInformation& i){const auto bot=p.botForInformation(i);if(!bot)return;
        demand(bool(bot->spotted),"First sight recipient lacks actual sight event");bot->spotted(target,local,index);};
    publish(*primary);uint32_t cursor=UINT32_MAX;const auto* child=p.firstChild(*primary,cursor,p.botSide());
    while(child){publish(*child);child=p.nextChild(*primary,cursor,p.botSide());}
}
AiBotSenseResult originalAiSense(AiBotSenseState& s,const double& budget,
    AiBotVisionMemory& memory,AiSenseCandidateSortState& sortState,const AiBotSenseServices& p){
    demand(p.cpuTime&&p.currentInformation&&p.camera&&p.viewDistance,"Sense lacks actual timer/observer/camera/view providers");
    auto cpu=[&]{const double t=p.cpuTime();demand(std::isfinite(t),"Native sense guard: nonfinite CPU timer");return t;};
    const double started=cpu();const auto* observer=p.currentInformation();
    demand(observer&&observer->sight&&observer->object&&observer->types,"Sense reached unavailable observer Information/AIObject");
    const auto& camera=p.camera();s.obstructed=bool(observer->types()&0x00800000u);
    demand(s.phase<=3&&s.range<=2,"Native sense guard: invalid retained phase/range");
    if(s.phase==3){s.phase=0;demand(s.rangeForward.has_value(),"Sense lacks established ranged orientation/threshold");
        const auto a=*s.rangeForward,b=camera.columns[2].xyz;
        const float direction=std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));
        if(++s.range>=3)s.range=0;
        if(direction<=originalAiSenseRotationThreshold(s.obstructed,s.range))s.range=0;
    }
    const float view=p.viewDistance();s.visionFrustum=originalAiVisionFrustum(s.obstructed?0x00800000u:0,view,camera);
    AiBotSenseResult out;
    if(s.phase==0){
        s.rangeFrustum=originalAiRangedVisionFrustum(s.obstructed?0x00800000u:0,s.range,view,camera);s.rangeForward=camera.columns[2].xyz;
        demand(p.queryObjects&&p.botSide&&observer->position,"Sense lacks actual culler/query/side/position providers");
        originalAiUpdateSensingDirections(s.directions,{
            [&]{return originalAiSenseVisionAngle(s.obstructed?0x00800000u:0,s.range);},
            [&]{return p.camera().columns[2].xyz;},p.aiTime});
        {std::vector<const AiSenseObject*> queried;
        const auto& position=observer->position();const int side=p.botSide();const float square=view*view;
        p.queryObjects(s.rangeFrustum,side,position,square,queried);
        originalAiExpandSenseCandidates(queried,s.candidates,{p.botSide,observer->position});
        s.nextCandidate=0;demand(bool(p.aiTime),"Sense lacks original observation clock");s.lastScanTime=p.aiTime();s.phase=1;}
        const double finished=cpu();if(finished-started>budget)return out;
    }
    if(s.phase==1){originalAiSortSenseCandidates(s.candidates,sortState);s.phase=2;const double finished=cpu();if(finished-started>budget)return out;}
    if(s.phase==2){
        demand(bool(observer->position),"Sense lacks retained observer position");const auto& observerPosition=observer->position();
        AiSenseTargetContext context;context.exclusions.objects[0]=observer->object;
        context.observerPosition=&observerPosition;context.camera=&camera;context.frustum=&s.visionFrustum;
        double elapsed=cpu()-started;const double available=budget;
        demand(std::isfinite(available),"Native sense guard: nonfinite budget");
        while(s.nextCandidate<s.candidates.size()&&elapsed<available){
            const auto handle=s.candidates[s.nextCandidate].information;++out.considered;
            if(memory.find(handle))++out.remembered;
            else{demand(bool(p.resolveTarget),"Sense lacks actual Information generation resolution");const auto target=p.resolveTarget(handle);
                if(!target)++out.invalid;
                else{demand(target->target&&target->sight&&target->sight->handle==handle,"Sense resolved incompatible target Information");
                    const auto sample=originalAiSenseTarget(*target->target,context,p.target);
                    if(sample.visible){++out.visible;originalAiPropagateFirstSighting(*observer->sight,*target->sight,sample.point.local,sample.point.index,p.propagation);}}}
            ++s.nextCandidate;elapsed=cpu()-started;
        }
        if(s.nextCandidate==s.candidates.size())s.phase=3;
        const double finished=cpu();if(finished-started>budget)return out;
    }
    (void)cpu();return out;
}
}
