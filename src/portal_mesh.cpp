// SPDX-License-Identifier: GPL-3.0-or-later
#include "portal_mesh.hpp"
#include "collision_geometry.hpp"
#include <cfloat>
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
using V3=simd::float3;
V3 vec(Reader& r){const float x=r.f32(),y=r.f32(),z=r.f32();return {x,y,z};}
void lod(Reader& r){const auto count=r.count(4096);std::vector<size_t> sizes;
    for(uint32_t n=0;n<count;++n){r.string();r.skip(12);r.u32();r.u32();const auto stride=r.count(4096),vertices=r.count(10000000),indices=r.count(30000000);r.u32();
        sizes.push_back(size_t(stride)*vertices+size_t(indices)*2);}
    for(auto size:sizes)r.skip(size);
}
void bsp(Reader& r,PortalMeshData& out){
    auto& b=out.bsp;b.declaredFaceReferences=r.count(4000000);b.declaredChildNodes=r.count(1000000);
    const auto count=r.count(1000000);r.need(size_t(count)*32);
    std::vector<uint32_t> bases;for(const auto& portal:out.portals){bases.push_back(uint32_t(b.vertices.size()));for(auto p:portal)b.vertices.push_back({p,0,{}});}
    for(uint32_t n=0;n<count;++n){const auto normal=vec(r);const auto stamp=r.u32(),a=r.u32(),c=r.u32(),d=r.u32(),portal=r.u32();
        demand(portal<out.portals.size()&&c>=a&&d>=a&&c-a<out.portals[portal].size()&&d-a<out.portals[portal].size(),"Invalid portal BSP polygon index");
        b.bspFaces.push_back({normal,stamp,{bases[portal],bases[portal]+c-a,bases[portal]+d-a},portal});}
    size_t refs=0;std::function<int32_t(unsigned)> node=[&](unsigned depth){
        demand(depth<64&&b.bspNodes.size()<=b.declaredChildNodes,"Portal BSP node capacity/depth exceeded");
        auto raw=[&]{const auto bits=r.u32();float f;std::memcpy(&f,&bits,4);return f;};
        V3 p,n;for(unsigned k=0;k<3;++k)p[k]=raw();for(unsigned k=0;k<3;++k)n[k]=raw();
        const auto faceCount=r.count(4000000);r.need(size_t(faceCount)*4);
        // PortalMesh::load 0x2f57f8..0x2f5808 reads, clears and rebuilds
        // v2/v3 storage. Those discarded split planes are never traversed.
        // Empty v4 meshes also retain unused plane bits: SimpleObject::init
        // 0x195058..0x195060 excludes zero-portal meshes from sector registration.
        // Keep reading/validating the entire BSP even when no sector can use it.
        if(out.version>=4&&!out.portals.empty()&&!faceCount)for(unsigned k=0;k<3;++k)if(!std::isfinite(p[k])||!std::isfinite(n[k]))
            throw std::runtime_error("Nonfinite portal BSP plane: version="+std::to_string(out.version)+" portals="+std::to_string(out.portals.size())+" node="+std::to_string(b.bspNodes.size()));
        demand(faceCount<=b.declaredFaceReferences-refs,"Portal BSP reference capacity exceeded");refs+=faceCount;
        const auto index=int32_t(b.bspNodes.size());b.bspNodes.push_back({p,n,{},{-1,-1}});
        for(uint32_t k=0;k<faceCount;++k){const auto face=r.u32();demand(face<count,"Invalid portal BSP face");b.bspNodes[index].faces.push_back(face);}
        for(unsigned k=0;k<2;++k){const auto present=r.u8();demand(present<=1,"Invalid portal BSP child flag");if(present){const auto child=node(depth+1);b.bspNodes[index].children[k]=child;}}
        return index;
    };node(0);
}
}
std::optional<PortalMeshData> readStandardMeshPortals(const Bytes& bytes){
    Reader r{bytes};const auto version=r.u32();demand(version==9||version==10,"Portal admission requires supported StandardMesh version9/10");
    r.u32();r.skip(24);if(version==10)r.skip(1);
    const auto collisions=r.count(16);for(uint32_t n=0;n<collisions;++n){const auto size=r.u32();r.skip(size);}
    const auto levels=r.count(32);for(uint32_t n=0;n<levels;++n)lod(r);
    if(r.u32()){const auto shadows=r.count(32);for(uint32_t n=0;n<shadows;++n)lod(r);}
    if(!r.u32())return {};
    const auto classId=r.u32();demand(classId==0x99c3c2fc,"Unsupported portal mesh class");
    PortalMeshData out;out.version=r.u32();const auto count=r.count(100000);
    out.bsp.minimum=count?V3{FLT_MAX,FLT_MAX,FLT_MAX}:V3{};
    out.bsp.maximum=count?V3{-FLT_MAX,-FLT_MAX,-FLT_MAX}:V3{};
    for(uint32_t n=0;n<count;++n){const auto vertices=r.count(1000000);r.need(size_t(vertices)*12);std::vector<V3> polygon;
        for(uint32_t k=0;k<vertices;++k){const auto p=vec(r);polygon.push_back(p);out.bsp.minimum=simd::min(out.bsp.minimum,p);out.bsp.maximum=simd::max(out.bsp.maximum,p);}out.portals.push_back(std::move(polygon));}
    if(out.version>=2)bsp(r,out);
    demand(r.p==bytes.size(),"Unconsumed StandardMesh portal tail");if(out.version<4)rebuildPortalMeshBsp(out);return out;
}
std::optional<PortalIntersection> queryPortalMesh(const PortalMeshData& mesh,const simd::float4x4& matrix,V3 from,V3 to,bool forward){
    if(mesh.portals.empty())return {};
    demand(mesh.version>=4||mesh.rebuilt,"Original pre-v4 portal BSP was not rebuilt");
    // 0x2f609c reverses the existing-sector query, then applies the same rigid
    // inverse and subtract-before-transform order as SimpleCollisionMesh.
    const V3 start=forward?from:to,end=forward?to:from;
    const auto inverse=originalRigidInverse(matrix);
    const V3 localStart=originalTransformDirection(inverse,start-matrix.columns[3].xyz);
    const V3 localEnd=localStart+originalTransformDirection(inverse,end-start);
    for(unsigned k=0;k<3;++k){const float low=std::min(999999.f,std::min(localStart[k],localEnd[k]));
        const float high=std::max(-999999.f,std::max(localStart[k],localEnd[k]));
        if(high<mesh.bsp.minimum[k]||low>mesh.bsp.maximum[k])return {};}
    float order=forward?FLT_MAX:-FLT_MAX;bool hitAny=false;V3 normal{},point{};uint32_t portal=0;
    for(auto face:collisionBspCandidates(mesh.bsp,localStart,localEnd)){
        // r17 is assigned for EVERY candidate at2f6594, including later misses.
        // Preserve this original ID output independently of the selected point.
        portal=mesh.bsp.bspFaces[face].material;
        if(auto hit=collisionBspFaceHit(mesh.bsp,face,localStart,localEnd)){
            hitAny=true;const float value=hit->normalDistance;
            if(forward?value<order:value>order){order=value;point=hit->point;normal=hit->normal;}
        }
    }
    if(!hitAny)return {};
    return PortalIntersection{portal,originalTransformDirection(matrix,normal),originalTransformPoint(matrix,point),order};
}
std::vector<ObjectNode*> queryPortalSectorGrid(PortalManager& manager,const BinSphereNode* binary,QuadSphereGrid& quad,V3 from,V3 direction,GridSegmentSortState& sort,CollisionTraversalContext& context){
    CollisionCandidateRequest request{CollisionCandidateRequest::Kind::Segment,from,direction,0,0};GridResults results;
    queryCollisionSegmentGrid(binary,quad,request,results,sort,[&](GridObject& object){
        return manager.hasSector(*object.owner)&&objectQueryGeometry(*object.owner,context)!=nullptr;
    });
    std::vector<ObjectNode*> out;out.reserve(results.size());for(auto* object:results)out.push_back(object->owner);return out;
}
void PortalMeshBindings::bind(ObjectNode& o,std::shared_ptr<const PortalMeshData> mesh){
    demand(bool(mesh),"Missing portal mesh interface");
    bindLookup(o,[mesh=std::move(mesh)]{return mesh.get();});
}
void PortalMeshBindings::bindLookup(ObjectNode& o,std::function<const PortalMeshData*()> lookup){
    demand(lookup&&meshes.emplace(&o,std::move(lookup)).second,"Invalid or duplicate portal mesh binding");
}
void PortalMeshBindings::unbind(ObjectNode& o){meshes.erase(&o);}
const PortalMeshData* PortalMeshBindings::resolve(ObjectNode& o,CollisionTraversalContext& context)const{
    const auto direct=[&](ObjectNode& node){auto i=meshes.find(&node);return i==meshes.end()?nullptr:i->second();};
    if(auto* mesh=direct(o))return mesh;
    if(!o.child(context))return nullptr;
    const auto forced=[&](ObjectLod& lod,ObjectNode& owner){context.forceHighestLod=true;
        struct Reset{CollisionTraversalContext& c;~Reset(){c.forceHighestLod=false;}} reset{context};
        auto* child=lod.child(owner,context);demand(child,"Portal LOD selected null child");return child->geometry?direct(*child):nullptr;};
    if(auto* first=o.child(context)){if(first->lod)if(auto* mesh=forced(*first->lod,*first))return mesh;}
    if(auto* lod=findCollisionLod(&o,context))return forced(*lod,o);
    return nullptr;
}
bool PortalMeshBindings::initializeSector(PortalManager& manager,ObjectNode& o,bool gate,CollisionTraversalContext& context)const{
    if(!gate||o.parent)return false;
    if(auto* mesh=resolve(o,context);mesh&&!mesh->portals.empty()){manager.registerSector(o);return true;}return false;
}
PortalGeometryServices PortalMeshBindings::services(PortalManager& manager,std::function<const BinSphereNode*()> binary,QuadSphereGrid& quad,GridSegmentSortState& sort,CollisionTraversalContext& context)const{
    demand(bool(binary),"Portal query needs actual binary grid root");PortalGeometryServices out;
    out.querySectors=[&manager,binary=std::move(binary),&quad,&sort,&context](V3 from,V3 direction){return queryPortalSectorGrid(manager,binary(),quad,from,direction,sort,context);};
    out.firstIntersection=[this,&context](ObjectNode& object,V3 from,V3 to,bool forward)->std::optional<PortalIntersection>{
        auto* mesh=resolve(object,context);if(!mesh)return {};return queryPortalMesh(*mesh,object.worldTransform(),from,to,forward);
    };return out;
}
}
