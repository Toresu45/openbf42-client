// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_cover_runtime.hpp"
#include "vehicle_damage.hpp"
#include <cmath>
#include <unordered_set>
#pragma STDC FP_CONTRACT OFF
namespace bf {namespace {
using V3=simd::float3;
ObjectNode* child(ObjectNode& object,CollisionTraversalContext& context){
    auto* result=object.child(context);
    if(result&&result->lod){context.forceHighestLod=true;
        struct Clear{CollisionTraversalContext& c;~Clear(){c.forceHighestLod=false;}} clear{context};
        result=result->lod->child(*result,context);
    }return result;
}
GeometryBinding* find(ObjectNode& object,CollisionTraversalContext& context,
    std::unordered_set<ObjectNode*>& visited,unsigned depth){
    demand(depth<256&&visited.insert(&object).second,"Native AI geometry guard: invalid hierarchy");
    if(object.geometry)return object.geometry;
    if(object.templateClass==playerControlTemplateClass)return nullptr;
    for(auto* next=child(object,context);next;next=next->sibling)
        if(auto* geometry=find(*next,context,visited,depth+1))return geometry;
    return nullptr;
}
}
void AiGeometryBindings::bind(const GeometryBinding& geometry,AiGeometryOperations operations){
    demand(!bindings_.count(&geometry),"AI geometry interface already bound");
    bindings_.emplace(&geometry,std::move(operations));
}
void AiGeometryBindings::unbind(const GeometryBinding& geometry){bindings_.erase(&geometry);}
const AiGeometryOperations& AiGeometryBindings::operations(const GeometryBinding& geometry)const{
    const auto i=bindings_.find(&geometry);demand(i!=bindings_.end(),"AI geometry metadata is unresolved");return i->second;
}
GeometryBinding* originalAiFirstGeometry(ObjectNode& root,CollisionTraversalContext& context){
    if(root.geometry)return root.geometry; // Root's class constraint is not queried.
    std::unordered_set<ObjectNode*> visited{&root};
    for(auto* next=child(root,context);next;next=next->sibling)
        if(auto* geometry=find(*next,context,visited,1))return geometry;
    return nullptr;
}
std::vector<AiCoverPortal> originalAiCoverPortalData(const PortalMeshData& mesh){
    std::vector<AiCoverPortal> result;result.reserve(mesh.portals.size());
    for(const auto& vertices:mesh.portals){
        demand(vertices.size()>=3&&vertices.size()<=UINT32_MAX,"Native Cover guard: invalid portal vertex array");
        AiCoverPortal out;
        for(const auto p:vertices)out.center+=p;
        const float reciprocal=1.f/float(uint32_t(vertices.size()));out.center*=reciprocal;
        const V3 first=vertices[1]-vertices[0],second=vertices[2]-vertices[0];
        out.normal={std::fma(second.y,first.z,-(second.z*first.y)),
            std::fma(second.z,first.x,-(second.x*first.z)),
            std::fma(second.x,first.y,-(second.y*first.x))};
        const float square=std::fma(out.normal.z,out.normal.z,
            std::fma(out.normal.x,out.normal.x,out.normal.y*out.normal.y));
        // Literal8eff58 and ordered PPC branches; do not use simd::normalize.
        constexpr float epsilon=0x1p-23f;
        if(!(std::fabs(square-1.f)<epsilon)){
            if(std::fabs(square)<epsilon)out.normal=V3{};
            else out.normal*=1.f/float(std::sqrt(double(square)));
        }
        const float nx=out.normal.z,nz=-out.normal.x;
        const auto projected=[&](V3 p){return std::fma(nz,p.z,std::fma(nx,p.x,0.f*p.y));};
        const float offset=-projected(out.center);
        for(const auto p:vertices){const float value=offset+projected(p);
            // PPC ble/bge also skip writes on unordered comparisons.
            // Extents remain signed, not two positive radii.
            if(value>0.f){if(value>out.extentR)out.extentR=value;}
            else if(value<out.extentL)out.extentL=value;
        }result.push_back(out);
    }return result;
}
std::vector<AiCoverPlane> readAiCoverPlanes(const Bytes& bytes){
    Reader reader{bytes};const auto count=reader.u16();reader.need(size_t(count)*36);
    std::vector<AiCoverPlane> result(count);
    for(auto& plane:result){
        for(auto& point:plane.vertices)for(unsigned k=0;k<3;++k){
            const auto word=reader.u32();float value;std::memcpy(&value,&word,sizeof word);point[k]=value;
        }
    }
    return result;
}
std::string originalAiCoverPlanePath(const std::string& file){
    return "AIMeshes/"+file.substr(0,file.find_last_of('_'))+"_a1.aim";
}
AiCoverTemplateState::AiCoverTemplateState(std::shared_ptr<const AiTemplatePlugin> declaration):declaration_(std::move(declaration)){validate();}
void AiCoverTemplateState::validate()const{
    demand(declaration_&&declaration_->type=="Cover"&&declaration_->slot==0&&declaration_->cover&&!declaration_->retired,
        "Cover template declaration is missing or retired");
}
float AiCoverTemplateState::coverValue()const{validate();return declaration_->cover->coverValue;}
float AiCoverTemplateState::transparency()const{validate();return declaration_->cover->transparency;}
const std::array<simd::float2,4>& AiCoverTemplateState::boundingPolygon()const{
    validate();demand(polygon_.has_value(),"Cover bounding polygon is not initialized");return *polygon_;
}
const AiCoverPortal& AiCoverTemplateState::portal(uint32_t index)const{
    validate();demand(index<portals_.size(),"Native Cover guard: original portal array index is out of bounds");return portals_[index];
}
void AiCoverTemplateState::initialize(ObjectNode& owner,const AiCoverServices& services){
    validate();if(initialized_)return;
    polygon_.reset();
    demand(services.geometry&&services.traversal,"Cover initialization lacks actual geometry services");
    auto* geometry=originalAiFirstGeometry(owner,*services.traversal);
    demand(geometry,"Cover initialization found no original first geometry");
    const auto& operations=services.geometry->operations(*geometry);
    demand(bool(operations.localBounds),"Cover geometry bounds provider is unresolved");
    const auto bounds=operations.localBounds();const V3 extent=bounds.maximum-bounds.minimum;
    const float xy=extent.x*extent.y,volume=extent.z*xy;
    polygon_=originalAiCoverBoundingPolygon(bounds,owner.worldTransform());
    // The corner scan returns maxY-minY for ordinary admitted bounds.
    float minimum=bounds.minimum.y,maximum=bounds.minimum.y;
    for(unsigned n=1;n<8;++n){const float y=(n&2)?bounds.maximum.y:bounds.minimum.y;
        if(minimum>y)minimum=y;if(maximum<y)maximum=y;
    }height_=maximum-minimum;
    if(declaration_->cover->coverValue==-1.f){
        demand(bool(services.armor),"Automatic Cover value requires the actual Armor query");
        const auto* armor=services.armor(owner);
        declaration_->cover->coverValue=armor?volume/armor->hitpoints:100000.f*volume;
    }
    demand(services.portals,"Cover initialization lacks actual portal interfaces");
    if(const auto* portals=services.portals->resolve(owner,*services.traversal);portals&&!portals->portals.empty())
        portals_=originalAiCoverPortalData(*portals);
    demand(bool(operations.standardMeshFile),"Cover geometry template interface is unresolved");
    if(const auto file=operations.standardMeshFile()){
        demand(services.assets,"Cover AIM file lookup requires actual mounted assets");
        const auto path=originalAiCoverPlanePath(*file);
        if(services.assets->contains(path))planes_=readAiCoverPlanes(services.assets->read(path));
    }
    initialized_=true;
}
AiCoverObject::AiCoverObject(ObjectNode& object,std::shared_ptr<AiCoverTemplateState> shared,AiCoverServices services):
    object_(&object),shared_(std::move(shared)),services_(std::move(services)){
    demand(bool(shared_),"Cover object requires actual shared template state");shared_->validate();
}
const PortalMeshData* AiCoverObject::portalMesh()const{
    shared_->validate();demand(services_.portals&&services_.traversal,"Cover portal service is unresolved");
    return services_.portals->resolve(*object_,*services_.traversal);
}
void AiCoverObject::initialize(){shared_->initialize(*object_,services_);(void)portalMesh();}
uint32_t AiCoverObject::portalCount()const{const auto* mesh=portalMesh();return mesh?uint32_t(mesh->portals.size()):0;}
uint32_t AiCoverObject::portalVertexCount(uint32_t index)const{
    const auto* mesh=portalMesh();demand(mesh&&index<mesh->portals.size(),"Native Cover guard: portal vertex count index");return uint32_t(mesh->portals[index].size());
}
V3 AiCoverObject::portalVertex(uint32_t index,uint32_t vertex)const{
    const auto* mesh=portalMesh();demand(mesh&&index<mesh->portals.size()&&vertex<mesh->portals[index].size(),"Native Cover guard: portal vertex index");return mesh->portals[index][vertex];
}
V3 AiCoverObject::portalCenter(uint32_t i)const{return shared_->portal(i).center;}
V3 AiCoverObject::portalNormal(uint32_t i)const{return shared_->portal(i).normal;}
float AiCoverObject::portalXZExtentR(uint32_t i)const{return shared_->portal(i).extentR;}
float AiCoverObject::portalXZExtentL(uint32_t i)const{return shared_->portal(i).extentL;}
}
