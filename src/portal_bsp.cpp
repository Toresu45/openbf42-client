// SPDX-License-Identifier: GPL-3.0-or-later
#include "portal_mesh.hpp"
#include <cmath>
#pragma STDC FP_CONTRACT OFF
namespace bf {
namespace {
using V3=simd::float3;
float dot(V3 a,V3 b){return std::fma(a.z,b.z,std::fma(a.x,b.x,a.y*b.y));}
V3 faceNormal(V3 a,V3 b,V3 c){const auto u=b-a,v=c-b;
    const float x=v.z*u.y,y=v.x*u.z,z=v.y*u.x;
    V3 n={std::fma(v.y,u.z,-x),std::fma(v.z,u.x,-y),std::fma(v.x,u.y,-z)};
    const float length=dot(n,n);constexpr float epsilon=0x1p-23f;
    if(std::fabs(length-1.f)>=epsilon){if(std::fabs(length)<epsilon)n={0,0,0};
        else{const float reciprocal=1.f/float(std::sqrt(double(length)));n*=reciprocal;}}
    return n;
}
unsigned sides(const CollisionMeshData& b,uint32_t face,V3 point,V3 normal){unsigned last=0;
    for(auto v:b.bspFaces[face].vertices){const unsigned side=dot(b.vertices[v].position-point,normal)<0?2:1;if(last&&last!=side)return 3;last=side;}return last;
}
void split(CollisionMeshData& b,int32_t index,V3 minimum,V3 maximum,V3 axis,unsigned depth=0){
    demand(depth<64&&b.bspNodes.size()<1000000,"Portal BSP rebuild resource limit");
    const auto faces=b.bspNodes[index].faces;
    if(faces.empty()){const auto children=b.bspNodes[index].children;for(auto child:children)if(child>=0)split(b,child,minimum,maximum,axis,depth+1);return;}
    if(faces.size()<10)return;
    V3 position=minimum;for(unsigned n=0;n<3;++n)if(axis[n]==0)position[n]=0;
    float best=10;V3 bestPoint{},bestNormal{};size_t iterations=0;
    do {
        demand(++iterations<=1000000,"Portal BSP split search resource limit");unsigned count[2]={0,0};
        for(auto face:faces){const auto mask=sides(b,face,position,axis);for(unsigned n=0;n<2;++n)if(mask&(1u<<n))++count[n];}
        // Original tests positive then negative ratios, retaining the first
        // strictly better plane; both sides compare against0.5, not each other.
        for(unsigned n=0;n<2;++n){const float ratio=float(count[n])/float(faces.size());const float distance=std::fabs(ratio-.5f);
            if(distance<best){best=distance;bestPoint=position;bestNormal=axis;}}
        position+=axis;
    }while(position.x<=maximum.x&&position.y<=maximum.y&&position.z<=maximum.z);
    demand(best!=10,"Original portal BSP found no split plane");
    b.bspNodes[index].planePoint=bestPoint;b.bspNodes[index].planeNormal=bestNormal;
    std::array<std::vector<uint32_t>,2> lists;
    for(auto face:faces){const auto mask=sides(b,face,bestPoint,bestNormal);for(unsigned n=0;n<2;++n)if(mask&(1u<<n))lists[n].push_back(face);}
    for(unsigned n=0;n<2;++n)if(!lists[n].empty()){
        const auto child=int32_t(b.bspNodes.size());b.bspNodes.push_back({{0,0,0},{0,0,0},std::move(lists[n]),{-1,-1}});b.bspNodes[index].children[n]=child;
    }
    b.bspNodes[index].faces.clear(); // New children split on the NEXT pass.
}
}
void rebuildPortalMeshBsp(PortalMeshData& mesh){
    auto& b=mesh.bsp;b.vertices.clear();b.faces.clear();b.bspFaces.clear();b.bspNodes.clear();
    b.declaredFaceReferences=0;b.declaredChildNodes=0;mesh.rebuilt=true;
    if(mesh.portals.empty())return;
    b.bspNodes.push_back({{0,0,0},{0,0,0},{},{-1,-1}});
    for(uint32_t p=0;p<mesh.portals.size();++p){const auto& polygon=mesh.portals[p];
        demand(polygon.size()>=2,"Portal fan requires at least two vertices");const auto start=uint32_t(b.vertices.size());
        for(auto v:polygon)b.vertices.push_back({v,uint16_t(p),{}});
        for(uint32_t n=1;n<polygon.size()-1;++n){const auto normal=faceNormal(polygon[0],polygon[n],polygon[n+1]);
            b.bspNodes[0].faces.push_back(uint32_t(b.bspFaces.size()));b.bspFaces.push_back({normal,0,{start,start+n,start+n+1},p});}
    }
    auto extent=b.maximum-b.minimum;
    // Original computes a length and discards it before the split sequence.
    volatile double unused=std::sqrt(double(dot(extent,extent)));(void)unused;
    const auto axis=[&](unsigned n){V3 value{};value[n]=1;split(b,0,b.minimum,b.maximum,value);};
    axis(1);axis(1);if(extent.y>100){axis(1);axis(1);}
    for(unsigned n=0;n<3;++n){axis(2);axis(0);}
    size_t passes=0;
    for(;;){demand(++passes<=1000000,"Portal BSP pass resource limit");const bool z=extent.z>100,x=extent.x>100;
        if(z){axis(2);axis(2);}if(x){axis(0);axis(0);}if(!x&&!z)break;extent-=V3{100,100,100};}
    b.declaredChildNodes=uint32_t(b.bspNodes.size()-1);
    for(const auto& node:b.bspNodes)b.declaredFaceReferences+=uint32_t(node.faces.size());
}
}
