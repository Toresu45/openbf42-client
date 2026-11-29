// SPDX-License-Identifier: GPL-3.0-or-later
#include "network_soldier150.hpp"
#include "soldier_preview.hpp"
#include "free_camera_networkable.hpp"
#include "skeletal_animation.hpp"
#include <cmath>
#include <stdexcept>
namespace bf::net {
namespace {
// BitStream::readUnsigned(0,max), PPC 28f6ec. slw at width 32 yields zero.
uint32_t bounded(NetworkBitReader& bits,uint32_t maximum){
    unsigned width=0;
    while(((uint64_t(1)<<width)-1)<uint32_t(maximum+1))++width;
    return bits.readUnsigned(width);
}
float look(NetworkBitReader& bits,const std::optional<float>& limit){
    if(!limit||!std::isfinite(*limit)||*limit<0)throw std::runtime_error("Soldier look update needs its template limits");
    return readNetworkSignedNormalized(bits,16)*limit.value();
}
}
SoldierUpdate150 readSoldierNetworkUpdate150(NetworkBitReader& source,const SoldierWireContext150& context){
    auto bits=source;SoldierUpdate150 u;
    u.mask=uint16_t(bits.readUnsigned(14));u.onMovingObject=bits.readBool();
    const auto& baseline=context.baseline;
    const auto vector=[&](const std::array<float,3>& origin,float precision){
        const auto value=readNetworkCompressedVector(bits,origin,precision);
        for(float axis:value)if(!std::isfinite(axis))throw std::runtime_error("Invalid soldier network vector");
        return value;
    };
    if(u.mask&1)u.position=vector(baseline?baseline->position:context.origin,.001f);
    if(u.mask&4)u.rotation=readNetworkUnitQuaternion(bits,context.fullPrecision?32:16);
    const std::array<float,3> zero{};
    if(u.mask&2)u.velocity=vector(baseline?baseline->velocity:zero,.001f);
    if(u.mask&0x200)u.acceleration=vector(baseline?baseline->acceleration:zero,.0001f);
    if(u.mask&0x400)u.friction=vector(baseline?baseline->friction:zero,.0001f);
    if(u.mask&8)u.horizontalLook=look(bits,context.horizontalLookLimit);
    if(u.mask&0x10)u.verticalLook=look(bits,context.verticalLookLimit);
    if(u.mask&0x60){
        if(!context.animationStateCount)throw std::runtime_error("Soldier update needs its shared animation state machine");
        if(u.mask&0x20)u.lowerState=bounded(bits,*context.animationStateCount-1);
        if(u.mask&0x40)u.upperState=bounded(bits,*context.animationStateCount-1);
    }
    if(u.mask&0x1000)u.motionBytes=uint16_t(bits.readUnsigned(16));
    if((u.mask&0x80)&&context.maximumHitpoints)u.hitpoints=bounded(bits,*context.maximumHitpoints);
    if(u.mask&0x100)u.field3c8=bits.readUnsigned(32);
    if(u.mask&0x800)u.stateBits=uint16_t(bits.readUnsigned(15));
    if(u.mask&0x2000)u.itemFlag=bits.readBool();
    source=bits;return u;
}
SoldierMotionReceiver150::SoldierMotionReceiver150(SoldierPreview& soldier):soldier_(soldier){
    const auto& f=soldier_.state();auto& s=samples_.front();
    const auto& pose=f.object.parent?f.object.relativeTransform():f.object.worldTransform();
    const auto xyz=[](simd::float3 v)->std::array<float,3>{return {v.x,v.y,v.z};};
    s.vectors={xyz(pose.columns[3].xyz),xyz(f.physics.velocity),xyz(f.physics.acceleration),xyz(f.physics.friction)};
    const auto q=originalFreeCameraNetworkQuaternion(pose);
    s.rotation={q.x,q.y,q.z,q.w};
}
void SoldierMotionReceiver150::receive(NetworkBitReader& source,const SoldierWireContext150& context,float time,bool initial,
        uint8_t* managerMovingObjectFlag){
    auto bits=source;
    const auto u=readSoldierNetworkUpdate150(bits,context);
    if(bits.remainingBits()||!std::isfinite(time))throw std::runtime_error("Invalid soldier motion component length or timestamp");
    if(u.mask&~0x607)throw std::runtime_error("Soldier update requires its animation, inventory or armor owner");
    if(u.mask&0x200){
        if(!managerMovingObjectFlag)throw std::runtime_error("Soldier acceleration update needs the NetworkManager moving-object flag");
        *managerMovingObjectFlag=uint8_t(u.onMovingObject);
    }
    initial=(initial&&!u.onMovingObject)||count_==0;
    if(initial){count_=0;newest_=0;}
    else{
        const size_t previous=newest_;newest_=(newest_+1)&15;
        samples_[newest_]=samples_[previous];
    }
    count_=std::min<size_t>(16,count_+1);
    auto& s=samples_[newest_];s.timestamp=time;
    if(u.position)s.vectors.position=*u.position;
    if(u.rotation)s.rotation=*u.rotation;
    if(u.velocity)s.vectors.velocity=*u.velocity;
    if(u.acceleration)s.vectors.acceleration=*u.acceleration;
    if(u.friction)s.vectors.friction=*u.friction;
    if(initial||u.onMovingObject)applySoldierNetworkMotion150(soldier_.collisionFrame(),u,s.vectors.position,s.rotation);
    source=bits;
}
void applySoldierNetworkMotion150(RootSoldierFrame& frame,const SoldierUpdate150& update,
        const std::array<float,3>& position,const std::array<float,4>& rotation){
    const auto vec=[](const std::array<float,3>& v)->simd::float3{return {v[0],v[1],v[2]};};
    if(!frame.object.parent){
        auto world=skeletonQuaternionMatrix(simd::float4{rotation[0],rotation[1],rotation[2],rotation[3]});
        world.columns[3].xyz=vec(position);
        frame.object.setRootAbsoluteTransformation(world);
        frame.physics.position=world.columns[3].xyz;
    }
    if(update.velocity)frame.physics.velocity=vec(*update.velocity);
    if(update.acceleration)frame.physics.acceleration=vec(*update.acceleration);
    if(update.friction)frame.physics.friction=vec(*update.friction);
    frame.physics.rotationalFriction={0,0,0};
    frame.angularVelocity={0,0,0};
    frame.angularAcceleration={0,0,0};
}

}
