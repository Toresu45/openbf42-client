// SPDX-License-Identifier: GPL-3.0-or-later
#include "explosion.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
float dot(V3 a,V3 b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
float nonfusedSquared(V3 a){float x=a.x*a.x,y=a.y*a.y,z=a.z*a.z;return z+(x+y);}
V3 normalized(V3 a,float square,float length) {
    constexpr float e=std::numeric_limits<float>::epsilon();
    if(std::fabs(square-1)<e)return a;
    if(std::fabs(square)<e)return {0,0,0};
    return a*(1.f/length);
}
V3 normalized(V3 a){float square=dot(a,a);return normalized(a,square,float(std::sqrt(double(square))));}
}
CollisionCandidateRequest explosionSphereRequest(const ExplosionParameters& p) {
    return {CollisionCandidateRequest::Kind::Sphere,p.position,V3{0,0,0},p.radius,0x02000000};
}
SoldierExplosionAnimation originalSoldierExplosionAnimation(double now,double requested,
    bool mounted,uint16_t support,bool excluded,V3 velocity,V3 forward,bool dead) {
    if(mounted||(!dead&&now-requested>=.2)||(support&0x10)||excluded)return SoldierExplosionAnimation::None;
    float square=nonfusedSquared(velocity);
    if(square<=64)return SoldierExplosionAnimation::None;
    velocity=normalized(velocity,square,float(std::sqrt(double(square))));
    return dot(velocity,forward)>0?SoldierExplosionAnimation::Forward:SoldierExplosionAnimation::Backward;
}
ExplosionEffect originalExplosionOnObject(const ExplosionParameters& p,const ExplosionTarget& t,
    float materialModifier,const std::function<float(float)>& calcDamage,const std::function<V3(V3)>& terrainNormal) {
    ExplosionEffect out;out.point=p.position;
    float exposure=t.soldier?t.soldier->exposure:1;
    if((t.soldier&&exposure==0)||!t.hasArmor||t.excludedArmor)return out;
    demand(p.radius>=0&&std::isfinite(p.radius),"Invalid original explosion radius");
    V3 delta=t.world.columns[3].xyz-p.position;delta.y*=p.yModifier;
    // Unlike the normalization helpers, the distance computation is NOT fused.
    float square=nonfusedSquared(delta),distance=float(std::sqrt(double(square)));
    // 3fdba8..3fdbac rejects distance >= radius, including zero at the
    // exact centre. Authored smoke projectiles legitimately have radius0.
    // No damage/force callback consumes the reciprocal on this branch.
    if(distance>=p.radius)return out;
    demand(bool(calcDamage),"Missing original explosion damage policy");
    float inverseRadius=1.f/p.radius;
    float falloff=std::clamp(inverseRadius*(p.radius-distance),0.f,1.f);
    float rawDamage=exposure*(materialModifier*(p.damage*falloff));
    out.damage=calcDamage(rawDamage);if(out.damage<=0)return out;
    out.queueDamage=true;
    if(!t.rootHasPhysics)return out;
    float magnitude=exposure*(inverseRadius*(p.force*t.forceModifier));
    if(t.soldier) {
        if(t.soldier->underWater!=0)magnitude*=.1f;
        magnitude*=out.damage/rawDamage;
    }
    if(magnitude>t.forceMaximum)magnitude=t.forceMaximum;
    V3 direction;
    if(double(distance)<.001) {
        demand(bool(terrainNormal),"Missing original near-centre blast terrain normal");
        direction=terrainNormal(p.position);
    }else {
        auto right=t.world.columns[0].xyz,up=t.world.columns[1].xyz,forward=t.world.columns[2].xyz;
        float y=dot(delta,up),x=dot(delta,right),z=dot(delta,forward);
        // Strict > comparisons make right win complete ties, forward beat up
        // when their magnitudes tie above right, and up require sole maximum.
        if(std::fabs(y)>std::fabs(x)&&std::fabs(y)>std::fabs(z))direction=y<0?-up:up;
        else if(std::fabs(z)>std::fabs(x))direction=z<0?-forward:forward;
        else direction=x<0?-right:right;
        direction=normalized(direction);delta=normalized(delta,square,distance);
        if(t.soldier) {
            float fraction=distance/p.radius;
            if(fraction>t.soldier->forceRadiusFraction)magnitude=0;
            else delta.y=t.soldier->verticalForceFactor*(1.f-fraction);
        }
        direction+=delta;
    }
    out.acceleration=normalized(direction)*magnitude;out.applyAcceleration=true;
    V3 toward=p.position-t.world.columns[3].xyz;
    float pointSquare=nonfusedSquared(toward);
    if(pointSquare>t.boundingRadius*t.boundingRadius) {
        float inverseLength=1.f/float(std::sqrt(double(pointSquare)));
        // Assembly multiplies radius before reciprocal length for each axis.
        out.point=t.world.columns[3].xyz+(toward*t.boundingRadius)*inverseLength;
    }
    return out;
}
float originalSoldierExplosionExposure(unsigned pose,V3 soldier,V3 explosion,const ExplosionExposureQueries& q) {
    demand(pose<=2,"Unknown original blast soldier pose");
    demand(bool(q.objectBlocked)&&bool(q.terrainBlocked),"Original blast exposure queries unavailable");
    static const std::array<V3,3> prone={V3{0,-.7f,0},V3{-.5f,-.7f,0},V3{.5f,-.7f,0}};
    static const std::array<V3,9> upright={V3{0,-.1f,0},V3{0,-.3f,0},V3{0,-.7f,0},
        V3{-.2f,-.1f,0},V3{-.2f,-.3f,0},V3{-.2f,-.7f,0},
        V3{.2f,-.1f,0},V3{.2f,-.3f,0},V3{.2f,-.7f,0}};
    unsigned visible=0,count=pose==2?3:9;
    for(unsigned i=0;i<count;++i) {
        auto point=soldier+(pose==2?prone[i]:upright[i]);auto direction=point-explosion;
        if(q.objectBlocked(explosion,direction))continue;
        auto start=explosion;
        if(direction.y<0){start+=direction;direction=-direction;}
        if(!q.terrainBlocked(start,direction))++visible;
    }
    // Deliberately 18 for standing despite there being only nine samples.
    return float(visible)/float(pose==2?3:pose==1?9:18);
}
void ExplosionDamageQueue::enqueue(ExplosionDamageRecord r){records_[writing_].push_back(r);}
size_t ExplosionDamageQueue::pending()const{return records_[0].size()+records_[1].size();}
void ExplosionDamageQueue::drain(const std::function<void(const ExplosionDamageRecord&)>& deliver) {
    demand(!draining_&&bool(deliver),"Invalid explosion queue drain");
    auto reading=writing_;writing_=1-writing_;draining_=true;
    try {for(const auto& r:records_[reading])deliver(r);}
    catch(...){draining_=false;throw;}
    records_[reading].clear();draining_=false;
}
}
