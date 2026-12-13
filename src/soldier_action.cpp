// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_action.hpp"
#include "binary.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {bool finite(simd::float3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}}
void SoldierSupport::collision(SoldierResponse& response,simd::float3 incoming,bool otherIsTerrain,uint32_t material) {
    demand(finite(incoming),"Nonfinite soldier support normal");
    // 0xdeb40..0xdebb8: compare the persistent soldier normal, and update the
    // response normal only when the same selection branch accepts this contact.
    if(response.count==0||incoming.y>normal.y) {
        normal=incoming;terrain=otherIsTerrain;response.supportNormal=incoming;
    }
    // 0xdebbc..0xdebe0 uses the SELECTED normal but this contact's material.
    if(normal.y>0.10000000149011612f&&material!=1)flags|=0x40;
}
void SoldierSupport::finishInput(float dt) {
    demand(std::isfinite(dt)&&dt>=0,"Invalid soldier input timestep");
    // 0xd902c..0xd90a4. The preliminary 0x4000 write is overwritten by these
    // branches before any call. Strict >, with the old timer tested first.
    if(hasContact()) {flags&=~0x4000;airborneTime=dt;}
    else if(airborneTime>0.3400000035762787f)flags|=0x4000;
    else {flags&=~0x4000;airborneTime+=dt;}
    flags&=~0x40;
}
int soldierSoundTrigger(bool mounted,const std::function<int()>& upper,const std::function<int()>& lower) {
    demand(bool(upper),"Missing upper animation sound provider");
    int sound=upper();if(mounted||sound!=0)return sound;
    demand(bool(lower),"Missing lower animation sound provider");return lower();
}
float soldierJumpAction(float action,uint32_t animationFlags,const SoldierSupport& support,const std::function<int()>& sound) {
    demand(std::isfinite(action),"Nonfinite soldier action input");
    if((animationFlags&0x60)||!support.hasContact())return 0;
    demand(bool(sound),"Missing soldier animation sound provider");
    return sound()==4?0:action; // 0xd7860..0xd7888; no magnitude threshold.
}
simd::float3 soldierJumpAcceleration(simd::float3 speed,simd::float3 normal,float fps) {
    demand(finite(speed)&&finite(normal)&&std::isfinite(fps)&&fps>0,"Invalid soldier jump parameters");
    simd::float3 horizontal={speed.x,0,speed.z};
    float squared=std::fma(horizontal.x,horizontal.x,horizontal.y*horizontal.y);
    squared=std::fma(horizontal.z,horizontal.z,squared);
    constexpr float epsilon=1.1920928955078125e-7f;
    if(!(std::fabs(squared-1)<epsilon)) {
        if(std::fabs(squared)<epsilon)horizontal={0,0,0};
        else {float scale=1.0f/float(std::sqrt(double(squared)));horizontal*=scale;}
    }
    float dot=std::fma(normal.x,horizontal.x,normal.y*horizontal.y);
    dot=std::fma(normal.z,horizontal.z,dot);
    float factor=1.0f+dot;if(factor>1)factor=1; // No lower clamp in the binary.
    float up=factor*(6.0f*normal.y);
    simd::float3 quarter=speed*0.25f;
    return simd::float3{0.0f-quarter.x,up-quarter.y,0.0f-quarter.z}*fps;
}
}
