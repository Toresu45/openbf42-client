// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_sight_query.hpp"
#include "object_collision_mesh.hpp"
#include "explosion_queries.hpp"
#include <cmath>
#include <unordered_set>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
using V=simd::float3;
float dot(V a,V b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
float length(V a){return float(std::sqrt(double(dot(a,a))));}
void finiteRay(V start,V direction){
    demand(std::isfinite(start.x)&&std::isfinite(start.y)&&std::isfinite(start.z)&&
        std::isfinite(direction.x)&&std::isfinite(direction.y)&&std::isfinite(direction.z),
        "Native sight guard: nonfinite ray");
}
AiSightIdentity identity(ObjectNode& object,const AiSightMetadata& metadata){
    demand(bool(metadata.objectAi),"Missing sight IObject-to-AI association provider");
    auto value=metadata.objectAi(object);
    demand(value.has_value(),"Unresolved sight IObject-to-AI association");
    return *value;
}
bool transparent(AiSightIdentity ai,bool checkCover,const AiSightMetadata& metadata){
    if(!checkCover)return false;
    demand(bool(metadata.coverTransparency),"Missing sight Cover plugin provider");
    auto transparency=metadata.coverTransparency(ai);
    // fcmpo/ble: unordered transparency also takes the rejecting branch.
    return transparency&&!(double(*transparency)<=.1);
}
bool stopDetailed(ObjectNode& object,const std::vector<AiSightIdentity>& excluded,
    bool checkCover,const AiSightMetadata& metadata){
    const auto ai=identity(object,metadata);if(!ai)return false;
    if(transparent(ai,checkCover,metadata))return true;
    for(auto item:excluded)if(ai==item)return true;
    return false;
}
bool acceptCoarse(ObjectNode& object,const std::vector<AiSightIdentity>& excluded,
    bool checkCover,const AiSightMetadata& metadata){
    const auto ai=identity(object,metadata);if(!ai)return true;
    if(transparent(ai,checkCover,metadata))return false;
    for(auto item:excluded)if(item){
        demand(bool(metadata.primary),"Missing sight excluded AI primary-object provider");
        if(ai==metadata.primary(item))return false;
    }
    return true;
}
ObjectNode* highest(ObjectNode& node,CollisionTraversalContext& context){
    context.forceHighestLod=true;
    ObjectNode* child=nullptr;
    try{child=node.lod->child(node,context);}catch(...){context.forceHighestLod=false;throw;}
    context.forceHighestLod=false; // Retail explicitly clears; does not restore.
    return child;
}
void descendants(ObjectNode& object,std::vector<ObjectNode*>& out,
    const std::vector<AiSightIdentity>& excluded,bool checkCover,
    const AiSightMetadata& metadata,CollisionTraversalContext& context,
    std::unordered_set<ObjectNode*>& seen,unsigned depth){
    demand(depth<256&&seen.insert(&object).second,"Native sight guard: invalid hierarchy");
    if(stopDetailed(object,excluded,checkCover,metadata))return;
    out.push_back(&object);
    auto child=object.child(context);
    if(child&&child->lod)child=highest(*child,context);
    while(child){
        descendants(*child,out,excluded,checkCover,metadata,context,seen,depth+1);
        child=child->sibling;
    }
}
bool clippedMesh(ObjectNode& object,CollisionFaceInterface& faces,V start,V unit,float extent,
    CollisionTraversalContext& context){
    const V relative=start-object.worldPosition();
    const float radius=object.boundingRadius(context);
    const float c=-std::fma(radius,radius,-dot(relative,relative));
    const float b=2.f*dot(relative,unit);
    const float disc=std::fma(b,b,-float(4.f*c));
    if(disc<=0)return false;
    const float root=float(std::sqrt(double(disc)));
    float far=float(.5*double(float(-b+root)));
    if(far<=0)return false;
    float near=float(.5*double(float(-b-root)));
    if(near>=extent||far<=0)return false;
    if(near<0)near=0;
    if(far>extent)far=extent;
    if(near==far)return false;
    const V position=near>0?start+unit*near:start;
    const V direction=(start+unit*far)-position;
    demand(bool(faces.query),"Missing sight vector-collider query");
    // One complete clipped segment; query boolean false and null material
    // output mean all materials. There are no exit/blast subdivisions here.
    return bool(faces.query(object.worldTransform(),position,direction,1));
}
GridSegmentResults candidates(V start,V direction,QuadSphereGrid& quad,const BinSphereGrid& binary){
    GridSegmentResults result;
    quad.querySegment(start,direction,result);
    queryBinSegment(binary.root(),start,direction,result);
    return result; // Deliberately unsorted and not deduplicated across grids.
}
bool objects(V start,V direction,const std::vector<AiSightIdentity>& excluded,
    bool coarse,float scale,bool checkCover,const AiSightQueryWorld& world){
    if(coarse)return originalAiCoarseSightObjects(start,direction,excluded,checkCover,scale,
        world.quad,world.binary,world.context,world.metadata,world.sharedUniform);
    return originalAiDetailedSightObjects(start,direction,excluded,checkCover,
        world.quad,world.binary,world.context,world.metadata,world.collision);
}
}
void AiSightCollisionBindings::bind(CollisionVertexInterface& vertices,AiSightMeshOperations operations){
    demand(bool(operations.currentLod)&&bool(operations.vectorCollider),"Incomplete sight collision interface binding");
    bindings_[&vertices]=std::move(operations);
}
void AiSightCollisionBindings::bind(MeshCollisionBinding& mesh,uint32_t& selection){
    bind(mesh.vertices,{[&selection]{return selection;},[&mesh]{return &mesh.faces;}});
}
void AiSightCollisionBindings::erase(const CollisionVertexInterface* vertices){bindings_.erase(vertices);}
const AiSightMeshOperations& AiSightCollisionBindings::operations(const CollisionVertexInterface& vertices) const{
    auto i=bindings_.find(&vertices);demand(i!=bindings_.end(),"Unresolved sight collision-mesh interface binding");return i->second;
}
bool originalAiDetailedSightObjects(V start,V direction,const std::vector<AiSightIdentity>& excluded,
    bool checkCover,QuadSphereGrid& quad,const BinSphereGrid& binary,CollisionTraversalContext& context,
    const AiSightMetadata& metadata,const AiSightCollisionBindings& bindings){
    finiteRay(start,direction);const float extent=length(direction);
    if(extent==0)return false;
    demand(std::isfinite(extent),"Native sight guard: overflowing ray length");
    const V unit=direction*(1.f/extent);
    for(const auto& candidate:candidates(start,direction,quad,binary)){
        demand(candidate.object&&candidate.object->owner,"Invalid sight grid object");
        std::vector<ObjectNode*> selected;std::unordered_set<ObjectNode*> seen;
        descendants(*candidate.object->owner,selected,excluded,checkCover,metadata,context,seen,0);
        for(auto object:selected){
            auto mesh=originalObjectCollisionMesh(*object,context).mesh;if(!mesh)continue;
            const auto& operations=bindings.operations(*mesh);
            demand(bool(mesh->lodCount),"Missing sight collision LOD count");
            uint32_t previous=0;
            if(mesh->lodCount()){
                previous=operations.currentLod();uint32_t requested=1;
                if(requested>=mesh->lodCount())requested=mesh->lodCount()-1;
                demand(bool(mesh->setLod),"Missing sight collision LOD setter");mesh->setLod(requested);
            }
            auto restore=[&]{if(mesh->lodCount()){
                demand(bool(mesh->setLod),"Missing sight collision LOD restore");mesh->setLod(previous);}};
            bool hit=false;
            try{if(auto faces=operations.vectorCollider())hit=clippedMesh(*object,*faces,start,unit,extent,context);}
            catch(...){restore();throw;}
            restore();
            if(hit)return true;
        }
    }
    return false;
}
bool originalAiCoarseSightObjects(V start,V direction,const std::vector<AiSightIdentity>& excluded,
    bool checkCover,float scale,QuadSphereGrid& quad,const BinSphereGrid& binary,CollisionTraversalContext& context,
    const AiSightMetadata& metadata,const std::function<float()>& random){
    finiteRay(start,direction);
    const auto roots=candidates(start,direction,quad,binary);if(roots.empty())return false;
    const float squared=dot(direction,direction);V unit=direction;
    // Vec3::normalize's original tolerance, including the zero-vector branch.
    constexpr float epsilon=0x1p-23f; // 0x8eff58 = 0x34000000
    if(!(std::abs(squared-1.f)<epsilon)){
        if(std::abs(squared)<epsilon)unit={0,0,0};
        else unit=direction*(1.f/float(std::sqrt(double(squared))));
    }
    for(const auto& candidate:roots){
        demand(candidate.object&&candidate.object->owner,"Invalid sight grid object");
        auto& object=*candidate.object->owner;
        if(!acceptCoarse(object,excluded,checkCover,metadata))continue;
        auto geometry=objectQueryGeometry(object,context);if(!geometry||!geometry->faces)continue;
        demand(bool(geometry->radius),"Missing coarse sight geometry radius");
        const float radius=geometry->radius();if(radius<=0)continue;
        // Retail loads DIRECTION (r28), not start, into f29/f30/f31. Preserve
        // the shipped arithmetic, including this unusual offset/projection.
        const V relative=object.worldPosition()-direction;
        const V projected=unit*dot(direction,relative);
        const float ratio=dot(projected,projected)/(radius*radius);
        if(ratio>=1)continue;
        demand(bool(random),"Missing original shared sight Rand stream");
        const float draw=random();
        demand(std::isfinite(draw)&&draw>=0&&draw<=1,"Native sight guard: invalid shared Rand value");
        const float threshold=std::fma(.75f,1.f-ratio,.25f)*scale;
        // 0x1a6e34/38 is fcmpo threshold,draw; bge skips this candidate.
        if(!(threshold>=draw))return true;
    }
    return false;
}
bool AiSightQueryWorld::collideLine(V start,V end,const std::vector<AiSightIdentity>& excluded,
    bool coarse,float scale,bool checkCover) const{
    const V direction=end-start;finiteRay(start,direction);
    if(originalExplosionTerrainBlocked(terrain,V{0,0,0},start,direction))return true;
    return objects(start,direction,excluded,coarse,scale,checkCover,*this);
}
bool AiSightQueryWorld::collideSoldierLine(V start,V end,const std::array<ObjectNode*,3>& excluded,
    bool coarse,float scale,bool checkCover) const{
    const V direction=end-start;finiteRay(start,direction);
    if(originalExplosionTerrainBlocked(terrain,V{0,0,0},start,direction))return true;
    std::vector<AiSightIdentity> identities;identities.reserve(excluded.size());
    for(auto object:excluded)identities.push_back(object?identity(*object,metadata):nullptr);
    return objects(start,direction,identities,coarse,scale,checkCover,*this);
}
}
