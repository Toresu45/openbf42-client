// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_object_sight_sample.hpp"
#include "object_collision_mesh.hpp"
#include <cmath>
#include <unordered_set>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
template<class F,class... A>decltype(auto) call(const F& f,A&&... a){
    demand(bool(f),"Object sight sample lacks original provider");return f(std::forward<A>(a)...);
}
CollisionVertexInterface* component(ObjectNode& object){
    return object.geometry?object.geometry->vertices:
        object.registeredGeometry?object.registeredGeometry->vertices:nullptr;
}
ObjectNode* highest(ObjectLod& lod,ObjectNode& owner,CollisionTraversalContext& context){
    context.forceHighestLod=true;ObjectNode* child=nullptr;
    try{child=lod.child(owner,context);}catch(...){context.forceHighestLod=false;throw;}
    context.forceHighestLod=false;return child; // Explicit retail clear, not restore.
}
ObjectNode* child(ObjectNode& object,CollisionTraversalContext& context){
    auto* result=object.child(context);
    if(result&&result->lod)result=highest(*result->lod,*result,context);
    return result;
}
bool accepts(ObjectNode& object){
    auto* mesh=component(object);return mesh&&call(mesh->lodCount)!=0;
}
void collect(ObjectNode& object,CollisionTraversalContext& context,std::vector<ObjectNode*>& out,
    std::unordered_set<ObjectNode*>& seen,unsigned depth){
    demand(depth<256&&seen.insert(&object).second,"Native object-sample guard: invalid hierarchy");
    if(accepts(object))out.push_back(&object);
    // Rejection does not stop descendants. 672f58 unrolls this DFS six levels
    // before recursing; predicate/child/sibling order is identical at each level.
    for(auto* next=child(object,context);next;next=next->sibling)collect(*next,context,out,seen,depth+1);
}
float uniform(const std::function<float()>& source){
    const float draw=call(source);
    demand(std::isfinite(draw)&&draw>=0&&draw<=1,"Native object-sample guard: invalid shared uniform");return draw;
}
uint32_t index(uint32_t count,const std::function<float()>& source){
    demand(count>0,"Native object-sample guard: empty random index range");
    // Count-1 is unsigned-to-float; the original rounds to nearest integer
    // via +.5 then fctiwz, unlike the soldier bone sampler's truncation.
    const float upper=float(count-1),draw=uniform(source);
    const float selected=std::fma(upper-0.f,draw,0.f)+.5f;
    demand(std::isfinite(selected)&&selected>=0&&double(selected)<2147483648.,
        "Native object-sample guard: index outside established fctiwz range");
    const auto chosen=uint32_t(int32_t(selected));demand(chosen<count,"Native object-sample guard: index outside actual array");return chosen;
}
template<class T>const T& at(AiObjectSightArray<T> array,uint32_t i){
    demand(array.data&&i<array.size,"Native object-sample guard: invalid original mesh index");return array.data[i];
}
}
void AiObjectSightSampleBindings::bind(CollisionVertexInterface& mesh,AiObjectSightMeshOperations operations){
    demand(operations.currentLod&&operations.faceCount&&operations.faces&&operations.vertices,
        "Incomplete object-sight collision interface");bindings_[&mesh]=std::move(operations);
}
void AiObjectSightSampleBindings::bind(MeshCollisionBinding& mesh,const std::vector<CollisionMeshData>& data,uint32_t& selection){
    auto selected=[&data,&selection]() -> const CollisionMeshData& {
        const auto* value=selectedCollisionMesh(data,selection);demand(value,"Missing original collision LOD");return *value;
    };
    bind(mesh.vertices,{[&selection]{return selection;},[selected]{return uint32_t(selected().faces.size());},
        [selected]{const auto& values=selected().faces;return AiObjectSightArray<CollisionFace>{values.data(),values.size()};},
        [selected]{const auto& values=selected().vertices;return AiObjectSightArray<CollisionVertex>{values.data(),values.size()};}});
}
const AiObjectSightMeshOperations& AiObjectSightSampleBindings::operations(const CollisionVertexInterface& mesh) const{
    auto found=bindings_.find(&mesh);demand(found!=bindings_.end(),"Unresolved object-sight mesh operations");return found->second;
}
void originalAiObjectSightSample(const AiObjectSightSampleTarget& target,simd::float3,
    CollisionTraversalContext& context,const AiObjectSightSampleBindings& bindings,AiObjectSightSampleWorkspace& workspace,
    const std::function<float()>& random,AiObjectSightSamplePoint& output){
    auto* root=call(target.object);demand(root,"Native object-sample guard: missing original IObject");
    auto& candidates=workspace.candidates;candidates.clear();std::unordered_set<ObjectNode*> seen;
    collect(*root,context,candidates,seen,0);
    bool sampled=false;
    if(!candidates.empty()){
        const auto inverse=originalRigidInverse(root->worldTransform());
        auto* selected=candidates[candidates.size()>1?index(uint32_t(candidates.size()),random):0];
        auto* mesh=originalObjectCollisionMesh(*selected,context).mesh;demand(mesh,"Native object-sample guard: selected collision mesh disappeared");
        const auto& operations=bindings.operations(*mesh);
        const uint32_t previous=call(operations.currentLod),count=call(mesh->lodCount);
        demand(count>0,"Native object-sample guard: selected collision LODs disappeared");
        call(mesh->setLod,count-1);
        auto restore=[&]{call(mesh->setLod,previous);};
        try{
            const uint32_t faces=call(operations.faceCount),vertices=call(mesh->vertexCount);
            if(faces){
                const uint32_t chosen=index(faces,random);
                float u=uniform(random),v=uniform(random);
                if(u+v>1.f){u=1.f-u;v=1.f-v;}
                const auto faceArray=call(operations.faces);
                const auto vertexArray=call(operations.vertices);
                const auto& face=at(faceArray,chosen);
                const auto a=at(vertexArray,face.vertices[0]).position;
                const auto b=at(vertexArray,face.vertices[1]).position;
                const auto c=at(vertexArray,face.vertices[2]).position;
                const auto ab=b-a,ac=c-a;
                output.local=(a+ab*u)+ac*v; // Separate multiply/add, deliberately not fused.
                sampled=true;
            }else if(vertices){
                const auto chosen=index(vertices,random);
                output.local=at(call(operations.vertices),chosen).position;sampled=true;
            }
            if(sampled){
                // The local write precedes this live matrix getter; world is
                // written before converting into the original root's space.
                const auto& transform=selected->worldTransform();
                output.world=originalTransformPoint(transform,output.local);
                output.local=originalTransformPoint(inverse,output.world);
            }
        }catch(...){restore();throw;}
        restore();
    }
    if(!sampled){
        (void)call(target.boundingRadius); // Original discarded AIObject+48 getter.
        output.local={0,0,0};output.world=call(target.position);
    }
}
}
