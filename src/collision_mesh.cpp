// SPDX-License-Identifier: GPL-3.0-or-later
#include "collision_mesh.hpp"
#include <functional>
namespace bf {
namespace {simd::float3 vec(Reader& r){float x=r.f32(),y=r.f32(),z=r.f32();return {x,y,z};}}
CollisionMeshData readCollisionMesh(Reader& input,size_t end) {
    demand(end<=input.bytes.size()&&end<=input.limit&&end>=input.p,"Invalid collision section boundary");
    Reader r{input.bytes,input.p,end};CollisionMeshData out;
    const auto signature=r.u32();
    if(!signature){input.p=r.p;return out;}
    demand(signature==0xeb97c2fa&&r.u32()==5,"Unsupported collision section");
    auto nv=r.count(65536);r.need(size_t(nv)*16);out.vertices.reserve(nv);
    for(uint32_t i=0;i<nv;++i) {
        auto p=vec(r);auto material=r.u16();auto a=r.u8(),b=r.u8();
        out.vertices.push_back({p,material,{a,b}});
        // SimpleCollisionMesh::load initializes both bounds to zero, then
        // expands them. In particular, an all-positive mesh includes origin.
        out.minimum=simd::min(out.minimum,p);out.maximum=simd::max(out.maximum,p);
    }
    auto nf=r.count(1000000);r.need(size_t(nf)*8);out.faces.reserve(nf);
    for(uint32_t i=0;i<nf;++i) {
        auto a=r.u16(),b=r.u16(),c=r.u16(),material=r.u16();
        demand(a<nv&&b<nv&&c<nv,"Collision index out of range");
        out.faces.push_back({{a,b,c},material});
    }
    // Bsp::load 0x2fec54: pointer capacity, child-node capacity, face count.
    out.declaredFaceReferences=r.count(4000000);out.declaredChildNodes=r.count(1000000);
    auto nb=r.count(1000000);r.need(size_t(nb)*32);out.bspFaces.reserve(nb);
    for(uint32_t i=0;i<nb;++i) {
        auto n=vec(r);auto stamp=r.u32();auto a=r.u32(),b=r.u32(),c=r.u32(),material=r.u32();
        demand(a<nv&&b<nv&&c<nv,"BSP vertex index out of range");
        out.bspFaces.push_back({n,stamp,{a,b,c},material});
    }
    size_t references=0;
    std::function<int32_t(unsigned)> node=[&](unsigned depth) {
        demand(depth<64&&out.bspNodes.size()<=out.declaredChildNodes,"BSP node count/depth exceeds limit");
        // Leaf plane fields are unused and can contain nonfinite retail data.
        // Preserve their bits; only internal split planes need finite values.
        auto rawFloat=[&](){auto bits=r.u32();float f;std::memcpy(&f,&bits,4);return f;};
        simd::float3 point,normal;for(unsigned i=0;i<3;++i)point[i]=rawFloat();for(unsigned i=0;i<3;++i)normal[i]=rawFloat();
        auto count=r.count(4000000);r.need(size_t(count)*4);
        if(!count)for(unsigned i=0;i<3;++i)demand(std::isfinite(point[i])&&std::isfinite(normal[i]),"Nonfinite BSP split plane");
        demand(count<=out.declaredFaceReferences-references,"BSP references exceed declared capacity");
        references+=count;int32_t index=int32_t(out.bspNodes.size());
        out.bspNodes.push_back({point,normal,{},{-1,-1}});out.bspNodes[index].faces.reserve(count);
        for(uint32_t i=0;i<count;++i){auto face=r.u32();demand(face<nb,"BSP face index out of range");out.bspNodes[index].faces.push_back(face);}
        // Root is embedded in Bsp; only descendants consume the node capacity.
        for(unsigned child=0;child<2;++child) {
            auto present=r.u8();demand(present<=1,"Invalid BSP child flag");
            if(present){int32_t next=node(depth+1);out.bspNodes[index].children[child]=next;}
        }
        return index;
    };
    node(0);input.p=r.p;return out;
}
namespace {
float dot(simd::float3 a,simd::float3 b){float y=a.y*b.y;return std::fma(a.z,b.z,std::fma(a.x,b.x,y));}
void finite(simd::float3 p){demand(std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z),"Nonfinite collision query");}
std::optional<CollisionMeshHit> faceHit(const CollisionMeshData& mesh,uint32_t index,
    simd::float3 start,simd::float3 end) {
    const auto& f=mesh.bspFaces.at(index);auto a=mesh.vertices.at(f.vertices[0]).position;
    auto b=mesh.vertices.at(f.vertices[1]).position,c=mesh.vertices.at(f.vertices[2]).position;
    auto direction=end-start;if(direction.x==0&&direction.y==0&&direction.z==0)return {};
    float finish=dot(end-a,f.normal);if(finish>0)return {};
    float begin=dot(start-a,f.normal);if(begin<=0)return {};
    float denominator=dot(direction,f.normal);if(denominator>=0)return {};
    float t=begin/-denominator;
    // checkFaceAndEdgeCollision 0x3380ec..0x33814c uses these thresholds,
    // rather than selecting the largest normal component.
    unsigned u,v,w;
    if(std::fabs(f.normal.y)>=0.699999988079071f){u=0;v=2;w=1;}
    else if(std::fabs(f.normal.z)>0.30000001192092896f){u=0;v=1;w=2;}
    else {u=1;v=2;w=0;}
    simd::float3 p={0,0,0};p[u]=std::fma(t,direction[u],start[u]);p[v]=std::fma(t,direction[v],start[v]);
    auto side=[&](simd::float3 x,simd::float3 y) {
        float pu=p[u]-x[u],pv=p[v]-x[v],eu=y[u]-x[u],ev=y[v]-x[v];
        float product=pv*eu;return std::fma(pu,ev,-product);
    };
    float first=side(a,b),second=side(b,c);
    auto opposite=[&](float value){return (first<0&&value>0)||(first>0&&value<0);};
    if(opposite(second)||opposite(side(c,a)))return {};
    p[w]=std::fma(t,direction[w],start[w]);
    float length=float(std::sqrt(double(dot(direction,direction))));
    return CollisionMeshHit{p,f.normal,finish,(t-1.0f)*length,f.material,index};
}
}
std::optional<CollisionMeshHit> collisionBspFaceHit(const CollisionMeshData& mesh,uint32_t face,simd::float3 start,simd::float3 end){return faceHit(mesh,face,start,end);}
std::vector<uint32_t> collisionBspCandidates(const CollisionMeshData& mesh,simd::float3 start,simd::float3 end){
    finite(start);finite(end);std::vector<uint32_t> result;if(mesh.bspNodes.empty())return result;
    const auto segment=end-start;std::vector<bool> visited(mesh.bspFaces.size(),false);
    std::function<void(int32_t,unsigned)> visit=[&](int32_t index,unsigned depth) {
        demand(index>=0&&size_t(index)<mesh.bspNodes.size()&&depth<64,"Invalid BSP traversal");
        const auto& node=mesh.bspNodes[index];
        if(node.faces.empty()) {
            auto side=[&](simd::float3 p){return dot(p-node.planePoint,node.planeNormal)<0?2:1;};
            int mask=side(start)|side(end);
            for(unsigned child=0;child<2;++child)if((mask&(1<<child))&&node.children[child]!=-1)visit(node.children[child],depth+1);
            return;
        }
        for(auto f:node.faces) {
            demand(f<visited.size(),"Invalid BSP face reference");if(visited[f])continue;visited[f]=true;
            if(dot(mesh.bspFaces[f].normal,segment)>=0)continue;result.push_back(f);
        }
    };visit(0,0);return result;
}
std::optional<CollisionMeshHit> queryCollisionMeshLocal(const CollisionMeshData& mesh,
    simd::float3 start,simd::float3 direction,uint32_t materialFilter) {
    finite(start);finite(direction);if(mesh.bspNodes.empty())return {};
    auto end=start+direction;finite(end);
    // Original segment AABB sentinels and inclusive overlap, 0x2f6ec8..0x2f70bc.
    for(unsigned axis=0;axis<3;++axis) {
        float lo=std::min(999999.0f,std::min(start[axis],end[axis]));
        float hi=std::max(-999999.0f,std::max(start[axis],end[axis]));
        if(hi<mesh.minimum[axis]||lo>mesh.maximum[axis])return {};
    }
    std::optional<CollisionMeshHit> result;
    for(auto f:collisionBspCandidates(mesh,start,end)){
        if(materialFilter==0&&mesh.bspFaces[f].material==90)continue;
        auto hit=faceHit(mesh,f,start,end);
        if(hit&&(!result||hit->segmentDistance<result->segmentDistance))result=hit;
    }return result;
}
}
