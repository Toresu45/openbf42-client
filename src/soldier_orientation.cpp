// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_orientation.hpp"
#include "binary.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
using V3=simd::float3;
void finite(V3 v){demand(std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z),"Invalid soldier orientation vector");}
V3 cross(V3 a,V3 b) {
    float x=a.z*b.y,y=a.x*b.z,z=a.y*b.x;
    return {std::fma(a.y,b.z,-x),std::fma(a.z,b.x,-y),std::fma(a.x,b.y,-z)};
}
// BaseVector3::normalize 0x7fd444. False represents original -20001.
bool normalize(V3& v) {
    float nn=std::fma(v.x,v.x,v.y*v.y);nn=std::fma(v.z,v.z,nn);
    constexpr float epsilon=1.1920928955078125e-7f;
    if(std::abs(nn-1.0f)<epsilon)return true;
    if(std::abs(nn)<epsilon){v={0,0,0};return false;}
    float length=float(std::sqrt(double(nn))),scale=1.0f/length;
    v*=scale;return true;
}
V3 approach(V3 current,V3 target,float factor) {
    finite(target);
    for(unsigned i=0;i<3;++i){float difference=target[i]-current[i];float increment=difference*factor;current[i]+=increment;}
    return current;
}
}
simd::float3x3 advanceAliveSoldierOrientation(simd::float3x3 m,uint32_t flags,bool terrain,V3 support,
    const std::function<V3()>& terrainNormal) {
    for(unsigned i=0;i<3;++i)finite(m.columns[i]);
    auto& right=m.columns[0];auto& up=m.columns[1];auto& forward=m.columns[2];
    if(flags&0x40) {
        if(terrain){demand(bool(terrainNormal),"Missing prone terrain normal query");up=approach(up,terrainNormal(),.1f);}
        else {finite(support);up=support.y<.3f?V3{0,1,0}:approach(up,support,.1f);}
    } else up=up.y>.1f?approach(up,V3{0,1,0},.5f):V3{0,1,0};
    // The retail function writes the partially changed matrix on failure.
    // Do not silently replace a degenerate basis with an identity matrix.
    if(!normalize(up)||!normalize(forward))return m;
    right=cross(up,forward);if(!normalize(right))return m;
    forward=cross(right,up);normalize(forward);
    up=cross(forward,right);normalize(up);return m;
}
simd::float3x3 advanceDeadSoldierOrientation(simd::float3x3 m,V3 support) {
    // BFSoldier::handleUpdate0xd64cc..0xd65d0, after the ordinary orientation pass.
    auto& right=m.columns[0];auto& up=m.columns[1];auto& forward=m.columns[2];
    up=approach(up,support,.699999988079071f);
    if(!normalize(up)||!normalize(forward))return m;
    right=cross(up,forward);if(!normalize(right))return m;
    forward=cross(right,up);normalize(forward);up=cross(forward,right);normalize(up);return m;
}

simd::float3x3 alignDeadSoldierToVelocity(simd::float3x3 m,V3 velocity,bool backward) {
    // This inline length is non-fused (0xd6724..0xd673c), unlike normalize.
    float x=velocity.x*velocity.x,y=velocity.y*velocity.y,z=velocity.z*velocity.z;
    float square=z+(x+y);demand(square>64,"Dead velocity alignment requires the original speed gate");
    velocity*=1.f/float(std::sqrt(double(square)));
    auto& right=m.columns[0];auto& up=m.columns[1];auto& forward=m.columns[2];
    forward=backward?-velocity:velocity;
    if(!normalize(up)||!normalize(forward))return m;
    right=cross(up,forward);if(!normalize(right))return m;
    forward=cross(right,up);normalize(forward);up=cross(forward,right);normalize(up);return m;
}

}
