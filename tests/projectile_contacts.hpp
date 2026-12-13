// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/projectile_contacts.hpp"
static void projectileContactTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
    using namespace bf;using V=simd::float3;
    auto flat=[](uint16_t height,float water){Terrain t;t.side=4;t.worldSize=4;t.yScale=256;t.waterLevel=water;t.heightSamples.assign(16,height);t.heights.assign(16,float(height));t.loadMaterialMap(Bytes(16,2),4);return t;};
    test("Point projectile sweep keeps separately rounded root displacements and child offset",[]{
        PointProjectileFrame f;f.position={3,0,0};f.rootPosition={2,0,0};f.velocity={16777216,0,0};f.seconds=.1f;
        auto sweep=originalPointProjectileSweep(f,V{16777215,0,0});check(sweep.displacement.x==1.125f&&sweep.start.x==1.875f);
    });
    test("Point projectile requests face LOD one, material zero, and target tangent speed",[]{
        PointProjectileFrame f;f.position=f.rootPosition={10,0,0};f.velocity={10,0,0};f.seconds=1;PointProjectileContacts contacts;unsigned faces=0,tangents=0;
        contacts.considerObject(f,7,V{4,5,6},V{1,0,0},[&](uint8_t lod,V start,V delta,uint32_t material)->std::optional<CollisionMeshHit>{
            ++faces;check(lod==1&&material==0&&start.x==1&&delta.x==9);return CollisionMeshHit{V{5,0,0},V{-2,0,0},-5,-5,45,0};},[&](V point){++tangents;check(point.x==5);return V{3,2,1};});
        check(faces==1&&tangents==1);auto hit=contacts.take();check(hit&&hit->target==7&&hit->relativeVelocity.x==7&&hit->relativeVelocity.y==-2&&hit->relativeVelocity.z==-1);
        check(hit->normal.x==-2&&hit->relativePoint().x==-5&&hit->targetPosition.y==5&&hit->targetMaterial==45);check(!contacts.pending()&&!contacts.take());
    });
    test("Point projectile keeps greatest squared distance and preserves equal-hit order",[]{
        PointProjectileFrame f;f.position=f.rootPosition={10,0,0};f.velocity={10,0,0};f.seconds=1;PointProjectileContacts contacts;
        auto add=[&](uint64_t owner,float x,uint32_t material){contacts.considerObject(f,owner,{}, {},[=](uint8_t,V,V,uint32_t)->std::optional<CollisionMeshHit>{return CollisionMeshHit{V{x,0,0},V{-1,0,0},0,0,material,0};},[](V){return V{0,0,0};});};
        add(1,8,45);add(2,2,45);add(3,2,45);add(4,0,90);check(contacts.pending()->target==2&&contacts.pending()->squaredDistance==64);
        check(!originalPointProjectileSolidMaterial(90)&&originalPointProjectileSolidMaterial(0)&&originalPointProjectileSolidMaterial(37));
    });
    test("Point terrain ray is one-sided and rejects intersections beyond the endpoint",[flat]{
        auto terrain=flat(10,5);auto hit=originalPointProjectileTerrainRay(terrain,V{1,12,1},V{0,-14,0});
        check(hit&&hit->point.y==10&&hit->normal.y==1&&hit->normalDistance==-12&&hit->material==2);
        check(!originalPointProjectileTerrainRay(terrain,V{1,-2,1},V{0,14,0}));
        check(!originalPointProjectileTerrainRay(terrain,V{1,30,1},V{0,-10,0}));
    });
    test("Point terrain above water terminates water checks and preserves material",[flat]{
        auto terrain=flat(10,5);PointProjectileFrame f;f.position=f.rootPosition={1,-2,1};f.velocity={0,-14,0};f.seconds=1;PointProjectileContacts contacts;
        auto immersion=contacts.considerTerrain(f,terrain,0);auto hit=contacts.take();check(immersion&&*immersion==0&&hit&&hit->target==0&&hit->targetMaterial==2&&hit->point.y==10&&hit->relativePoint().y==12);
    });
    test("Point water hit wins over submerged raw terrain without sea-floor substitution",[flat]{
        auto terrain=flat(0,10);terrain.seaFloorLevel=50;PointProjectileFrame f;f.position=f.rootPosition={1,-2,1};f.velocity={0,-14,0};f.seconds=1;PointProjectileContacts contacts;
        auto immersion=contacts.considerTerrain(f,terrain,0);auto hit=contacts.take();check(immersion&&*immersion==12&&hit&&hit->targetMaterial==1&&hit->point.y==10&&hit->normal.y==1&&hit->normalDistance==12);
        auto raw=originalPointProjectileTerrainRay(terrain,V{1,12,1},V{0,-14,0});check(raw&&std::fabs(raw->point.y)<1e-6f);
    });
    test("Point water cannot replace an earlier object and does not write immersion when losing",[flat]{
        auto terrain=flat(0,10);PointProjectileFrame f;f.position=f.rootPosition={1,-2,1};f.velocity={0,-14,0};f.seconds=1;PointProjectileContacts contacts;
        contacts.considerObject(f,8,{}, {},[](uint8_t,V,V,uint32_t)->std::optional<CollisionMeshHit>{return CollisionMeshHit{V{1,11,1},V{0,1,0},0,0,45,0};},[](V){return V{0,0,0};});
        auto immersion=contacts.considerTerrain(f,terrain,0);check(immersion&&*immersion==0&&contacts.pending()->target==8);
    });
    test("Point terrain collision-group bit skips every land/water write",[flat]{
        auto terrain=flat(10,5);PointProjectileFrame f;f.position=f.rootPosition={1,-2,1};f.velocity={0,-14,0};f.seconds=1;PointProjectileContacts contacts;
        check(!contacts.considerTerrain(f,terrain,1)&&!contacts.pending());check(contacts.considerTerrain(f,terrain,2).has_value()&&contacts.pending());
    });
}
