// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/object_armor_equipment166.hpp"
#include "../src/object_engine149.hpp"
#include "../src/object_firearm_life151.hpp"
#include "../src/object_graph.hpp"
#include "../src/object_spring151.hpp"
#include "../src/vehicle_damage.hpp"
#include "../src/passive_vehicle_forces.hpp"
#include <cmath>
#include <functional>
#include <limits>

static void armorEquipmentTests166(const std::function<void(const char*,const std::function<void()>&)>& test){
    using namespace bf;
    auto close=[](float a,float b){return std::fabs(a-b)<1e-5f;};
    test("Firearm armor messages follow linked timers and use the receiver's own period",[&]{
        ObjectFireArmsTemplate151 source;
        ObjectFirearmLife151 gun(source),link(source),owner(source);
        gun.linked=&link;link.linked=&owner;gun.firePeriod=.25f;
        gun.localHumanOrigin=true;gun.messageLocked=true;
        check(!originalFirearmPassesArmorMessage166(gun)&&!gun.localHumanOrigin);
        gun.messageLocked=false;gun.reloadRemaining=10;
        check(originalFirearmPassesArmorMessage166(gun));
        for(float* timer:{&owner.ejectRemaining,&owner.reloadRemaining,&owner.overheatRemaining}){
            *timer=.01f;check(!originalFirearmPassesArmorMessage166(gun));*timer=0;
        }
        owner.fireRemaining=.25f;check(!originalFirearmPassesArmorMessage166(gun));
        owner.fireRemaining=.26f;check(originalFirearmPassesArmorMessage166(gun));
        gun.delayedFirePending=true;check(!originalFirearmPassesArmorMessage166(gun));
        gun.delayedFirePending=false;
        owner.fireRemaining=std::numeric_limits<float>::quiet_NaN();
        check(originalFirearmPassesArmorMessage166(gun));
    });
    test("An engine stops even behind another Armor and independently resumes for an occupied PCO",[&]{
        ObjectEngineState engine{CarEngine{CarEngineSettings{{},60,10,.7f,.3f,1,1}}};
        auto& drive=engine.state();
        ArmorState armor;
        drive.running=true;
        originalHandleEngineArmorMessage166(engine,20,&armor,true);
        check(!drive.running&&!drive.disabled);
        armor.sendingMessage=true;
        originalHandleEngineArmorMessage166(engine,21,&armor,true);
        check(!drive.running&&drive.disabled);
        originalHandleEngineArmorMessage166(engine,19,nullptr,true);
        check(drive.running&&drive.disabled);
        originalHandleEngineArmorMessage166(engine,20,&armor,false);
        originalHandleEngineArmorMessage166(engine,19,&armor,false);
        check(!drive.running&&!drive.disabled);
    });
    test("Spring destruction consumes message 21 and scales the live suspension only for its sender",[&]{
        ObjectSpringTemplate151 definition;definition.strength=8;definition.damping=4;
        ObjectSpring151 spring(definition);
        ArmorState armor;ObjectNode part;std::array<uint8_t,2> flags{0,1};
        auto apply=[&](unsigned m){return originalHandleLeafArmorMessage166(m,&armor,part,{},flags,true,&spring,nullptr,nullptr);};
        check(!apply(19)&&!apply(20)&&apply(21));
        check(!flags[0]&&spring.suspension.strength==8&&spring.suspension.damping==4);
        armor.sendingMessage=true;
        check(apply(21)&&flags[0]&&flags[1]);
        check(spring.suspension.strength==2&&spring.suspension.damping==1);
    });
    test("Wing and floating hull messages retain independent destruction and critical bytes",[&]{
        ObjectNode root;root.flags=ObjectNode::rootFlag;root.cachedBoundingRadius=4;
        ObjectNode part;part.parent=&root;part.world.columns[3].x=2;
        ArmorState armor;armor.sendingMessage=true;
        std::array<uint8_t,2> flags{0,0};
        PassiveVehicleWing wing;wing.authoredWingLift=4;wing.authoredFlapLift=2;
        auto apply=[&](unsigned m,bool hasPhysics,PassiveVehicleWing* w,PassiveVehicleFloater* f){
            return originalHandleLeafArmorMessage166(m,&armor,part,{},flags,hasPhysics,nullptr,w,f);
        };
        check(apply(20,false,&wing,nullptr)&&!flags[1]);
        check(apply(20,true,&wing,nullptr)&&flags[1]&&wing.wingLift==3&&wing.flapLift==1.5f);
        check(apply(21,true,&wing,nullptr)&&flags[0]&&flags[1]);
        check(apply(19,true,&wing,nullptr)&&flags[0]&&!flags[1]&&wing.wingLift==4&&wing.flapLift==2);
        PassiveVehicleFloater hull;
        armor.sendingMessage=false;
        check(apply(20,true,nullptr,&hull)&&!flags[1]&&hull.sinkingStep==0);
        armor.sendingMessage=true;
        check(apply(20,true,nullptr,&hull)&&flags[1]&&close(hull.sinkingStep,.03625f));
        hull.sinkingOffset=.5f;
        check(apply(19,true,nullptr,&hull)&&!flags[1]&&hull.sinkingOffset==.5f&&close(hull.sinkingStep,.03625f));
        root.flags|=1; // getBoundingRadius returns zero without consuming its cache.
        check(apply(20,true,&wing,nullptr)&&wing.wingLift==4&&wing.flapLift==2);
        part.world.columns[3].x=-2;
        check(apply(20,true,nullptr,&hull)&&close(hull.sinkingStep,.005f));
        part.world.columns[3].x=0;
        check(apply(20,true,&wing,nullptr)&&std::isnan(wing.wingLift));
        check(apply(20,true,nullptr,&hull)&&std::isnan(hull.sinkingStep));
    });
}
