// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/barbed_wire.hpp"
// Included after the shared serialized mesh/terrain fixture helpers in core.cpp.
static void barbedWireTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
    using namespace bf;
    const std::string settings="ObjectTemplate.HasArmor 1\nObjectTemplate.HitPoints 30\nObjectTemplate.MaxHitPoints 30\n";
    test("Obstacle profile retains original soldier default slowdown and authored health",[&]{
        auto p=SoldierObstacleProfile::load(settings);check(p.slowDownMod==.4f&&p.armor.hitpoints==30&&p.armor.maxHitpoints==30);
        auto q=SoldierObstacleProfile::load(settings+"ObjectTemplate.setSlowDownMod 0.3\n");check(q.slowDownMod==.3f);
        bool rejected=false;try{SoldierObstacleProfile::load("ObjectTemplate.HitPoints 30\n");}catch(const std::exception&){rejected=true;}check(rejected);
    });
    test("Obstacle notification suppresses solid response and consumes slowdown only once",[&]{
        SoldierObstacleContacts s;s.configure(SoldierObstacleProfile::load(settings));check(s.consumeMovementScale()==1);
        check(!s.contact(100,5));check(!s.contact(100,5));check(s.contacts==2&&s.damageEvents==1&&s.armor()->hitpoints==25);
        check(s.consumeMovementScale()==.4f&&s.consumeMovementScale()==1);
        check(!s.contact(101,5)&&s.damageEvents==2&&s.armor()->hitpoints==20);
    });
    test("Obstacle damage shares strict Armor collision-history expiration",[&]{
        SoldierObstacleContacts s;s.configure(SoldierObstacleProfile::load(settings));s.contact(100,5);
        s.updateCollisionHistory(1);s.contact(100,5);check(s.damageEvents==1&&s.armor()->hitpoints==25);
        s.updateCollisionHistory(.001f);s.contact(100,5);check(s.damageEvents==2&&s.armor()->hitpoints==20);
    });
    test("Obstacle direct damage reaches shared Armor destruction without vehicle lifetime",[&]{
        SoldierObstacleContacts s;s.configure(SoldierObstacleProfile::load(settings));
        for(uint64_t i=1;i<=6;++i)s.contact(i,5);
        check(s.damageEvents==6&&s.armor()->hitpoints==0&&s.armor()->destroyed&&s.armor()->destructionCount==1);
        s.updateCollisionHistory(20);check(!s.armor()->removed&&s.armor()->opacity==255);
    });
    test("Obstacle slowdown scales both movement axes before the original cap",[&]{
        SoldierObstacleContacts s;s.contact(1,5);SoldierMotion m;for(unsigned i=0;i<7;++i)m.advance(1,1);
        auto v=m.velocity(0,false,1,1,s.consumeMovementScale());check(std::fabs(v.forward-2.4f)<.000001f&&v.strafe==1.6f);
        auto normal=m.velocity(0,false,1,1,s.consumeMovementScale());check(std::fabs(std::hypot(normal.forward,normal.strafe)-6)<.000001f);
    });
    test("Obstacle collision callback retains original speed gate and skips support impulses",[&]{
        for(float speed:{0.f,1.f}) {
            SoldierObstacleContacts obstacle;obstacle.configure(SoldierObstacleProfile::load(settings));
            SoldierCollisionPoints points;SoldierObjectSweep sweep{{0,0,0},{0,0,0},{speed,0,0},{0,0,0},matrix_identity_float3x3,1.f/30,{1,0},true,false};
            SoldierObjectCalls calls;unsigned queries=0,impulses=0,second=0;
            calls.query=[&](V3,V3,uint32_t)->std::optional<ObjectGeometryHit>{if(queries++)return {};return ObjectGeometryHit{{0,0,0},{-1,0,0},-.1f,-.1f,120};};
            calls.firstTangentSpeed=[&](V3){return V3{speed,0,0};};calls.secondTangentSpeed=[](V3){return V3{0,0,0};};
            calls.firstPosition=calls.secondPosition=[]{return V3{0,0,0};};
            calls.firstCollision=[&](const auto&){return obstacle.contact(1,5);};calls.secondCollision=[&](const auto&){++second;return true;};
            calls.firstImpulse=[&](const auto&){++impulses;};
            const auto accepted=visitSoldierObjectContacts(points,sweep,calls);
            check(second==0);check(speed==0?(accepted==1&&impulses==1&&obstacle.contacts==0):(accepted==0&&impulses==0&&obstacle.contacts==1));
        }
    });
    test("Original obstacle type crosses a mesh which still blocks as ordinary scenery",[&]{
        auto terrain=previewTerrain();ContactMaterials materials;Scene scene;
        auto mesh=decodeStandardMesh(meshWithCollision({collisionFixture(),collisionFixture()}));
        mesh.bounds={V3{0,-2,-2},V3{0,2,2}};scene.meshes.emplace("wire",std::move(mesh));
        scene.instances.push_back({"wire",transform(V3{100,11,100},V3{0,0,0},V3{1,2,20}),"wire",false,"obstacle",1,1,5});
        SoldierPreview wire(terrain,scene,materials,100,1,V3{103,11,100});wire.configureObstacles(settings);
        scene.instances[0].type="simpleobject";SoldierPreview fence(terrain,scene,materials,100,1,V3{103,11,100});
        for(unsigned i=0;i<120;++i){wire.step(1,0,false,-1.57079632679f);fence.step(1,0,false,-1.57079632679f);}
        check(wire.stoppedReason().empty()&&wire.obstacleContacts()>0&&wire.obstacleDamageEvents()>0&&wire.obstacleArmor()->hitpoints<30);
        check(wire.state().physics.position.x<98&&wire.objectContacts()==0);
        check(fence.obstacleContacts()==0&&fence.objectContacts()>0&&fence.state().physics.position.x>100);
    });
}
