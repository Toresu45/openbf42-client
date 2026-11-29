// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/explosion.hpp"
#include "../src/soldier_orientation.hpp"
static void explosionTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
    using namespace bf;
    auto close=[](float a,float b,float epsilon=1e-5f){return std::fabs(a-b)<epsilon;};
    auto identity=[](float x){return x;};
    test("Soldier blast animation request retains timing, speed and support gates",[&]{
        using A=SoldierExplosionAnimation;
        check(originalSoldierExplosionRadiusCut==.5f&&originalSoldierExplosionUpForce==5.f);
        auto run=[](double t,bool mounted,uint16_t support,bool excluded,V3 velocity){
            return originalSoldierExplosionAnimation(t,0,mounted,support,excluded,velocity,V3{0,0,1});};
        check(run(.199,false,0,false,V3{0,0,9})==A::Forward);
        check(run(.2,false,0,false,V3{0,0,9})==A::None);
        check(run(0,false,0,false,V3{0,0,8})==A::None);
        check(run(0,false,0,false,V3{0,0,-9})==A::Backward);
        check(run(0,false,0,false,V3{9,0,0})==A::Backward);
        check(run(0,true,0,false,V3{0,0,9})==A::None);
        check(run(0,false,0x10,false,V3{0,0,9})==A::None);
        check(run(0,false,0,true,V3{0,0,9})==A::None);
    });
    test("Dead fast-motion state has no recent blast gate but retains exclusions",[&]{
        using A=SoldierExplosionAnimation;
        auto run=[](V3 v,uint16_t support=0,bool excluded=false,bool mounted=false){
            return originalSoldierExplosionAnimation(100,-1000,mounted,support,excluded,v,V3{0,0,1},true);};
        check(run(V3{0,0,8})==A::None);
        check(run(V3{0,0,std::nextafter(8.f,9.f)})==A::Forward);
        check(run(V3{9,0,0})==A::Backward);
        check(run(V3{0,0,-9})==A::Backward);
        check(run(V3{0,0,9},0x10)==A::None);
        check(run(V3{0,0,9},0,true)==A::None);
        check(run(V3{0,0,9},0,false,true)==A::None);
    });
    test("Dead blast orientation preserves up and handles degenerate bases",[&]{
        auto a=alignDeadSoldierToVelocity(matrix_identity_float3x3,V3{9,3,9},false);
        check(close(a.columns[2].x,std::sqrt(.5f))&&close(a.columns[2].z,std::sqrt(.5f)));
        check(simd::all(a.columns[1]==V3{0,1,0}));
        auto b=alignDeadSoldierToVelocity(matrix_identity_float3x3,V3{9,3,-9},true);
        check(b.columns[2].x<0&&b.columns[2].z>0&&simd::all(b.columns[1]==V3{0,1,0}));
        auto c=alignDeadSoldierToVelocity(matrix_identity_float3x3,V3{0,9,0},false);
        check(simd::all(c.columns[0]==V3{0,0,0})&&simd::all(c.columns[2]==V3{0,1,0}));
    });
    test("Vehicle blast keeps damage falloff separate from target-scaled force",[&]{
        ExplosionParameters p{{0,0,0},10,100,200,1};ExplosionTarget t;
        t.world.columns[3].xyz={3,4,0};t.boundingRadius=2;t.forceModifier=.5f;t.rootHasPhysics=true;
        auto r=originalExplosionOnObject(p,t,1,identity,{});
        check(r.queueDamage&&r.applyAcceleration&&r.damage==50);
        check(close(r.acceleration.x,3.1622777f)&&close(r.acceleration.y,9.486833f));
        check(close(r.point.x,1.8f)&&close(r.point.y,2.4f));
        t.world.columns[3].xyz={1.5f,2,0};auto nearer=originalExplosionOnObject(p,t,1,identity,{});
        check(nearer.damage==75&&simd::length(r.acceleration-nearer.acceleration)<1e-6f);
        auto material=originalExplosionOnObject(p,t,.25f,identity,{});
        check(material.damage==18.75f&&simd::length(material.acceleration-nearer.acceleration)==0);
    });
    test("Blast strict radius, excluded Armor and zero damage suppress forces",[&]{
        ExplosionParameters p{{0,0,0},10,100,200,1};ExplosionTarget t;t.rootHasPhysics=true;
        t.world.columns[3].xyz={10,0,0};check(!originalExplosionOnObject(p,t,1,identity,{}).queueDamage);
        t.world.columns[3].xyz={5,0,0};t.excludedArmor=true;check(!originalExplosionOnObject(p,t,1,identity,{}).queueDamage);
        t.excludedArmor=false;auto r=originalExplosionOnObject(p,t,0,identity,{});check(!r.queueDamage&&!r.applyAcceleration);
        r=originalExplosionOnObject(p,t,1,[](float){return 0;},{});check(!r.queueDamage&&!r.applyAcceleration);
    });
    test("Zero-radius smoke expiration excludes even a coincident armored target",[&]{
        ExplosionParameters p{{2,3,4},0,100,200,1};ExplosionTarget t;t.rootHasPhysics=true;
        for(auto delta:{V3{0,0,0},V3{0,.1f,0}}){
            t.world.columns[3].xyz=p.position+delta;
            auto r=originalExplosionOnObject(p,t,1,{},{});
            check(!r.queueDamage&&!r.applyAcceleration&&simd::all(r.point==p.position));
        }
        t.soldier=SoldierExplosionInputs{1,0,.5f,5};t.world.columns[3].xyz=p.position;
        check(!originalExplosionOnObject(p,t,1,{},{}).queueDamage);
    });
    test("Blast dominant basis ties and force cap follow original branches",[&]{
        ExplosionParameters p{{0,0,0},10,100,200,1};ExplosionTarget t;t.rootHasPhysics=true;t.forceMaximum=3;
        t.world.columns[3].xyz={3,3,0};auto r=originalExplosionOnObject(p,t,1,identity,{});
        check(r.acceleration.x>r.acceleration.y&&close(simd::length(r.acceleration),3));
        t.world.columns[3].xyz={0,3,3};r=originalExplosionOnObject(p,t,1,identity,{});
        check(r.acceleration.z>r.acceleration.y&&close(simd::length(r.acceleration),3));
        t.world.columns[3].xyz={-3,0,0};r=originalExplosionOnObject(p,t,1,identity,{});
        check(r.acceleration.x==-3&&r.acceleration.y==0);
    });
    test("Near-centre blast uses terrain normal and child damage keeps explosion point",[&]{
        ExplosionParameters p{{2,3,4},10,100,200,1};ExplosionTarget t;
        t.world.columns[3].xyz=p.position;t.rootHasPhysics=true;
        unsigned normalCalls=0;auto normal=[&](V3 x){++normalCalls;check(simd::all(x==p.position));return V3{0,2,0};};
        auto r=originalExplosionOnObject(p,t,1,identity,normal);
        check(normalCalls==1&&r.acceleration.y==20&&r.damage==100&&simd::all(r.point==p.position));
        t.rootHasPhysics=false;t.world.columns[3].x+=5;t.boundingRadius=1;
        r=originalExplosionOnObject(p,t,1,identity,{});check(r.damage==50&&!r.applyAcceleration&&simd::all(r.point==p.position));
    });
    test("Soldier blast uses exposure underwater and active force radius settings",[&]{
        ExplosionParameters p{{0,0,0},10,100,200,1};ExplosionTarget t;t.rootHasPhysics=true;
        t.world.columns[3].xyz={5,0,0};t.soldier=SoldierExplosionInputs{.5f,1,.5f,2};
        auto r=originalExplosionOnObject(p,t,1,[](float x){return x*.5f;},{});
        check(r.damage==12.5f&&close(simd::length(r.acceleration),.5f)&&r.acceleration.y>0);
        t.soldier->forceRadiusFraction=.49f;r=originalExplosionOnObject(p,t,1,identity,{});
        check(r.queueDamage&&r.applyAcceleration&&simd::length(r.acceleration)==0);
        t.soldier->exposure=0;r=originalExplosionOnObject(p,t,1,identity,{});check(!r.queueDamage);
    });
    test("Soldier blast sample counts preserve standing half exposure",[&]{
        unsigned objectCalls=0,terrainCalls=0;
        ExplosionExposureQueries q;
        q.objectBlocked=[&](V3,V3){++objectCalls;return false;};
        q.terrainBlocked=[&](V3,V3){++terrainCalls;return false;};
        check(originalSoldierExplosionExposure(0,V3{10,1,20},V3{0,0,0},q)==.5f);
        check(objectCalls==9&&terrainCalls==9);
        check(originalSoldierExplosionExposure(1,V3{10,1,20},V3{0,0,0},q)==1);
        check(originalSoldierExplosionExposure(2,V3{10,1,20},V3{0,0,0},q)==1);
        check(objectCalls==21&&terrainCalls==21);
    });
    test("Blast exposure tests object first and reverses descending terrain segments",[&]{
        unsigned i=0,terrainCalls=0;std::array<V3,3> expected={V3{10,.3f,20},V3{9.5f,.3f,20},V3{10.5f,.3f,20}};
        ExplosionExposureQueries q;
        q.objectBlocked=[&](V3 start,V3 direction){check(simd::length(start+direction-expected[i])<1e-6f);return ++i==2;};
        q.terrainBlocked=[&](V3 start,V3 direction){++terrainCalls;check(direction.y>0&&close(start.y,.3f));return false;};
        check(close(originalSoldierExplosionExposure(2,V3{10,1,20},V3{0,2,0},q),2.f/3));
        check(i==3&&terrainCalls==2);
    });
    test("Blast damage double buffer preserves order and defers recursive chain damage",[&]{
        ExplosionDamageQueue queue;queue.enqueue({1,10,{1,2,3}});queue.enqueue({2,20,{4,5,6}});
        std::vector<uint64_t> seen;
        queue.drain([&](const ExplosionDamageRecord& r){seen.push_back(r.object);if(r.object==1)queue.enqueue({3,30,{7,8,9}});});
        check((seen==std::vector<uint64_t>{1,2})&&queue.pending()==1);
        queue.drain([&](const ExplosionDamageRecord& r){seen.push_back(r.object);check(r.damage==30&&r.point.z==9);});
        check((seen==std::vector<uint64_t>{1,2,3})&&queue.pending()==0);
        ExplosionParameters p{{1,2,3},10,100,20,1};auto request=explosionSphereRequest(p);
        check(request.requiredFlags==0x02000000&&request.radius==10&&request.kind==CollisionCandidateRequest::Kind::Sphere);
    });
}
