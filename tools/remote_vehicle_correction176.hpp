// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "network_bitstream.hpp"
#include "object_physics_owner140.hpp"
#include "skeletal_animation.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace bf::vehiclefixture176 {
inline void writeVector(net::NetworkBitWriter& bits,V3 value){
    bits.writeUnsigned(0,2);
    for(unsigned axis=0;axis<3;++axis){
        const float v=value[axis];uint32_t raw;std::memcpy(&raw,&v,sizeof(raw));bits.writeUnsigned(raw,32);
    }
}
inline void writeNormalized(net::NetworkBitWriter& bits,float value,unsigned width){
    demand(width&&width<=32,"Invalid fixture scalar width");
    const auto range=uint32_t((uint64_t(1)<<width)-1);
    const float unit=(1.f+std::clamp(value,-1.f,1.f))*.5f;
    // writeSignedFloat 28fa30 / writeUnsignedFloat 28fb4c: single
    // addition and product, then the saturating unsigned conversion 7a4420.
    const float scaled=unit*float(range);
    bits.writeUnsigned(double(scaled)>=4294967295.0?UINT32_MAX:uint32_t(scaled),width);
}
inline void writeBody(net::NetworkBitWriter& bits,unsigned mask,const M4& transform,const DynamicPhysicsConstruction140& body,bool fullPrecision=true){
    demand(!(mask&~0x3efu),"Vehicle fixture requires physical SimpleObject fields");
    bits.writeUnsigned(mask,11);
    if(mask&2)writeVector(bits,transform.columns[3].xyz);
    if(mask&1){
        const auto q=skeletonMatrixQuaternion(transform);bits.writeBool(q.w<0);
        for(unsigned axis=0;axis<3;++axis)writeNormalized(bits,q[axis],fullPrecision?32:16);
    }
    if(mask&4)writeVector(bits,body.linear.velocity);
    if(mask&0x20)writeVector(bits,body.linear.acceleration);
    if(mask&8)writeVector(bits,body.rotationalSpeed);
    if(mask&0x40)writeVector(bits,body.rotationalAcceleration);
    if(mask&0x100)writeVector(bits,body.linear.friction);
    if(mask&0x200)writeVector(bits,body.linear.rotationalFriction);
    if(mask&0x80)bits.writeBool(body.sleepiness<=0);
}
}
