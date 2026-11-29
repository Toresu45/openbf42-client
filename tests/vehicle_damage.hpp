// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/vehicle_damage.hpp"
#include <fstream>
#include <unistd.h>
static void vehicleDamageTests(const std::function<void(const char*,const std::function<void()>&)>& test) {
    using namespace bf;
    test("Collision responsibility uses root driver, two-second exit window and projected speeds",[]{
        check(collisionDriverAfterExit(5,8,30,42)==5);
        check(collisionDriverAfterExit(-1,8,30,31.999)==8&&collisionDriverAfterExit(-1,8,30,32)==-1);
        check(collisionDriverResponsible(V3{0,0,10},V3{50,0,-8},V3{0,0,7}));
        check(!collisionDriverResponsible(V3{0,0,10},V3{50,0,1},V3{0,0,7}));
        check(collisionDriverResponsible(V3{0,0,10},V3{1,5,-7},V3{0,0,7}));
        check(collisionDriverResponsible(V3{0,0,0},V3{0,0,0},V3{0,0,7}));
    });
    test("Armor contact cooldown retains the exact-zero boundary",[]{
        ArmorCollisionHistory h;h.add(12);h.update(.5f);check(h.contains(12));h.update(.5f);check(h.contains(12));h.update(.01f);check(!h.contains(12));
    });
    test("Armor contact cooldown preserves independently timed peers",[]{
        ArmorCollisionHistory h;h.add(12);h.update(.25f);h.add(20);h.update(.8f);check(!h.contains(12)&&h.contains(20));h.update(.21f);check(!h.contains(20));
    });
    test("Armor contact ring overwrites oldest entry at fifteen live peers",[]{
        ArmorCollisionHistory h;for(uint64_t i=1;i<=16;++i)h.add(i);check(h.size()==15&&!h.contains(1)&&h.contains(2)&&h.contains(16));h.update(1.01f);check(h.size()==0);
    });
    test("Damage material lookup uses attack and defense groups then material zero",[]{
        DamageMaterials m;m.materials[0]={3,4,30};m.materials[45]={7,8,2};m.cells[{3,8}]=.01f;m.cells[{7,4}]=.5f;
        check(m.damageMod(999,45)==.01f&&m.damageMod(45,999)==.5f&&m.damageFor(999)==30);
        check(m.damageMod(45,45)==0);DamageMaterials empty;check(empty.damageMod(1,2)==0&&empty.damageFor(7)==0);
    });
    test("Damage console accepts original numeric prefixes without swallowing subsequent commands",[]{
        std::string script="MaterialManager.material 4\nMaterialManager.materialAttGroup 6\nMaterialManager.materialDefGroup 8\nMaterialManager.materialDamage 2\nMaterialManager.attGroup 6\nMaterialManager.defGroup 8\nMaterialManager.damageMod 0.1.0\nMaterialManager.defGroup 9)\nMaterialManager.damageMod .25\n";
        std::string name="damage.con";Bytes b(156,0);
        auto word=[&](uint32_t n){for(unsigned i=0;i<4;++i)b.push_back(uint8_t(n>>(i*8)));};
        b.insert(b.end(),script.begin(),script.end());uint32_t directory=uint32_t(b.size());
        for(unsigned i=0;i<4;++i)b[i]=uint8_t(directory>>(i*8));word(1);word(uint32_t(name.size()));b.insert(b.end(),name.begin(),name.end());
        word(uint32_t(script.size()));word(uint32_t(script.size()));word(156);word(0);word(0);word(0);
        char path[]="/tmp/bf1942-damage-XXXXXX";int fd=mkstemp(path);check(fd>=0);close(fd);
        struct Cleanup {const char* path;~Cleanup(){std::filesystem::remove(path);}} cleanup{path};
        {std::ofstream file(path,std::ios::binary);file.write(reinterpret_cast<const char*>(b.data()),b.size());check(bool(file));}
        Vfs v;v.mount(path);auto m=DamageMaterials::load(v,name);
        check(m.scriptCount==1&&m.issues.empty()&&m.damageFor(4)==2&&m.damageMod(4,4)==.1f&&m.cells.at({6,9})==.25f);
    });
    test("Vehicle collision damage uses squared speed and attacker armor modifier",[]{
        DamageMaterials m;m.materials[1]={3,4,2};m.materials[2]={7,8,50};m.cells[{3,8}]=.5f;
        ArmorParameters defender;defender.speedMod=1;ArmorParameters attacker;attacker.damageMod=.25f;
        check(vehicleCollisionDamage(m,defender,nullptr,V3{0,0,10},V3{0,0,2},1,2)==100);
        check(vehicleCollisionDamage(m,defender,&attacker,V3{0,0,10},V3{0,0,2},1,2)==25);
        check(vehicleCollisionDamage(m,defender,nullptr,V3{0,0,20},V3{0,0,-1},1,2)==400);
    });
    test("Vehicle collision damage preserves tangential angle suppression and override",[]{
        DamageMaterials m;m.materials[1]={3,4,2};m.cells[{3,4}]=.5f;ArmorParameters p;p.speedMod=1;
        check(vehicleCollisionDamage(m,p,nullptr,V3{0,0,10},V3{1,0,0},1,1)==0);p.angleMod=.5f;
        check(vehicleCollisionDamage(m,p,nullptr,V3{0,0,10},V3{1,0,0},1,1)==50);
        check(vehicleCollisionDamage(m,p,nullptr,V3{0,0,0},V3{1,0,0},1,1)==0);
    });
    test("Vehicle collision damage has a strict greater-than-one application gate",[]{
        DamageMaterials m;m.materials[1]={3,4,1};m.cells[{3,4}]=1;ArmorParameters p;p.speedMod=1;
        check(vehicleCollisionDamage(m,p,nullptr,V3{0,0,1},V3{0,0,1},1,1)==0);
        check(vehicleCollisionDamage(m,p,nullptr,V3{0,0,2},V3{0,0,1},1,1)==4);
    });
    test("Vehicle terrain damage distinguishes cubic ground angles and squared water angles",[]{
        DamageMaterials m;m.materials[0]={3,4,1};m.materials[1]={3,4,1};m.cells[{3,4}]=1;ArmorParameters p;p.speedMod=1;p.damageFromWater=true;
        check(vehicleTerrainCollisionDamage(m,p,V3{0,0,1},V3{0,0,1},0,0)==0);
        check(vehicleTerrainCollisionDamage(m,p,V3{0,0,1},V3{0,0,1},1,0)==1);
        float ground=vehicleTerrainCollisionDamage(m,p,V3{3,4,0},V3{0,1,0},0,0);
        float water=vehicleTerrainCollisionDamage(m,p,V3{3,4,0},V3{0,1,0},1,0);
        check(std::fabs(ground-12.8f)<.00001f&&std::fabs(water-16)<.00001f);
        p.damageFromWater=false;check(vehicleTerrainCollisionDamage(m,p,V3{0,0,10},V3{0,0,1},1,0)==0);
    });
    test("Armor template projection retains authored health and original defaults",[]{
        VehicleNode n;n.properties={{"hasarmor","1"},{"hitpoints","50"},{"maxhitpoints","50"},{"speedmod","1"},{"criticaldamage","6"},{"hplostwhilecriticaldamage","2"}};
        auto p=ArmorParameters::fromNode(n);check(p.enabled&&p.hitpoints==50&&p.criticalDamage==6&&p.speedMod==1&&p.angleMod==0&&p.damageMod==1);
        check(p.timeToLiveAfterDeath==10&&p.timeToStartFadeAfterDeath==8&&p.fadeAtTimeToLiveAfterDeath);
        check(!ArmorParameters::fromNode(VehicleNode{}).enabled);
    });
    test("Armor health clamps at original epsilon and emits destruction once",[]{
        ArmorParameters p;p.hitpoints=50;p.maxHitpoints=50;p.criticalDamage=6;ArmorState a(p);
        check(!a.damage(44)&&a.hitpoints==6&&a.critical&&!a.destroyed);check(a.damage(6)&&a.hitpoints==0&&a.destroyed&&a.destructionCount==1);
        check(!a.damage(500)&&a.destructionCount==1);a.setHitpoints(50);check(a.hitpoints==0);
        ArmorState b(p);b.setHitpoints(.001f);check(b.destroyed&&b.hitpoints==0);
    });
    test("Armor critical deterioration uses accumulated one-second intervals",[]{
        ArmorParameters p;p.hitpoints=50;p.maxHitpoints=50;p.criticalDamage=6;p.hpLostWhileCriticalDamage=2;ArmorState a(p);a.damage(45);
        a.update(.5f);check(a.hitpoints==5);a.update(.75f);check(a.hitpoints==2.5f);a.update(.75f);check(a.hitpoints==2.5f);a.update(.25f);check(a.hitpoints==.5f);
        a.update(1);check(a.destroyed&&a.destructionCount==1);
    });
    test("Armor healing clamps at maximum and notifies before storing recovered health",[]{
        ArmorParameters p;p.hitpoints=50;p.maxHitpoints=50;p.criticalDamage=6;
        ArmorState a(p);a.damage(45);
        unsigned messages=0,damageCalls=0;
        a.afterDamage=[&](float){++damageCalls;};
        a.message=[&](unsigned id){check(id==19&&a.hitpoints==5&&a.critical&&a.sendingMessage);++messages;};
        a.heal(100);
        check(a.hitpoints==50&&a.maxHitpoints==50&&!a.critical&&!a.destroyed);
        check(messages==1&&damageCalls==0&&!a.sendingMessage);
        a.heal(10);check(a.hitpoints==50&&messages==1);
    });
    test("Armor healing follows repairability and has no damage-enabled gate",[]{
        ArmorParameters p;p.hitpoints=50;p.maxHitpoints=50;p.criticalDamage=6;
        ArmorState dead(p);dead.damage(50);dead.heal(50);check(dead.destroyed&&dead.hitpoints==0);
        p.canBeRepairedAndDestroyed=true;
        ArmorState repairable(p);repairable.damage(50);repairable.heal(10);
        check(!repairable.destroyed&&!repairable.critical&&repairable.hitpoints==10);
        p.enabled=false;ArmorState disabled(p);disabled.setHitpoints(20);disabled.heal(5);
        check(disabled.hitpoints==25);
    });
    test("Armor critical threshold is inclusive and water delay is strict",[]{
        ArmorParameters p;p.hitpoints=6;p.maxHitpoints=50;p.criticalDamage=6;p.hpLostWhileCriticalDamage=2;
        ArmorState a(p);a.update(1);check(a.hitpoints==4);
        p.hitpoints=50;p.damageFromWater=true;p.waterDamageDelay=1;p.hpLostWhileDamageFromWater=5;ArmorState b(p);b.update(.1f);
        b.update(1,{false,true,false});check(b.hitpoints==50);b.update(.01f,{false,true,false});check(b.hitpoints==45);
    });
    test("Armor collision death starts timer immediately and fade uses byte truncation",[]{
        ArmorParameters p;p.hitpoints=50;p.maxHitpoints=50;ArmorState a(p);a.damage(50,true);a.update(8);check(a.deathRemaining==2&&a.opacity==255);
        a.update(1);check(a.deathRemaining==1&&a.opacity==127&&!a.removed);a.update(1);check(!a.removed);a.update(.01f);check(a.removed);
    });
    test("Armor non-contact destruction delays its first death countdown update",[]{
        ArmorState a;a.damage(10);a.update(1);check(a.deathRemaining==10);a.update(1);check(a.deathRemaining==9);
    });
    test("Armor synchronous status messages preserve original flag and hitpoint store order",[]{
        ArmorParameters p;p.hitpoints=50;p.maxHitpoints=50;p.criticalDamage=6;p.canBeRepairedAndDestroyed=true;ArmorState a(p);
        struct Event {unsigned message;float hp;bool destroyed,critical,sending;};std::vector<Event> events;
        a.message=[&](unsigned n){events.push_back({n,a.hitpoints,a.destroyed,a.critical,a.sendingMessage});};
        a.damage(44);a.damage(1);a.setHitpoints(50);a.damage(50);a.setHitpoints(5);
        check(events.size()==4);
        check(events[0].message==20&&events[0].hp==50&&!events[0].destroyed&&!events[0].critical&&events[0].sending);
        check(events[1].message==19&&events[1].hp==5&&!events[1].destroyed&&events[1].critical&&events[1].sending);
        check(events[2].message==21&&events[2].hp==50&&events[2].destroyed&&events[2].critical&&events[2].sending);
        check(events[3].message==20&&events[3].hp==0&&events[3].destroyed&&events[3].critical&&events[3].sending);
        check(!a.sendingMessage&&!a.destroyed&&a.critical&&a.hitpoints==5);
    });
    test("Armor periodic water damage sends critical and destroyed synchronously in one update",[]{
        ArmorParameters p;p.hitpoints=10;p.criticalDamage=6;p.damageFromWater=true;p.damageFromDeepWater=true;
        p.hpLostWhileDamageFromWater=5;p.hpLostWhileDamageFromDeepWater=5;ArmorState a(p);
        std::vector<unsigned> events;unsigned preparations=0;
        a.beforePeriodicDamage=[&]{++preparations;a.lastHitPlace=V3{-4,-5,-6};};
        a.message=[&](unsigned n){check(a.lastHitPlace.x==-4&&a.sendingMessage);events.push_back(n);};
        a.update(.1f,{false,true,true});check(events==std::vector<unsigned>({20,21})&&preparations==2&&a.destroyed);
        a.update(.1f,{false,true,true});check(events.size()==2&&preparations==2);
    });
    test("Armor blast follows completed child messages while preserving original status scope",[]{
        ArmorParameters p;p.hitpoints=50;p.maxHitpoints=50;ArmorState a(p);std::vector<unsigned> sequence;
        a.message=[&](unsigned n){check(n==21&&a.destroyed&&a.critical&&a.sendingMessage&&a.hitpoints==50);sequence.push_back(21);sequence.push_back(22);};
        a.explosion=[&]{check(a.destroyed&&a.critical&&a.sendingMessage&&a.hitpoints==50);sequence.push_back(23);};
        a.damage(50,true);check(sequence==std::vector<unsigned>({21,22,23})&&!a.sendingMessage&&a.hitpoints==0);
        a.damage(50,true);check(sequence.size()==3);
        for(float damage:{0.f,.001f,.0011f}) {
            p.explosionDamage=damage;ArmorState b(p);unsigned calls=0;b.explosion=[&]{++calls;};b.damage(50);
            check(calls==(damage>.001f?1u:0u));
        }
    });
    test("Armor upside-down damage requires contact or sleep and nearby terrain",[]{
        auto p=matrix_identity_float4x4;p.columns[1].y=-1;p.columns[3].y=2;
        check(!armorUpsideDown(p,1,0,V3{0,1,0},0,true,false));
        check(!armorUpsideDown(p,1,.1f,V3{0,1,0},0,false,false));
        check(armorUpsideDown(p,1,.1f,V3{0,1,0},0,true,false));
        check(armorUpsideDown(p,1,.1f,V3{0,1,0},0,false,true));
    });
    test("Armor upside-down damage switches from terrain normal to world up at strict height boundary",[]{
        auto p=matrix_identity_float4x4;p.columns[3].y=0;
        check(armorUpsideDown(p,1,0,V3{1,0,0},.099f,true,false));
        check(!armorUpsideDown(p,1,0,V3{1,0,0},.1f,true,false));
        p.columns[1].y=.3f;check(!armorUpsideDown(p,1,0,V3{0,1,0},.1f,true,false));
        p.columns[1].y=.299f;check(armorUpsideDown(p,1,0,V3{0,1,0},.1f,true,false));
    });
}
