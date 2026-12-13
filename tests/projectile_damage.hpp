// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../src/projectile_damage.hpp"
static void projectileDamageTests(const std::function<void(const char*,const std::function<void()>&)>& test){
    using namespace bf;
    test("Projectile direct damage uses angle, material cell and launch-point notification",[]{
        DamageMaterials materials;materials.materials[213]={4,0,12};materials.materials[45]={0,3,0};materials.cells[{4,3}]=.5f;
        VehicleProjectileDefinition p;p.material=213;ArmorParameters parameters;parameters.hitpoints=100;parameters.angleMod=.2f;ArmorState armor(parameters);
        ProjectileImpactInputs hit;hit.projectileRootPosition={10,20,30};hit.relativePoint={1,2,3};hit.launchPosition={-100,500,60};hit.velocity={0,-400,0};hit.normal={0,2,0};hit.attackerMaterial=213;hit.targetMaterial=45;hit.objectHit=true;hit.targetArmor=&armor;
        auto plan=originalProjectileImpact(p,materials,hit);
        check(plan.collisionEffect&&plan.giveDirectDamage&&plan.directDamage==6&&plan.speed==400&&plan.absoluteCosine==1&&plan.effectSelectionAngle==1);
        check(simd::all(plan.point==V3{11,22,33})&&simd::all(plan.damageOrigin==hit.launchPosition)&&!plan.blast&&armor.hitpoints==100);
        hit.velocity={400,0,0};plan=originalProjectileImpact(p,materials,hit);check(plan.absoluteCosine==0&&plan.effectSelectionAngle==0&&std::fabs(plan.directDamage-1.2f)<.000001f);
    });
    test("Projectile damage cutoff is strict and effects survive zero damage",[]{
        DamageMaterials materials;materials.materials[1]={4,0,.01f};materials.materials[2]={0,3,0};materials.cells[{4,3}]=1;
        VehicleProjectileDefinition p;p.material=1;ArmorState armor;ProjectileImpactInputs hit;hit.velocity={0,-1,0};hit.attackerMaterial=1;hit.targetMaterial=2;hit.objectHit=true;hit.targetArmor=&armor;
        auto plan=originalProjectileImpact(p,materials,hit);check(plan.directDamage==.01f&&!plan.giveDirectDamage&&plan.collisionEffect);
        materials.materials[1].damage=std::nextafter(.01f,1.f);check(originalProjectileImpact(p,materials,hit).giveDirectDamage);
        materials.cells[{4,3}]=0;plan=originalProjectileImpact(p,materials,hit);check(plan.collisionEffect&&!plan.giveDirectDamage&&plan.directDamage==0);
    });
    test("Projectile terrain effect lookup forces angle one while controls retain raw cosine",[]{
        DamageMaterials materials;VehicleProjectileDefinition p;ProjectileImpactInputs hit;hit.velocity={400,0,0};hit.normal={0,3,0};hit.targetMaterial=1;
        auto water=originalProjectileImpact(p,materials,hit);check(water.collisionEffect&&water.effectSelectionAngle==1&&water.absoluteCosine==0&&water.speed==400&&!water.giveDirectDamage);
        hit.objectHit=true;auto object=originalProjectileImpact(p,materials,hit);check(object.collisionEffect&&object.effectSelectionAngle==0&&!object.giveDirectDamage);
    });
    test("Projectile explosive hit emits secondary-material blast and excludes the direct Armor",[]{
        DamageMaterials materials;materials.materials[242]={1,0,100};materials.materials[202].damage=120;materials.materials[45]={0,2,0};materials.cells[{1,2}]=0;
        VehicleProjectileDefinition p;p.material=242;p.secondaryMaterial=202;p.damageType=1;p.collisionEffect=true;p.radius=20.75f;p.force=150;p.yModifier=2;
        ArmorState armor;ProjectileImpactInputs hit;hit.projectileRootPosition={1,2,3};hit.relativePoint={4,5,6};hit.normal={0,2,0};hit.objectHit=true;hit.targetArmor=&armor;hit.attackerMaterial=242;hit.targetMaterial=45;
        auto plan=originalProjectileImpact(p,materials,hit);check(plan.blast&&plan.blastMaterial==202&&plan.blastExcludedArmor==&armor&&!plan.giveDirectDamage);
        check(plan.blast->radius==20&&plan.blast->damage==120&&plan.blast->force==150&&plan.blast->yModifier==2&&simd::all(plan.blast->position==V3{5,7.2f,9}));
        armor.damage(100);plan=originalProjectileImpact(p,materials,hit);check(plan.blast&&plan.blastExcludedArmor==&armor&&!plan.giveDirectDamage&&plan.collisionEffect);
        hit.objectHit=false;plan=originalProjectileImpact(p,materials,hit);check(plan.blast&&!plan.blastExcludedArmor);
        p.collisionEffect=false;check(!originalProjectileImpact(p,materials,hit).blast);p.collisionEffect=true;p.damageType=2;check(!originalProjectileImpact(p,materials,hit).blast);
    });
    test("Projectile same-root early return belongs only to live-Armor collision branch",[]{
        DamageMaterials materials;VehicleProjectileDefinition p;p.damageType=1;p.collisionEffect=true;
        ArmorState armor;ProjectileImpactInputs hit;hit.objectHit=true;hit.targetArmor=&armor;hit.sameRoot=true;
        auto live=originalProjectileImpact(p,materials,hit);check(!live.collisionEffect&&!live.giveDirectDamage&&!live.blast);
        armor.damage(100);auto dead=originalProjectileImpact(p,materials,hit);check(dead.collisionEffect&&dead.blast&&dead.blastExcludedArmor==&armor);
        hit.targetArmor=nullptr;auto none=originalProjectileImpact(p,materials,hit);check(none.collisionEffect&&none.blast&&!none.blastExcludedArmor);
    });
    test("Projectile impact preserves zero-vector angle and cached template damage material",[]{
        DamageMaterials materials;materials.materials[213]={4,0,12};materials.materials[225]={5,0,99};materials.materials[45]={0,3,0};materials.cells[{5,3}]=.25f;
        VehicleProjectileDefinition p;p.material=213;ArmorParameters a;a.angleMod=1;ArmorState armor(a);
        ProjectileImpactInputs hit;hit.velocity={0,0,0};hit.normal={0,0,0};hit.objectHit=true;hit.targetArmor=&armor;hit.attackerMaterial=225;hit.targetMaterial=45;
        auto plan=originalProjectileImpact(p,materials,hit);check(plan.absoluteCosine==0&&plan.speed==0&&plan.directDamage==3);
        materials.materials.erase(213);plan=originalProjectileImpact(p,materials,hit);check(plan.directDamage==24.75f);
    });
}
