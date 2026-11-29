// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_spotting.hpp"
#include "projectile_contacts.hpp"
#include <algorithm>
#include <cmath>
#include <unordered_set>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
using V=simd::float3;
float dot(V a,V b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
float magnitude(V v){return float(std::sqrt(double(dot(v,v))));}
void finite(V v){demand(std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z),"Nonfinite original scout query");}
V normalize(V v) {
    const float squared=dot(v,v);constexpr float epsilon=1.1920928955078125e-7f;
    if(std::fabs(squared-1.f)<epsilon)return v;
    if(std::fabs(squared)<epsilon)return {0,0,0};
    return v*(1.f/float(std::sqrt(double(squared))));
}
V cross(V a,V b) {
    return {std::fma(a.y,b.z,-(a.z*b.y)),std::fma(a.z,b.x,-(a.x*b.z)),std::fma(a.x,b.y,-(a.y*b.x))};
}
}
ObjectNode* originalNameTagTarget(const simd::float4x4& camera,float range,const Terrain& terrain,
    CollisionTraversalContext& context,const std::function<void(V,V,GridSegmentResults&)>& gather,
    const ObjectNode* observer,bool* unobstructed) {
    demand(std::isfinite(range)&&range>=0,"Invalid name-tag query range");
    if(unobstructed)*unobstructed=false;
    if(range==0)return nullptr;
    const V origin=camera.columns[3].xyz,forward=camera.columns[2].xyz,delta=forward*range;
    // The retail name-tag ray starts ahead of the eye. Wheel selection excludes
    // the observer explicitly and tests nearby cover from the eye itself.
    const V start=(observer||unobstructed)?origin:origin+forward;
    GridSegmentResults candidates;
    gather(start,delta,candidates);
    if(observer)candidates.erase(std::remove_if(candidates.begin(),candidates.end(),[&](const auto& row){
        return row.object&&row.object->owner && &row.object->owner->root()==observer;
    }),candidates.end());
    const auto hit=originalFlaggedObjectIntersection(start,delta,candidates,context);
    if(!hit&&!unobstructed)return nullptr;
    const auto ground=originalTerrainVectorRay(terrain,origin,start,delta);
    if(!hit){*unobstructed=!ground||magnitude(ground->point-start)>range;return nullptr;}
    if(ground&&magnitude(ground->point-start)<magnitude(hit->point-start))return nullptr;
    return hit->object;
}
std::optional<ScoutCameraPlacement> originalScoutCameraPlacement(
    const simd::float4x4& fireWorld,const ScoutCameraQueries& queries) {
    demand(bool(queries.objects)&&bool(queries.terrain),"Scout camera needs both original vector queries");
    const V origin=fireWorld.columns[3].xyz,forward=fireWorld.columns[2].xyz;
    finite(origin);finite(forward);
    const V ray=forward*10000.f;float distance=10000.f;V selected={0,0,0};
    // 0xebfac: objects start one forward-vector unit ahead. The terrain ray
    // starts at the camera itself and does not query the water surface.
    if(auto hit=queries.objects(origin+forward,ray)){selected=*hit;finite(selected);distance=magnitude(selected-origin);}
    if(auto hit=queries.terrain(origin,ray)){finite(*hit);float next=magnitude(*hit-origin);
        if(next<distance){selected=*hit;distance=next;}}
    if(!(distance<10000.f))return {};
    ScoutCameraPlacement result;result.target=selected;
    V camera=origin;camera.y+=30.f;
    V direction=selected-camera;const float length=magnitude(direction);
    constexpr float epsilon=1.1920928955078125e-7f;
    // 0xec1e4..0xec318: preserve the identity/vertical early branches. The
    // translation is assigned only after the successful basis construction.
    if(length<epsilon)return result;
    direction*=1.f/length;result.world.columns[2].xyz=direction;
    const V up={0,1,0};const float cosine=dot(direction,up);
    if(std::fabs(cosine-1.f)<epsilon||std::fabs(1.f+cosine)<epsilon)return result;
    const V right=normalize(cross(up,direction));
    result.world.columns[0].xyz=right;
    result.world.columns[1].xyz=normalize(cross(direction,right));
    result.world.columns[3].xyz=camera;
    return result;
}
std::optional<FlaggedObjectIntersection> originalFlaggedObjectIntersection(V start,V delta,const GridSegmentResults& roots,
    CollisionTraversalContext& context) {
    finite(start);finite(delta);const float length=magnitude(delta);
    if(length==0)return {};const V direction=delta*(1.f/length);
    std::vector<ObjectNode*> candidates;
    for(const auto& entry:roots) {
        demand(entry.object&&entry.object->owner,"Null scout segment candidate");
        auto* root=entry.object->owner;candidates.push_back(root);
        std::unordered_set<ObjectNode*> seen;seen.insert(root);
        std::function<void(ObjectNode*,unsigned)> append=[&](ObjectNode* node,unsigned depth) {
            if(!node)return;demand(depth<256&&seen.insert(node).second,"Invalid scout object hierarchy");
            if((node->flags&0x200)==0x200)candidates.push_back(node);
            append(node->sibling,depth+1);append(node->child(context),depth+1);
        };
        append(root->sibling,1);append(root->child(context),1);
    }
    std::optional<FlaggedObjectIntersection> selected;float bestSquared=0;
    for(auto* object:candidates) {
        const V relative=start-object->worldPosition();const float squared=dot(relative,relative);
        if(selected) {
            // 0x1a63fc..0x1a6424 reads the live radius twice before predicate.
            const float first=object->boundingRadius(context),second=object->boundingRadius(context);
            if(bestSquared<std::fma(-second,first,squared))continue;
        }
        // ObjectFlagPredicator checks only required bits; no owner, soldier,
        // team, disabled-bit or material90 exclusion is introduced here.
        if((object->flags&0x200)!=0x200)continue;
        auto* geometry=objectQueryGeometry(*object,context);if(!geometry||!geometry->faces)continue;
        const float radius=object->boundingRadius(context);
        const float c=std::fma(-radius,radius,squared),b=2.f*dot(relative,direction);
        const float discriminant=std::fma(b,b,-(4.f*c));
        if(discriminant<=0)continue;
        const float radical=float(std::sqrt(double(discriminant)));
        float far=float(.5*double(float(-b+radical)));
        if(far<=0)continue;
        float near=float(.5*double(float(-b-radical)));
        if(near>=length)continue;near=std::max(near,0.f);far=std::min(far,length);
        if(near==far)continue;
        V position=near>0?start+direction*near:start;
        const V span=(start+direction*far)-position;
        const float distance=magnitude(span);
        demand(std::isfinite(distance)&&distance<2147483648.f,"Scout line subdivision overflow");
        const uint32_t pieces=(uint32_t(std::floor(double(distance)))>>1)+1;
        const V step=span*(1.f/float(pieces));
        for(uint32_t i=0;i<pieces;++i) {
            // This query has no material output pointer, so StandardMesh
            // includes material90. A shared collision LOD is not changed.
            if(auto hit=geometry->faces->query(object->worldTransform(),position,step,1)) {
                const V fromStart=hit->point-start;const float next=dot(fromStart,fromStart);
                if(!selected||next<bestSquared){selected=FlaggedObjectIntersection{object,hit->point};bestSquared=next;}
                break; // First occupied subdivision for this object.
            }
            position+=step;
        }
    }
    return selected;
}
std::optional<V> originalScoutObjectIntersection(V start,V delta,const GridSegmentResults& roots,
    CollisionTraversalContext& context) {
    auto hit=originalFlaggedObjectIntersection(start,delta,roots,context);
    return hit?std::optional<V>(hit->point):std::nullopt;
}
}
