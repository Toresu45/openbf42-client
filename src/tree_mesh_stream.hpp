// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "collision_mesh.hpp"
#include "geometry_bounds.hpp"
namespace bf {
struct TreeMeshBlock {uint32_t indexStart,faces;std::string texture;};
struct TreeMeshStream {
    GeometryBounds bounds,billboardBounds;
    std::array<std::vector<TreeMeshBlock>,4> groups;
    CollisionMeshData collision;
    uint32_t angles=0,vertices=0,indices=0;
    size_t vertexOffset=0,indexOffset=0;
};
inline TreeMeshStream readTreeMeshStream(const Bytes& bytes){
    Reader r{bytes};TreeMeshStream tree;
    demand(r.u32()==3,"Unsupported TreeMesh version");r.u32();tree.angles=r.count(64);
    auto vector=[&]()->simd::float3{const float x=r.f32(),y=r.f32(),z=r.f32();return {x,y,z};};
    tree.bounds={vector(),vector()};tree.billboardBounds={vector(),vector()};
    for(auto& group:tree.groups){
        const auto count=r.count(1024);
        for(uint32_t i=0;i<count;++i){
            const auto start=r.u32(),faces=r.count(1000000);
            group.push_back({start,faces,r.string()});
        }
    }
    tree.collision=readCollisionMesh(r,bytes.size());
    tree.vertices=r.count(65536);tree.vertexOffset=r.p;r.skip(size_t(tree.vertices)*44);
    tree.indices=r.count(10000000);tree.indexOffset=r.p;r.skip(size_t(tree.indices)*2);
    return tree;
}
}
