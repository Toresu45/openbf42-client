// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/soldier_health.hpp"
#include <cmath>
#include <limits>

static void soldierHealthTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
    using namespace bf;
    auto close=[](float a,float b,float epsilon=1e-5f){return std::fabs(a-b)<epsilon;};
    DamageMaterials materials;
    materials.materials[0]={0,0,1};materials.materials[1]={1,1,1};
    materials.materials[41]={41,41,1};
    materials.cells[{0,41}]=1;materials.cells[{1,41}]=1;
    ArmorParameters armor;armor.speedMod=.5f;armor.angleMod=1;armor.damageFromWater=true;

    test("Soldier Armor script retains original health, impact and water settings",[&]{
        auto p=loadSoldierArmor("ObjectTemplate.hasArmor 1\nObjectTemplate.hitPoints 30\n"
            "ObjectTemplate.maxHitPoints 30\nObjectTemplate.speedMod 0.5\nObjectTemplate.angleMod 1\n"
            "ObjectTemplate.damageFromWater 1\nObjectTemplate.waterDamageDelay 90\n"
            "ObjectTemplate.hpLostWhileDamageFromWater 1\nbeginRem\nObjectTemplate.hitPoints 999\nendRem\n");
        check(p.enabled&&p.hitpoints==30&&p.maxHitpoints==30&&p.speedMod==.5f&&p.angleMod==1);
        check(p.damageFromWater&&p.waterDamageDelay==90&&p.hpLostWhileDamageFromWater==1);
    });
    test("Soldier terrain damage subtracts eight and uses a strict one-point gate",[&]{
        SoldierImpact i;i.velocity={0,-8,0};
        check(soldierTerrainDamage(materials,armor,i)==0);
        i.velocity.y=-9;check(soldierTerrainDamage(materials,armor,i)==0); // .5 filtered
        auto p=armor;p.speedMod=1;
        check(soldierTerrainDamage(materials,p,i)==0); // exactly 1 filtered
        i.velocity.y=-std::nextafter(9.f,10.f);check(soldierTerrainDamage(materials,p,i)>1);
        i.velocity.y=-10;check(soldierTerrainDamage(materials,armor,i)==2);
    });
    test("Soldier water impact squares angle and retains sub-one-point damage",[&]{
        SoldierImpact i;i.velocity={0,-8,6};
        // Speed 10, residual 2, cos(angle) .8: land=2*.8^3, water=2*.8^2.
        check(close(soldierTerrainDamage(materials,armor,i),1.024f));
        i.attackerMaterial=1;check(close(soldierTerrainDamage(materials,armor,i),1.28f));
        i.velocity={0,-9,0};check(soldierTerrainDamage(materials,armor,i)==.5f);
        auto p=armor;p.damageFromWater=false;check(soldierTerrainDamage(materials,p,i)==0);
    });
    test("Soldier impact height blends angle then applies kit damping twice",[&]{
        SoldierImpact i;i.velocity={0,-8,6};i.lastCollisionHeight=2.5f;
        // Original height=(last-current)-1=1.5: angle factor (.512+1)/2=.756.
        check(close(soldierTerrainDamage(materials,armor,i),3.402f));
        i.kitDamping=.25f;check(close(soldierTerrainDamage(materials,armor,i),1.512f));
        i.lastCollisionHeight=4;i.kitDamping=.5f;
        check(soldierTerrainDamage(materials,armor,i)==4.5f); // full angle, (3*.5)^2
        i.soldierY=3;i.kitDamping=1;check(close(soldierTerrainDamage(materials,armor,i),1.024f));
    });
    test("Soldier impact speed blends grazing damage over residual ten to thirty",[&]{
        SoldierImpact i;i.velocity={18,0,0};
        check(soldierTerrainDamage(materials,armor,i)==0); // residual ten retains zero angle
        i.velocity.x=20;check(close(soldierTerrainDamage(materials,armor,i),7.2f));
        i.velocity.x=38;check(soldierTerrainDamage(materials,armor,i)==450);
        i.velocity.x=40;check(soldierTerrainDamage(materials,armor,i)==512);
    });
    test("Soldier object impacts preserve full speed unless both own nodes project it",[&]{
        SoldierImpact i;i.velocity={10,0,0};
        check(soldierObjectDamage(materials,armor,i)==50);
        i.attackerVelocity=V3{5,999,0};i.defenderVelocity=V3{17,-999,0};
        check(soldierObjectDamage(materials,armor,i)==98); // (5+max(17-8,0))^2*.5
        i.defenderVelocity=V3{-17,-999,0};check(soldierObjectDamage(materials,armor,i)==98);
        i.defenderVelocity=V3{7,0,0};check(soldierObjectDamage(materials,armor,i)==12.5f);
        i.defenderVelocity.reset();check(soldierObjectDamage(materials,armor,i)==0);
        i.velocity.x=std::nextafter(8.f,0.f);i.defenderVelocity=V3{100,0,0};
        check(soldierObjectDamage(materials,armor,i)==0); // notification threshold precedes projection
    });
    test("Soldier object angular modifier and material table retain distinct roles",[&]{
        SoldierImpact i;i.velocity={10,0,0};auto p=armor;p.angleMod=0;
        check(soldierObjectDamage(materials,p,i)==0);
        p.angleMod=.25f;check(soldierObjectDamage(materials,p,i)==12.5f);
        auto m=materials;m.materials[0].damage=3;m.cells[{0,41}]=.25f;
        i.velocity={0,-12,0};i.kitDamping=2;
        check(soldierTerrainDamage(m,armor,i)==24); // .5*4^2 * material(.25*3) * 2 * 2
        m.cells[{0,41}]=0;check(soldierTerrainDamage(m,armor,i)==0);
    });
    test("Soldier damage animation inputs consume retained skeleton direction and head",[&]{
        auto h=soldierDamageHit(V3{0,0,1},8,8,V3{0,0,7});check(h.back&&h.head);
        h=soldierDamageHit(V3{0,0,1},4,8,V3{0,0,-7});check(!h.back&&!h.head);
        h=soldierDamageHit(V3{0,0,1},-1,8,V3{0,0,7});check(!h.back&&!h.head);
        h=soldierDamageHit(V3{1,0,0},4,8,V3{7,0,0});check(h.back&&!h.head);
        h=soldierDamageHit(V3{0,0,1},8,8,V3{0,0,0});check(!h.back&&h.head);
    });
    test("Soldier living hit animations preserve explosion and dead gates",[&]{
        auto run=[](bool dead,float damage,unsigned pose,bool explosion,bool back){
            return soldierDamageAnimation(dead,false,damage,pose,0,false,false,false,explosion,back,false,{});};
        auto r=run(false,1,0,false,false);check(r.lower.empty()&&r.upper=="Ub_HitChestStand"&&r.stopClimbing&&!r.died);
        check(run(false,1,1,false,true).upper=="Ub_HitBackCrouch");
        check(run(false,1,2,false,true).upper=="Ub_HitLie");
        r=run(false,1,0,true,false);check(r.lower.empty()&&r.upper.empty()&&r.stopClimbing);
        r=run(true,1,0,false,false);check(r.upper.empty()&&!r.stopClimbing);
        r=run(false,0,0,false,false);check(r.upper.empty()&&!r.stopClimbing);
    });
    test("Soldier death prioritizes seat parachute swimming and pose before random",[&]{
        unsigned calls=0;AnimationRandom random=[&]{++calls;return 0;};
        auto run=[&](unsigned pose,uint32_t flags,bool seated,bool parachuting,bool parachuteFall,bool back,bool head){
            return soldierDamageAnimation(false,true,1,pose,flags,seated,parachuting,parachuteFall,false,back,head,random);};
        auto r=run(2,8,true,true,true,true,true);check(r.died&&r.lower.empty()&&r.upper=="Ub_DieInVehicle");
        check(run(2,8,false,true,true,true,true).lower=="Lb_ParachuteDie");
        check(run(2,8,false,false,true,true,true).lower=="Lb_DieSwim");
        check(run(2,0,false,false,true,true,true).lower=="Lb_DieHitGround");
        check(run(2,0,false,false,false,true,true).lower=="Lb_DieLie");
        check(run(1,0,false,false,false,true,true).lower=="Lb_DieBackCrouch");
        check(run(0,0,false,false,false,true,true).lower=="Lb_DieHead");
        check(calls==0);
        r=run(0,0,false,false,false,true,false);
        check(calls==1&&r.lower=="Lb_DieSlow"&&r.upper=="Ub_DieSlow");
        for(unsigned value=1;value<=4;++value){
            r=soldierDamageAnimation(false,true,1,0,0,false,false,false,false,false,false,[=]{return value;});
            check(r.lower==(value==4?"Lb_DieSlow":"Lb_DieChestStand"));
        }
    });
    test("Living explosion landings choose human stand or AI surviving clips",[&]{
        auto r=soldierExplosionLanding(false,"Lb_ExplosionForward",V3{0,1,0},V3{0,0,1},false);
        check(r.lower=="Lb_Stand"&&r.upper=="Ub_StandAim");
        r=soldierExplosionLanding(false,"Lb_ExplosionBackward",V3{0,0,1},V3{0,0,1},true);
        check(r.lower=="Lb_ExplosionLandBackSurvive"&&r.upper=="Ub_ExplosionLandBackSurvive");
        r=soldierExplosionLanding(false,"Lb_ExplosionForward",V3{0,0,1},V3{0,0,1},true);
        check(r.lower=="Lb_ExplosionLandFrontSurvive");
        check(soldierExplosionLanding(false,"Lb_Stand",V3{0,1,0},V3{0,0,1},true).lower.empty());
    });
    test("Dead explosion landing preserves double point-three and float point-one boundaries",[&]{
        auto run=[](const char* state,V3 normal){return soldierExplosionLanding(true,state,normal,V3{0,0,1},false);};
        // .3f is slightly ABOVE the retail double .3, so it enters landing.
        check(run("Lb_ExplosionForward",V3{0,.3f,0}).lower=="Lb_ExplosionLandFront");
        check(run("Lb_ExplosionBackward",V3{0,.3f,0}).upper=="Ub_ExplosionLandBack");
        check(run("Lb_ExplosionForward",V3{0,std::nextafter(.3f,0.f),0}).lower.empty());
        check(run("Lb_ExplosionBackward",V3{0,.1f,1}).lower.empty());
        check(run("Lb_ExplosionBackward",V3{0,std::nextafter(.1f,0.f),1}).lower=="Lb_ExplosionBounceBack");
        check(run("Lb_ExplosionForward",V3{0,0,0}).lower=="Lb_ExplosionBounceFront");
        check(run("Lb_ExplosionBackward",V3{0,0,0}).lower.empty());
        check(run("Lb_ExplosionForward",V3{0,0,1}).lower.empty());
        check(run("Lb_ExplosionForward",V3{0,0,-1}).upper=="Ub_ExplosionBounceFront");
    });
}
