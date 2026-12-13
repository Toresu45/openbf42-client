// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_object.hpp"
#include "soldier_template_geometry.hpp"
#include <cmath>
#include <stdexcept>
namespace bf {
namespace {
void finite(simd::float3 p){if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z))throw std::invalid_argument("Nonfinite object contact");}
float squared(simd::float3 p){float y=p.y*p.y;return std::fma(p.z,p.z,std::fma(p.x,p.x,y));}
}
ObjectResponseShares objectMassResponseShares(float a,float b,float fraction) {
    if(!std::isfinite(a)||!std::isfinite(b)||!std::isfinite(fraction)||a<=0||b<=0||!std::isfinite(a+b))throw std::invalid_argument("Unsupported response masses/fraction");
    float first=b/(a+b),second=-(1.0f-first);
    if(first>0.949999988079071f){first=1;second=0;}
    else if(first<0.05000000074505806f){first=0;second=1;} // Original positive sign.
    return {first*fraction,second*fraction};
}
template<class Points>
static unsigned visitObjectPoints(const Points& points,unsigned pointCount,bool soldier,bool projectile,const SoldierObjectSweep& s,
    const SoldierObjectCalls& calls) {
    finite(s.objectPosition);finite(s.rootPosition);finite(s.firstLinearVelocity);finite(s.secondLinearVelocity);
    for(unsigned i=0;i<3;++i)finite(s.rotation.columns[i]);
    if(!std::isfinite(s.dt)||s.dt<0||!std::isfinite(s.shares.first)||!std::isfinite(s.shares.second))throw std::invalid_argument("Invalid object sweep timestep/shares");
    if(!calls.query||!calls.firstTangentSpeed||!calls.secondTangentSpeed||!calls.firstPosition||!calls.secondPosition||
        !calls.firstCollision||!calls.secondCollision||(s.firstHasOwnNode&&s.shares.first!=0&&!calls.firstImpulse)||
        (s.secondHasOwnNode&&s.shares.second!=0&&!calls.secondImpulse))throw std::invalid_argument("Missing object collision operation");
    // 0x3c2c4..0x3c458: relative linear motion plus child-to-root offset.
    simd::float3 displacement;
    for(unsigned i=0;i<3;++i){float velocity=s.firstLinearVelocity[i]-s.secondLinearVelocity[i];float motion=velocity*s.dt;float offset=s.objectPosition[i]-s.rootPosition[i];displacement[i]=motion+offset;}
    const auto origin=s.objectPosition-displacement;uint32_t material=1;unsigned accepted=0;
    for(unsigned vertex=0;vertex<pointCount;++vertex) {
        const auto& point=points[vertex];simd::float3 direction;
        for(unsigned i=0;i<3;++i) {
            float value=s.rotation.columns[1][i]*point.position.y;
            value=std::fma(s.rotation.columns[0][i],point.position.x,value);
            value=std::fma(s.rotation.columns[2][i],point.position.z,value);
            direction[i]=value+displacement[i];
        }
        auto hit=calls.query(origin,direction,material);if(!hit)continue;
        material=hit->material;finite(hit->worldPoint);finite(hit->normal);
        // ResponsePhysics 0x3c5d8..0x3c5e8: projectile sources reject material90.
        if(projectile&&material==90)continue;
        if(!std::isfinite(hit->normalDistance)||!std::isfinite(hit->segmentDistance))throw std::invalid_argument("Nonfinite object contact distance");
        // Query target first, then source, at the returned world point.
        auto second=calls.secondTangentSpeed(hit->worldPoint);auto first=calls.firstTangentSpeed(hit->worldPoint);
        finite(first);finite(second);auto velocity=first-second;
        auto contact=[&](simd::float3 position,simd::float3 v,simd::float3 n,uint32_t a,uint32_t b,float depth) {
            finite(position);return ObjectContact{vertex,hit->worldPoint,hit->worldPoint-position,v,n,a,b,depth};
        };
        if(squared(velocity)>0.10000000149011612f) {
            if(!calls.firstCollision(contact(calls.firstPosition(),velocity,hit->normal,point.material,material,hit->normalDistance)))continue;
            if(!calls.secondCollision(contact(calls.secondPosition(),-velocity,hit->normal,material,point.material,hit->normalDistance)))continue;
        }
        auto normal=hit->normal;float distance=hit->normalDistance;
        if(soldier&&vertex!=0) {
            // 0x3c834..0x3c914. Notifications already saw the geometry normal.
            normal=origin-hit->worldPoint;
            float vertical=normal.y+displacement.y;
            if(std::fabs(vertical)<0.6499999761581421f)normal.y=0;
            else distance=hit->segmentDistance;
            float length2=squared(normal);constexpr float epsilon=1.1920928955078125e-7f;
            if(std::fabs(length2-1.0f)>=epsilon) {
                if(std::fabs(length2)<epsilon)normal={0,0,0};
                else {float factor=1.0f/float(std::sqrt(double(length2)));normal*=factor;}
            }
        }
        if(s.firstHasOwnNode&&s.shares.first!=0)
            calls.firstImpulse(contact(calls.firstPosition(),velocity*s.shares.first,normal,point.material,material,distance*s.shares.first));
        if(s.secondHasOwnNode&&s.shares.second!=0)
            calls.secondImpulse(contact(calls.secondPosition(),velocity*s.shares.second,normal,point.material,material,distance*s.shares.second));
        ++accepted;
    }
    return accepted;
}
SoldierPairSeparation soldierPairSeparation(const SoldierPairBody& first,const SoldierPairBody& second){
    // ResponsePhysics::checkObjectVsObject 0x3b9cc..0x3bec8. The geometry
    // getter reads the template's box for BOTH Y intervals, even in prone.
    const auto& box=originalSoldierTemplateGeometry().bounds;
    const auto a=first.position,b=second.position;
    if(a.y+box.minimum.y>b.y+box.maximum.y||a.y+box.maximum.y<b.y+box.minimum.y)return {};
    const simd::float3 delta=b-a;
    const float square=squared(delta);
    if(square>1.f)return {};
    const float distance=float(std::sqrt(double(square)));
    const simd::float3 direction=distance<.01f?simd::float3{0,0,1}:delta*(1.f/distance);
    simd::float3 correction=direction*(1.f-distance);
    correction.y=0; // Drop Y only after measuring and normalizing in 3D.
    // Object +0x50 is the parent. A seated soldier stays with its seat;
    // the unattached actor receives the whole correction.
    if(first.mounted)return second.mounted?SoldierPairSeparation{}:SoldierPairSeparation{{},correction};
    if(second.mounted)return {-correction,{}};
    const float minimum=.9f*float(std::sqrt(double(squared(correction))));
    const auto along=[&](simd::float3 v){
        return std::fma(v.z,correction.z,std::fma(v.x,correction.x,v.y*correction.y));
    };
    const float w1=std::max(std::abs(along(first.velocity)),minimum);
    const float w2=std::max(std::abs(along(second.velocity)),minimum);
    if(w1==0&&w2==0)return {};
    const float share=w1/(w1+w2);
    return {-(correction*share),correction*(1.f-share)};
}
unsigned visitSoldierObjectContacts(const SoldierCollisionPoints& body,const SoldierObjectSweep& sweep,const SoldierObjectCalls& calls) {
    return visitObjectPoints(body.points(),body.points().size(),true,false,sweep,calls);
}
unsigned visitSoldierObjectContacts(const std::vector<CollisionVertex>& points,const SoldierObjectSweep& sweep,const SoldierObjectCalls& calls){
    const size_t count=points.size();
    return visitObjectPoints(points,count<=3&&count!=0?1:count,true,false,sweep,calls);
}
unsigned visitVehicleObjectContacts(const std::vector<CollisionVertex>& points,const SoldierObjectSweep& sweep,const SoldierObjectCalls& calls,bool projectile) {
    // Ordinary vehicle source: no BFSoldier normal rewrite at 0x3c834.
    // 0x3c460..0x3c470 applies the same one-point rule for small meshes.
    unsigned count=points.size();if(count>0&&count<=3)count=1;
    return visitObjectPoints(points,count,false,projectile,sweep,calls);
}

}
