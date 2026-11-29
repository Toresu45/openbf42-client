// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_motion.hpp"
#include "animation_state.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace bf {
namespace {
int axis(int state,float input) {
    // 0x000d84c8..0x000d864c; globals 0x008fba70/74 are integer 20/12.
    if(!std::isfinite(input))throw std::invalid_argument("Non-finite soldier input");
    if(state < -128 || state > 127)throw std::invalid_argument("Invalid soldier input state");
    if(input==0) return state>0?std::max(0,state-12):std::min(0,state+12);
    if(input>0) return std::min(127,std::max(0,state)+20);
    return std::max(-127,std::min(0,state)-20);
}
float curve(int state) {
    if(state < -127 || state > 127)throw std::invalid_argument("Invalid soldier input state");
    const float normalized=float(state)*0.007874015718698502f; // 0x008f00c8
    return std::copysign(normalized*normalized,float(state));
}
}
void SoldierMotion::advance(float forwardInput,float strafeInput) {
    const int f=axis(forwardState,forwardInput),s=axis(strafeState,strafeInput);
    forwardState=f;strafeState=s;
}
void SoldierMotion::filterAnimationInput(AnimationInput& input) const {
    auto filtered=[](int state) {
        if(state < -128 || state > 127)throw std::invalid_argument("Invalid soldier input state");
        return state>50?1.0f:state<-50?-1.0f:0.0f;
    };
    float forward=filtered(forwardState),strafe=filtered(strafeState);
    if(input.present&(uint64_t(1)<<3))input.set(3,forward);
    if(input.present&1)input.set(0,strafe);
}
SoldierMotion::LocalVelocity SoldierMotion::velocity(unsigned pose,bool walk,
    float objectForwardScale,float animationForwardScale,float transientScale) const {
    if(pose>2 || !std::isfinite(objectForwardScale) || !std::isfinite(animationForwardScale)
       || !std::isfinite(transientScale) || objectForwardScale<0 || animationForwardScale<0)
        throw std::invalid_argument("Unsupported soldier velocity parameters");
    // 0x000d8670..0x000d8888, planar orthonormal basis specialization.
    constexpr float directional[3][2]={{6,4},{2,2},{1,1}};
    constexpr float sideways[3]={4,2,1};
    const float cap=objectForwardScale*directional[pose][forwardState>0?0:1]*animationForwardScale;
    float f=cap*curve(forwardState)*transientScale;
    float s=sideways[pose]*curve(strafeState)*transientScale;
    if(walk && pose==0) {f*=0.3333333432674408f;s*=0.3333333432674408f;}
    const float magnitude=std::sqrt(f*f+s*s);
    if(magnitude>cap && magnitude>0){const float scale=cap/magnitude;f*=scale;s*=scale;}
    return {f,s};
}
simd::float3 SoldierMotion::worldVelocity(simd::float3 forward,simd::float3 right,unsigned pose,bool walk,
    float objectScale,float animationScale,float transientScale) const {
#pragma STDC FP_CONTRACT OFF
    if(pose>2||!std::isfinite(objectScale)||!std::isfinite(animationScale)||!std::isfinite(transientScale)
        ||objectScale<0||animationScale<0)
        throw std::invalid_argument("Unsupported soldier world velocity parameters");
    for(unsigned i=0;i<3;++i)if(!std::isfinite(forward[i])||!std::isfinite(right[i]))
        throw std::invalid_argument("Invalid soldier movement basis");
    constexpr float directional[3][2]={{6,4},{2,2},{1,1}},sideways[3]={4,2,1};
    float cap=objectScale*directional[pose][forwardState>0?0:1]*animationScale;
    float f=cap*curve(forwardState)*transientScale,s=sideways[pose]*curve(strafeState)*transientScale;
    if(walk&&pose==0){f*=0.3333333432674408f;s*=0.3333333432674408f;}
    simd::float3 result;
    for(unsigned i=0;i<3;++i){float a=forward[i]*f,b=right[i]*s;result[i]=a+b;}
    float nn=std::fma(result.x,result.x,result.y*result.y);nn=std::fma(result.z,result.z,nn);
    if(nn>cap*cap){float length=float(std::sqrt(double(nn))),scale=cap/length;result*=scale;}
    return result;
}
}
