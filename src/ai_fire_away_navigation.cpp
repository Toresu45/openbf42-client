// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_fire_away_navigation.hpp"
#include "binary.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
bool originalAiTracePointOnCircle(const AiCellMap& map,AiMapPoint direction,
    AiMapPoint target,AiMapPoint start,float angle,float range,AiMapPoint& output,
    AiFireAwayAttempt* trace) {
    // Retail calls double libm sin/cos and rounds EACH result to float, then
    // uses fmsubs/fmadds. Its range multiplication and center addition are
    // separate single-precision operations, not another fused expression.
    const float sine=float(std::sin(double(angle))),cosine=float(std::cos(double(angle)));
    const float sinZ=sine*direction[1],cosZ=cosine*direction[1];
    const float x=std::fma(cosine,direction[0],-sinZ);
    const float z=std::fma(sine,direction[0],cosZ);
    const float dx=x*range,dz=z*range;
    const AiMapPoint goal{dx+target[0],dz+target[1]};
    if(trace){*trace={};trace->angle=angle;trace->goal=goal;}
    const bool clear=originalAiMapTrace(map,start,goal,&output,trace?&trace->map:nullptr);
    if(trace){trace->clear=clear;trace->result=output;}
    return clear;
}
simd::float3 originalAiInfantryAwayPosition(const AiCellMap& map,simd::float3 own,
    simd::float3 target,float range,AiFireAwayTrace* trace) {
    const AiMapPoint start{own.x,own.z},center{target.x,target.z};
    AiMapPoint direction{start[0]-center[0],start[1]-center[1]},best=start;
    const float xx=direction[0]*direction[0],zz=direction[1]*direction[1];
    const float normSquared=xx+zz,shortRange=range-1.f;
    const float threshold=shortRange*shortRange;
    if(normSquared<=.1f)direction={1,0};
    else {
        const float error=normSquared-1.f;
        if(!(float(std::fabs(double(error)))<0x1p-23f)){
            if(float(std::fabs(double(normSquared)))>=0x1p-46f){
                const float magnitude=float(std::sqrt(double(normSquared)));
                const float reciprocal=1.f/magnitude;
                direction={direction[0]*reciprocal,direction[1]*reciprocal};
            }else direction={0,0};
        }
    }
    if(trace){*trace={};trace->direction=direction;trace->thresholdSquared=threshold;}
    float angle=0,bestDistance=0;
    // 0x8eff04=pi/2, 0x8f0e80=pi/12. The original checks angle<=limit,
    // not abs(angle). Multiplying -0 by -1 then comparing >=0 advances it.
    while(bestDistance<=threshold&&angle<=0x1.921fb6p+0f){
        AiMapPoint candidate{};AiFireAwayAttempt* attempt=nullptr;
        if(trace){trace->attempts.emplace_back();attempt=&trace->attempts.back();}
        const bool clear=originalAiTracePointOnCircle(map,direction,center,start,angle,range,candidate,attempt);
        angle=angle*-1.f;if(angle>=0.f)angle=angle+0x1.0c1524p-2f;
        if(!clear)continue;
        const float dx=center[0]-candidate[0],dz=center[1]-candidate[1];
        const float zSquared=dz*dz,distance=std::fma(dx,dx,zSquared);
        if(attempt)attempt->distanceSquared=distance;
        if(distance>bestDistance){bestDistance=distance;best=candidate;if(attempt)attempt->selected=true;}
    }
    return {best[0],0,best[1]};
}
simd::float3 originalAiInfantryAwayPosition(const AiPathfindingSetup& setup,int searchType,
    simd::float3 own,simd::float3 target,float range,AiFireAwayTrace* trace) {
    demand(searchType>=0,"Native AI guard: away trace requires an authored mapped Mobile search type");
    const auto vehicle=setup.localVehicle(size_t(searchType));
    demand(vehicle.map,"Native AI guard: away trace requires the loaded original local map");
    return originalAiInfantryAwayPosition(vehicle.map->level(vehicle.minimumLevel),own,target,range,trace);
}
}
