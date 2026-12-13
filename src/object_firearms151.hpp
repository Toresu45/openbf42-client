// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "hand_weapon.hpp"
#include "hud_profile.hpp"
#include "object_template_registry.hpp"
namespace bf {
struct ObjectFireArmsTemplate151 {
    VehicleWeaponDefinition fire;
    HandWeaponDefinition hand;
    SoldierAmmoHudDefinition ammoHud;
    int itemType=-1,crosshairType=0;
    int inputFire=8,fireCameraShakeStateId=-1;
    bool autoFire=false;
    std::string crosshairIcon="hk.tga",visibleBarrel;
};
bool applyOriginalFireArmsProperty151(ObjectTemplateDeclaration&,const std::string&,const AiStartupCommand&,
    std::map<std::string,std::string>&,std::map<std::string,OriginalConsoleBoolArgument>&,
    const std::function<std::shared_ptr<const AnimationStates>()>&);
}
