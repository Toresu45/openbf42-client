// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_sense_target.hpp"
#include "ppc_numeric.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
void shrinkExclusions(AiSenseTargetContext& context){context.exclusions.count=2;}
void unitExclusions(const AiSenseTargetInformation& target,AiSenseTargetContext& context,
    const AiSenseTargetServices& p){
    demand(bool(target.unit),"First sight lacks actual Unit plugin lookup");
    const auto* unit=target.unit();
    if(!unit){shrinkExclusions(context);return;}
    demand(bool(target.types),"First sight lacks actual Information type bits");
    if(target.types()&0x00400000u){
        demand(bool(p.botSide)&&bool(unit->occupiedObject),"First sight lacks actual occupied-object relation");
        const auto* related=unit->occupiedObject(p.botSide());
        if(!related){shrinkExclusions(context);return;}
        demand(bool(related->unit),"Occupied Information lacks actual Unit lookup");
        const auto* relatedUnit=related->unit();
        if(!relatedUnit){shrinkExclusions(context);return;}
        demand(bool(relatedUnit->hasExposedSoldier),"Occupied Unit lacks actual template exposure property");
        if(!relatedUnit->hasExposedSoldier()){shrinkExclusions(context);return;}
        // A valid Information with a null AIObject writes null. This differs
        // from an invalid Information, which shrinks the vector instead.
        context.exclusions.objects[2]=related->object;
    }else{
        demand(bool(unit->hasExposedSoldier),"First sight lacks actual Unit exposure property");
        if(!unit->hasExposedSoldier()){shrinkExclusions(context);return;}
        demand(bool(p.botSide)&&bool(unit->occupier),"First sight lacks actual occupier relation");
        const auto* related=unit->occupier(p.botSide());
        if(!related){shrinkExclusions(context);return;}
        context.exclusions.objects[2]=related->object;
    }
}
unsigned attempts(float radius,V3 own,V3 target){
    // 0x6fc4d8..0x6fc55c: rounded component subtraction, Y square, X/Z
    // fused sums, double sqrt rounded to float, then rounded 30*radius/dist.
    const float y=own.y-target.y,x=own.x-target.x,z=own.z-target.z;
    const float distance=float(std::sqrt(double(std::fma(z,z,std::fma(x,x,y*y)))));
    // fcmpo/ble0x6fc520 uses the huge constant only for distance <= 0.
    // fctiwz saturates positive overflow, after which the original cap is 10.
    // An unordered distance instead follows division and the NaN conversion.
    const float scaled=distance<=0.f?0x1.6bcc42p+46f:(30.f*radius)/distance;
    return unsigned(std::max(1,std::min(10,originalPpcFctiwz(scaled))));
}
}
AiSenseTargetResult originalAiSenseTarget(const AiSenseTargetInformation& target,
    AiSenseTargetContext& context,const AiSenseTargetServices& p){
    demand(target.object&&bool(p.targetLod),"First sight requires actual AIObject and BotManager lookup");
    AiSenseTargetResult result;const auto lod=p.targetLod(target);result.coarse=lod&&*lod>=1;
    demand(bool(target.boundingRadius),"First sight lacks actual AIObject radius");
    const float radius=target.boundingRadius();
    demand(bool(target.position)&&context.frustum,"First sight lacks actual position/frustum");
    const V3 position=target.position();
    result.insideFrustum=context.frustum->containsSphere(position,radius);
    if(!result.insideFrustum)return result;
    demand(context.exclusions.count>=2&&context.exclusions.count<=3&&context.exclusions.objects[0],
        "First sight lacks original stage2 exclusion state");
    context.exclusions.objects[1]=target.object;
    unitExclusions(target,context,p);
    demand(context.camera&&context.observerPosition,"First sight lacks original retained camera/observer position");
    const V3 eye=context.camera->columns[3].xyz;
    const V3 distanceTarget=target.position(); // original second position read
    result.attemptLimit=attempts(radius,*context.observerPosition,distanceTarget);
    demand(bool(target.types),"First sight lacks actual Information type bits");
    for(unsigned n=0;n<result.attemptLimit;++n){
        result.point.local={0,0,0};
        if(context.retainedWorldPoint)result.point.world=*context.retainedWorldPoint;
        const bool soldier=(target.types()&0x00400000u)!=0;
        if(!soldier&&n==0&&result.attemptLimit!=1){
            result.point.world=target.position();context.retainedWorldPoint=result.point.world;
        }else if(soldier){
            demand(bool(p.soldierSample),"First sight lacks original random soldier sampler");
            const bool sampled=p.soldierSample(target,result.point);
            if(sampled)context.retainedWorldPoint=result.point.world;
            demand(context.retainedWorldPoint.has_value(),"First sight reached unwritten original world sample");
            if(!sampled)result.point.world=*context.retainedWorldPoint;
        }else{
            demand(bool(p.objectSample),"First sight lacks original random object-surface sampler");
            p.objectSample(target,eye,result.point);context.retainedWorldPoint=result.point.world;
        }
        demand(bool(p.collideLine),"First sight lacks original environment collision query");
        const bool blocked=p.collideLine(eye,result.point.world,context.exclusions,result.coarse,.8f,true);
        ++result.attempts;
        demand(bool(p.debugEnabled),"First sight lacks original BotManager debug flag");
        if(p.debugEnabled()){
            demand(bool(p.debugLine),"First sight enabled debug rendering without renderer");
            p.debugLine(eye,result.point.world,blocked?0x000000ffu:0x00ff0000u,0x1.111112p-5f);
        }
        if(!blocked){result.visible=true;return result;}
    }
    return result;
}
}
