// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_swim.hpp"
#include "binary.hpp"
#include <cmath>
#include <limits>
#include <algorithm>
#pragma STDC FP_CONTRACT OFF
namespace bf {
SoldierSwimUpdate updateSoldierSwimming(uint32_t flags,float globalWater,float water,float body,float camera) {
    demand(std::isfinite(globalWater)&&std::isfinite(water)&&std::isfinite(body)&&std::isfinite(camera),"Invalid swimming surface");
    SoldierSwimUpdate out;
    // 0xe1b4c..0xe1e38: -1 sentinel, climbing gate, strict hysteresis.
    if(globalWater==-1||(flags&0x10))return out;
    float depth=std::max(water-body,0.0f);
    if(flags&8) {
        if(depth<.35f)out.transition=SwimTransition::Leave;
        else if(body<water)out.bodyY=water-.4f;
    } else if(camera<water||depth>.43f)out.transition=SwimTransition::Enter;
    return out;
}
float soldierImmersion(const SoldierCollisionPoints& body,simd::float3x3 rotation,simd::float3 position,float water) {
    float minimum=std::numeric_limits<float>::max();
    for(unsigned i=0;i<body.terrainPointCount;++i) {
        auto p=body.points()[i].position;
        float y=rotation.columns[1].y*p.y;
        y=std::fma(rotation.columns[0].y,p.x,y);y=std::fma(rotation.columns[2].y,p.z,y);y+=position.y;
        minimum=std::min(minimum,y);
    }
    return minimum<water?water-minimum:0.0f;
}
}
