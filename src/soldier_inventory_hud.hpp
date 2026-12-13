// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "soldier_inventory.hpp"
#include "vehicle_hud_state.hpp"
namespace bf {
inline VehicleWeaponHudSample soldierInventoryHudSample(const SoldierInventory* inventory,const VehicleWeaponCatalog& catalog){
    VehicleWeaponHudSample sample;sample.available=false;
    if(!inventory)return sample;
    const auto* item=inventory->selectedItem();if(!item)return sample;
    const auto selectedName=canonical(item->definition().name);
    bool special=false;
    for(const auto* wanted:{"medpack","exppack","landmineprojectile","repairpack","detonator"})
        if(selectedName==wanted&&catalog.weapons.count(wanted)){special=true;break;}
    // menu::Soldier::update0x4588c0..458930 retains selected-item metadata,
    // but obtains the detonator count from inventory slot4 when it exists.
    if(special&&selectedName=="detonator"){
        auto pack=inventory->items().find(4);
        if(pack!=inventory->items().end())item=pack->second.get();
    }
    const auto& gun=item->firearms();const auto& definition=gun.definition();
    sample.available=true;sample.templateName=selectedName;
    sample.currentAmmo=special?gun.totalAmmo():gun.ammo();
    sample.totalAmmo=gun.totalAmmo();sample.maximumAmmo=definition.magazineSize;
    sample.magazinesRemaining=special?0:int(gun.magazineCount())-1;
    sample.unlimited=sample.currentAmmo==-1;sample.heat=gun.heat();
    sample.reloadRemaining=gun.reloadRemaining();sample.fireRemaining=gun.fireRemaining();
    sample.reloadTime=definition.reloadTime;sample.firePeriod=1.f/definition.roundsPerSecond;
    sample.deviation=gun.deviation();return sample;
}
}
