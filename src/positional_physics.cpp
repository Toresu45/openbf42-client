// SPDX-License-Identifier: GPL-3.0-or-later
#include "positional_physics.hpp"
#include <cmath>
#include <stdexcept>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
bool finite(simd::float3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
float magnitudeSquared(simd::float3 v){float y=v.y*v.y;float xy=std::fma(v.x,v.x,y);return std::fma(v.z,v.z,xy);}
}
simd::float3 rootTangentSpeed(simd::float3 point,simd::float3 position,
    simd::float3 linear,simd::float3 angular) {
    auto arm=point-position;
    float x=angular.z*arm.y,y=angular.x*arm.z,z=angular.y*arm.x;
    simd::float3 rotation={std::fma(angular.y,arm.z,-x),std::fma(angular.z,arm.x,-y),std::fma(angular.x,arm.y,-z)};
    return rotation+linear; // Separate additions after the fused cross product.
}
void PositionalPhysics::addFriction(simd::float3 point,simd::float3 contribution) {
    // 0x36f80..0x37090. Offset +0x64 is a sample count, not mass.
    const float reciprocal=1.0f/(frictionCount+1.0f);
    for(unsigned i=0;i<3;++i){float old=friction[i]*frictionCount;friction[i]=(old+contribution[i])*reciprocal;}
    auto arm=point-position;
    float x=arm.z*contribution.y,y=arm.x*contribution.z,z=arm.y*contribution.x;
    simd::float3 torque={std::fma(arm.y,contribution.z,-x),std::fma(arm.z,contribution.x,-y),std::fma(arm.x,contribution.y,-z)};
    for(unsigned i=0;i<3;++i){float old=rotationalFriction[i]*frictionCount;rotationalFriction[i]=(old+torque[i])*reciprocal;}
    frictionCount+=1.0f;
}
void PositionalPhysics::updatePosition(float dt){updatePosition(dt,{});}
void PositionalPhysics::updatePosition(float dt,const std::function<void(simd::float3)>& setPosition) {
    // Native caller validation; not part of the recovered function.
    if(!std::isfinite(dt)||dt<0)throw std::invalid_argument("Invalid positional timestep");
    // 0x352a8..0x354d4: original sanitization and asymmetric limits.
    if(!finite(acceleration))acceleration={0,0,0};
    if(!finite(friction))friction={0,0,0};
    const float magnitude=magnitudeSquared(acceleration);
    if(magnitude>1000000.0f)acceleration*=1000.0f/std::sqrt(magnitude);
    if(magnitudeSquared(friction)>62500.0f)friction={0,0,0};
    if(!finite(acceleration))acceleration={0,0,0};
    if(!finite(friction))friction={0,0,0};
    // 0x354d8..0x355b4: two separately rounded velocity additions.
    for(unsigned i=0;i<3;++i){float a=acceleration[i]*dt,f=friction[i]*dt;float first=velocity[i]+a;velocity[i]=first+f;float delta=velocity[i]*dt;position[i]=position[i]+delta;}
    if(setPosition)setPosition(position); // 0x355a4..0x355b4, before clearing forces.
    acceleration={0,0,0};friction={0,0,0}; // 0x355b8..0x355d4
}
void PositionalPhysics::finishRotationalFriction() {
    // Only the clearing tail at 0x36034..0x36040; not a rotational solver.
    rotationalFriction={0,0,0};frictionCount=0;
}
void PositionalPhysics::queueGravity(float gravity,float modifier) {
    // updatePhysics tail, 0x36658..0x36664: queued after positional/rotational updates.
    acceleration.y=std::fma(modifier,gravity,acceleration.y);
}
void PositionalPhysics::applySimpleDrag(simd::float3 wind,float radius,float multiplier,float drag,float mass) {
    if(!finite(wind)||!std::isfinite(radius)||!std::isfinite(multiplier)||!std::isfinite(drag)||!std::isfinite(mass)||mass<=0)
        throw std::invalid_argument("Invalid simple drag inputs");
    const float reciprocal=1.0f/mass;
    for(unsigned i=0;i<3;++i) {
        float relative=velocity[i]*multiplier;relative-=wind[i];
        float force=relative*3.140000104904175f;
        force*=radius;force*=radius;force*=drag;force*=reciprocal;
        acceleration[i]-=force;
    }
}
void PositionalPhysics::applyAdvancedDrag(simd::float3 wind,simd::float3x3 rotation,
    simd::float3 minimum,simd::float3 maximum,float immersion,float drag,float mass) {
    auto size=maximum-minimum;
    if(!finite(wind)||
       !std::isfinite(immersion)||immersion<0||!std::isfinite(drag)||!std::isfinite(mass)||mass<=0)
        throw std::invalid_argument("Invalid advanced drag inputs");
    float fraction=std::min(immersion/size.y,1.0f);
    float waterPart=25.0f*fraction,airPart=1.0f-fraction,multiplier=waterPart+airPart;
    float xy=3.140000104904175f*size.x;xy=.25f*xy;
    float yz=3.140000104904175f*size.y;yz=.25f*yz;
    simd::float3 areas={yz*size.z,xy*size.z,xy*size.y}; // Right, up, forward.
    auto relative=velocity*multiplier-wind;
    float length=float(std::sqrt(double(magnitudeSquared(relative))));
    float coefficient=-1.0f*drag;coefficient*=length;coefficient/=mass;
    simd::float3 total={0,0,0};
    for(unsigned i=0;i<3;++i) {
        auto axis=rotation.columns[i];if(!finite(axis))throw std::invalid_argument("Invalid drag basis");
        float nn=magnitudeSquared(axis);simd::float3 projection={0,0,0};
        if(nn!=0) {
            float dot=relative.y*axis.y;dot=std::fma(relative.x,axis.x,dot);dot=std::fma(relative.z,axis.z,dot);
            projection=axis*(dot/nn);
        }
        float scale=coefficient*areas[i];total+=projection*scale;
    }
    acceleration+=total;
}
void originalPointPhysicsStep(PositionalPhysics& body,float dt,float gravity,float gravityModifier) {
    if(!std::isfinite(dt)||dt<0)throw std::invalid_argument("Invalid point physics timestep");
    const float step=.25f*dt;
    // 0x38164: four sequential single-precision steps, no fused position or
    // velocity multiply-add; 0x384c8 queues gravity only after integration.
    for(unsigned part=0;part<4;++part)for(unsigned axis=0;axis<3;++axis){
        float dv=body.acceleration[axis]*step;body.velocity[axis]+=dv;
        float dx=body.velocity[axis]*step;body.position[axis]+=dx;
    }
    body.acceleration={0,0,0};body.queueGravity(gravity,gravityModifier);
}
void originalPointPhysicsStep(PositionalPhysics& body,float dt,float gravity,float gravityModifier,
    simd::float3 wind,float drag,float mass,float radius,float underwater) {
    if(!std::isfinite(drag))throw std::invalid_argument("Invalid point drag");
    if(drag>0){
        if(!finite(wind)||!std::isfinite(radius)||radius<=0||!std::isfinite(mass)||mass<9.999999747378752e-6f||!std::isfinite(underwater))
            throw std::invalid_argument("Unresolved point drag inputs");
        // 0x38464..3849c: only the upper immersion clamp, followed by a
        // fused water/air multiplier. Do not substitute ordinary-body drag.
        float fraction=underwater/radius;if(fraction>1)fraction=1;
        float air=1-fraction,multiplier=std::fma(25.f,fraction,air),reciprocal=1.f/mass;
        // 0x38068..38140 uses pi=0x40490fdb (ordinary PhysicsNode uses3.14).
        // Every multiply and final subtraction is separately rounded.
        for(unsigned axis=0;axis<3;++axis){
            float relative=body.velocity[axis]*multiplier;relative-=wind[axis];
            float force=relative*3.1415927410125732f;force*=radius;force*=radius;force*=drag;force*=reciprocal;
            body.acceleration[axis]-=force;
        }
    }
    originalPointPhysicsStep(body,dt,gravity,gravityModifier);
}
}
