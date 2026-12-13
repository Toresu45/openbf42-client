// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/explosion_queries.hpp"
static void explosionQueryTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
    using namespace bf;
    auto flat=[](uint16_t h){Terrain t;t.side=8;t.worldSize=8;t.yScale=256;t.heightSamples.assign(64,h);return t;};
    test("Original terrain ray preserves one-sided planes and strict start point",[&]{
        auto t=flat(100);
        auto hit=originalHeightMapRay(t,V3{2.3f,200,3.4f},V3{2.3f,0,3.4f},V3{0,-200,0});
        check(hit&&hit->y==100&&hit->x==2.3f&&hit->z==3.4f);
        check(!originalHeightMapRay(t,V3{2.3f,0,3.4f},V3{2.3f,200,3.4f},V3{0,200,0}));
        check(!originalHeightMapRay(t,V3{2.3f,100,3.4f},V3{2.3f,0,3.4f},V3{0,-100,0}));
        check(!originalHeightMapRay(t,V3{2.3f,200,3.4f},V3{4.3f,200,3.4f},V3{2,0,0}));
    });
    test("HeightMap vertical branch is a ray and wrapped samples are retained",[&]{
        auto t=flat(100);
        auto hit=originalHeightMapRay(t,V3{-1.5f,200,11.5f},V3{-1.5f,190,11.5f},V3{0,-10,0});
        check(hit&&hit->x==-1.5f&&hit->y==100&&hit->z==11.5f);
    });
    test("Terrain wrapper keeps translation, one-sided normal and raw zero sea floor",[&]{
        auto t=flat(100);
        check(originalExplosionTerrainBlocked(t,V3{2.3f,200,3.4f},V3{2.3f,200,3.4f},V3{0,-200,0}));
        check(!originalExplosionTerrainBlocked(t,V3{2.3f,-200,3.4f},V3{2.3f,200,3.4f},V3{0,-200,0}));
        check(!originalExplosionTerrainBlocked(t,V3{2.3f,200,3.4f},V3{2.3f,0,3.4f},V3{0,200,0}));
        t=flat(0);t.seaFloorLevel=500;
        check(!originalExplosionTerrainBlocked(t,V3{2,10,3},V3{2,10,3},V3{3,0,0}));
    });
    test("HeightMap cell traversal finds uphill occlusion in each horizontal direction",[&]{
        auto t=flat(0);
        for(unsigned z=0;z<8;++z)t.heightSamples[z*8+4]=10;
        for(float z:{2.25f,3.75f}) {
            auto a=originalHeightMapRay(t,V3{1,1,z},V3{7,1,z},V3{6,0,0});
            auto b=originalHeightMapRay(t,V3{7,1,z},V3{1,1,z},V3{-6,0,0});
            check(a&&b&&std::fabs(a->x-3.1f)<1e-5f&&std::fabs(b->x-4.9f)<1e-5f);
        }
        t=flat(0);for(unsigned x=0;x<8;++x)t.heightSamples[4*8+x]=10;
        for(float x:{2.25f,3.75f}) {
            auto a=originalHeightMapRay(t,V3{x,1,1},V3{x,1,7},V3{0,0,6});
            auto b=originalHeightMapRay(t,V3{x,1,7},V3{x,1,1},V3{0,0,-6});
            check(a&&b&&std::fabs(a->z-3.1f)<1e-5f&&std::fabs(b->z-4.9f)<1e-5f);
        }
    });
    test("Blast object query shares original predicate and includes wire material 90",[&]{
        CollisionMeshData wall;wall.minimum={0,-2,-2};wall.maximum={0,2,2};
        for(auto p:{V3{0,-2,-2},V3{0,2,-2},V3{0,0,2}})wall.vertices.push_back({p,90,{0,0}});
        wall.bspFaces={{{-1,0,0},0,{0,1,2},90}};wall.bspNodes={{{0,0,0},V3{0,0,0},{0},{-1,-1}}};
        std::vector<CollisionMeshData> meshes{wall};uint32_t selection=0;MeshCollisionBinding binding(meshes,selection);
        ObjectNode root;root.flags=ObjectNode::rootFlag|0x200;root.geometry=&binding.geometry;root.cachedBoundingRadius=3;
        CollisionTraversalContext context;
        check(originalExplosionObjectBlocked(V3{-1,0,0},V3{2,0,0},{&root},nullptr,context));
        check(!originalExplosionObjectBlocked(V3{-1,0,0},V3{2,0,0},{&root},&root,context));
        root.templateClass=0x9493;check(!originalExplosionObjectBlocked(V3{-1,0,0},V3{2,0,0},{&root},nullptr,context));
        check(selection==0);
    });
}
