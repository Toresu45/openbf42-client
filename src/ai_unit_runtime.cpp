// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_unit_runtime.hpp"
#include "binary.hpp"
#include <algorithm>
#include <limits>
namespace bf {
namespace {
int ammunition(const AiUnitWeapon& w){demand(bool(w.getAmmo),"AI Unit weapon is missing original ammo provider");return w.getAmmo();}
}
void originalAiInitializeUnitTemplate(AiUnitProperty& unit,const AiUnitObject& object){
    unit.ammunition=0;unit.battleStrength.fill(0);
    if(!object.supportsObject||!object.playerControlObject||unit.initialized)return;
    unit.initialized=true;
    object.forEachWeapon([&](const AiUnitWeapon* weapon){
        if(!weapon||!weapon->supportsAiWeapon)return;
        const int ammo=ammunition(*weapon);if(ammo==0)return;
        if(ammo>0){
            // PPC add wraps; use unsigned addition and an explicit signed decode.
            const uint32_t total=uint32_t(unit.ammunition)+uint32_t(ammo);
            unit.ammunition=total<=uint32_t(std::numeric_limits<int>::max())?int(total):int(int64_t(total)-0x100000000LL);
        }
        for(size_t i=0;i<unit.battleStrength.size();++i)unit.battleStrength[i]=std::max(unit.battleStrength[i],weapon->battleStrength[i]);
    });
}
void originalAiInitializeUnit(AiUnitRuntime& runtime,AiUnitProperty& unit,const AiUnitObject& object){
    if(!unit.initialized)originalAiInitializeUnitTemplate(unit,object);
    if(!object.soldier)runtime.strategicStrength=unit.strategicStrength;
    else if(object.kitObjectWithSimpleTemplate)runtime.strategicStrength=object.kitStrategicStrength.value_or(unit.strategicStrength);
}
int originalAiWeaponSlot(unsigned activation,unsigned fire){
    if(activation>=14&&activation<=21)return int(activation-14);
    if(activation==55)return fire==8?0:1;
    return -1;
}
AiArmamentSlots originalAiArmamentSlots(const AiUnitObject& object){
    demand(object.supportsObject&&object.playerControlObject,"AI Armament requires the original PCO interface");
    AiArmamentSlots slots{};
    object.forEachWeapon([&](AiUnitWeapon* weapon){
        if(!weapon||!weapon->supportsAiWeapon)return;
        demand(bool(weapon->update),"AI Armament weapon is missing original update provider");
        weapon->update();
        const int slot=originalAiWeaponSlot(weapon->activationInput,weapon->fireInput);
        demand(slot>=0,"Native guard: original AI Armament would index outside weapon slots");
        slots[size_t(slot)]=weapon;
    });
    return slots;
}
void originalAiArmamentBattleStrength(AiUnitRuntime* unit,const AiArmamentSlots& slots){
    if(!unit)return;
    unit->battleStrength.fill(0);
    for(const auto* weapon:slots){
        if(!weapon||ammunition(*weapon)==0||weapon->healing)continue;
        for(size_t i=0;i<unit->battleStrength.size();++i)unit->battleStrength[i]=std::max(unit->battleStrength[i],weapon->battleStrength[i]);
    }
}
}
