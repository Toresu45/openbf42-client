// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_response.hpp"
#include <cmath>
#include <limits>
#include <stdexcept>
namespace bf {
namespace {
void finite(simd::float3 v){for(unsigned i=0;i<3;++i)if(!std::isfinite(v[i]))throw std::invalid_argument("Non-finite contact vector");}
void finite(ContactMaterial m){if(!std::isfinite(m.friction)||!std::isfinite(m.elasticity)||!std::isfinite(m.resistance))throw std::invalid_argument("Non-finite contact material");}
void supported(uint8_t grip){if(grip!=0&&grip!=1)throw std::invalid_argument("Unsupported directional/wheel grip branch");}
float combineCorrection(float old,float next) {
    // impulseOn 0x3a9d0..0x3ac30: same signs retain the larger magnitude;
    // opposite signs add. Contact order is significant.
    if(old==0)return next;
    if(old>0)return next>0?(next>old?next:old):old+next;
    return next<0?(next<old?next:old):old+next;
}
}
SoldierResponse::SoldierResponse(uint8_t grip):permanentGrip(grip){supported(grip);}
void SoldierResponse::considerSupport(simd::float3 normal) {
    finite(normal);
    // 0xdeb40..0xdebb8. Do not average or normalize the chosen normal.
    if(count==0||normal.y>supportNormal.y)supportNormal=normal;
}
void SoldierResponse::accumulate(simd::float3 point,simd::float3 velocity,simd::float3 normal,
                                ContactMaterial a,ContactMaterial b,float penetration) {
    finite(point);finite(velocity);finite(normal);finite(a);finite(b);
    if(!std::isfinite(penetration))throw std::invalid_argument("Non-finite penetration");
    if(count>=uint32_t(std::numeric_limits<int32_t>::max()))throw std::overflow_error("Contact count overflow");
    // 0x3a8e8..0x3a9b0: project NEGATED velocity onto the contact normal.
    float nn=std::fma(normal.x,normal.x,normal.y*normal.y);
    nn=std::fma(normal.z,normal.z,nn);
    simd::float3 normalCorrection={0,0,0};
    if(nn!=0) {
        float dot=std::fma(-velocity.x,normal.x,(-velocity.y)*normal.y);
        dot=std::fma(-velocity.z,normal.z,dot);
        normalCorrection=normal*(dot/nn);
    }
    auto separation=normal*(-penetration);
    for(unsigned i=0;i<3;++i) {
        penetrationCorrection[i]=combineCorrection(penetrationCorrection[i],separation[i]);
        normalVelocityCorrection[i]=combineCorrection(normalVelocityCorrection[i],normalCorrection[i]);
    }
    // impulseOn 0x3ac50..0x3ae28: fused numerator, then single-precision divide.
    const float oldCount=float(count),nextCount=float(count+1);
    for(unsigned i=0;i<3;++i) {
        meanNormal[i]=std::fma(meanNormal[i],oldCount,normal[i])/nextCount;
        meanPoint[i]=std::fma(meanPoint[i],oldCount,point[i])/nextCount;
        meanVelocity[i]=std::fma(meanVelocity[i],oldCount,velocity[i])/nextCount;
    }
    ++count;
    flags=(flags&0x80)|permanentGrip; // Preserve sticking across contacts.
    // 0x3ae4c..0x3af24 overwrites these with the LAST material pair.
    material={contactMaterialAverage(a.friction,b.friction),contactMaterialAverage(a.elasticity,b.elasticity),contactMaterialAverage(a.resistance,b.resistance)};
}
SoldierResponse::ImpulseResult SoldierResponse::solveRootSoldierImpulse(float fps,
    const std::function<void(simd::float3)>& correctPosition,const std::function<void(simd::float3)>& addAcceleration) {
    if(!std::isfinite(fps)||fps<=0)throw std::invalid_argument("Invalid simulation frequency");
    ImpulseResult result;
    // 0x3b408..0x3b4bc: exactly zero separation skips node updates, even
    // when the accumulated normal-velocity correction is nonzero.
    if(penetrationCorrection.x!=0||penetrationCorrection.y!=0||penetrationCorrection.z!=0) {
        result.applied=true;result.positionDelta=penetrationCorrection;
        if(correctPosition)correctPosition(result.positionDelta);
        // Soldier CID branch at 0x3b4d8..0x3b540 removes the torque arm.
        meanPoint={0,0,0};
        const float restitution=1.0f+material.elasticity;
        for(unsigned i=0;i<3;++i) {
            float sampled=normalVelocityCorrection[i]*fps;
            float elastic=sampled*restitution;
            result.accelerationAtBodyOrigin[i]=elastic*0.5f; // 0x3b78c..0x3b7d8
        }
        if(addAcceleration)addAcceleration(result.accelerationAtBodyOrigin);
    }
    // 0x3b874..0x3b89c; contact count and friction inputs persist.
    penetrationCorrection={0,0,0};normalVelocityCorrection={0,0,0};
    return result;
}
SoldierResponse::Result SoldierResponse::frictionResponse(float gravity,float fps,int sleepiness,const FrictionCalls& calls) {
    supported(permanentGrip);Result result;
    // Original early return only clears grip flags, not accumulated vectors.
    if(count==0||permanentGrip==0){flags=0;return result;}
    auto slip=soldierContactSlip(meanVelocity,surfaceSpeed,supportNormal,gravity,fps);
    auto limits=soldierContactLimits(supportNormal.y,material.friction,fps);
    auto correction=limitSoldierContact(-slip,limits,(flags&0x80)!=0);
    flags=uint8_t((flags&0x7f)|(correction.sticking?0x80:0));
    result.applied=true;
    result.frictionAcceleration=correction.deltaVelocity*fps;
    if(calls.friction)calls.friction(result.frictionAcceleration);
    if(material.resistance>0) {
        result.resistanceAcceleration=(-slip)*material.resistance;
        if(calls.resistance)calls.resistance(result.resistanceAcceleration);
    }
    // 0x3e560..0x3e5b4, before the means are cleared.
    float squared=std::fma(meanVelocity.x,meanVelocity.x,meanVelocity.y*meanVelocity.y);
    squared=std::fma(meanVelocity.z,meanVelocity.z,squared);
    result.requestWake=squared>0.10000000149011612f&&sleepiness>=0;
    if(result.requestWake&&calls.wake)calls.wake();
    // 0x3e5b8..0x3e60c. Material parameters and sticking flag persist.
    count=0;surfaceSpeed={0,0,0};supportNormal={0,0,0};
    meanNormal={0,0,0};meanPoint={0,0,0};meanVelocity={0,0,0};
    return result;
}
}
