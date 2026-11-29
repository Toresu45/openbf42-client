// SPDX-License-Identifier: GPL-3.0-or-later
#include "object_selection.hpp"
#include "binary.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
float squared(simd::float3 v){float y=v.y*v.y;return std::fma(v.z,v.z,std::fma(v.x,v.x,y));}
bool inactive(const CollisionRootState& r){return !r.hasNode||!r.mobile||r.sleeping;}
float expansion(const CollisionRootState& r,float dt){if(!r.hasNode)return 0;float timed=dt*squared(r.velocity);return .25f*timed;}
}
bool acceptsCollisionCandidateFlags(uint32_t flags){return (flags&collisionCandidateFlags)==collisionCandidateFlags;}
bool acceptsPointObjectPair(const CollisionObjectState& a,const CollisionObjectState& b) {
    return a.identity!=b.identity&&a.identity!=b.root.identity&&!(a.groups&b.groups)&&!(b.flags&1);
}
std::optional<CollisionCandidateRequest> collisionCandidateRequest(simd::float3 position,
    float radius,std::optional<simd::float3> velocity,float dt,bool pointResponse) {
    if(!velocity)return {};
    auto displacement=*velocity*dt;
    if(pointResponse)return CollisionCandidateRequest{CollisionCandidateRequest::Kind::Segment,position-displacement,displacement,0};
    float padding=std::fma(squared(displacement),.25f,1.0f);
    return CollisionCandidateRequest{CollisionCandidateRequest::Kind::Sphere,position-displacement*.5f,{0,0,0},radius+padding};
}
unsigned dispatchObjectPair(const CollisionObjectState& a,const CollisionObjectState& b,
    float dt,uint32_t stamp,const ObjectPairCalls& calls) {
    // 0x3f818..0x3fc80. Shared group bits EXCLUDE a pair.
    if(a.identity==b.identity||a.root.identity==b.root.identity)return 0;
    if(inactive(a.root)&&inactive(b.root))return 0;
    if((b.flags&1)||b.checkedStamp==stamp||(a.groups&b.groups))return 0;
    if(a.identity!=a.root.identity&&b.identity!=b.root.identity)return 0;
    if(a.radius<.449999988079071f&&b.radius<.449999988079071f)return 0;
    float radius=a.radius+expansion(a.root,dt);radius+=b.radius;radius+=expansion(b.root,dt);
    if(squared(b.position-a.position)>radius*radius)return 0;
    demand(bool(calls.selectVertices)&&bool(calls.check),"Missing object pair operations");
    auto first=calls.selectVertices(PairSide::Source,0);
    auto second=calls.selectVertices(PairSide::Target,0);
    if(first&&second&&first()<=3&&second()<=3)return 0;
    auto check=[&](PairSide side,float fraction){calls.check(side,dt,fraction);};
    if(b.staticResponse){check(PairSide::Source,1);return 1;}
    if(a.staticResponse){check(PairSide::Target,1);return 1;}
    if(a.root.radius<b.root.radius) {
        if(a.root.radius>.25f*b.root.radius&&!a.root.soldier&&!b.root.soldier) {
            check(PairSide::Source,.5f);check(PairSide::Target,.5f);return 2;
        }
        check(b.root.soldier?PairSide::Target:PairSide::Source,1);
    } else {
        if(b.root.radius>.25f*a.root.radius&&!a.root.soldier&&!b.root.soldier) {
            check(PairSide::Target,.5f);check(PairSide::Source,.5f);return 2;
        }
        check(a.root.soldier?PairSide::Source:PairSide::Target,1);
    }
    return 1;
}
}
