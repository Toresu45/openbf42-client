// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "console_arguments.hpp"
#include "vehicle_damage.hpp"
#include "ai_startup.hpp"
namespace bf {
struct ObjectTemplateDeclaration;
struct ArmorEffectDeclaration141 {
    int threshold;
    std::string name;
    simd::float3 offset;
};
struct ArmorEffectBinding141 {
    std::weak_ptr<const ObjectTemplateDeclaration> effect;
    simd::float3 offset;
};
// A present key with an empty list is the original "none" stage.
using ArmorEffectTable141=std::map<int,std::vector<ArmorEffectBinding141>>;
// SimpleObjectTemplate owns the authored Armor values independently of the
// hasArmor gate. Keep unsigned template HP until the component's float setter.
struct ObjectArmorTemplate141 {
    ArmorParameters parameters;
    uint32_t hitpoints=10,maxHitpoints=10;
    std::vector<ArmorEffectDeclaration141> effectDeclarations;
    mutable ArmorEffectTable141 resolvedEffects;
    mutable bool effectsBuilt=false;
};
AiStartupCommandResult applyOriginalArmorTemplate141(ObjectTemplateDeclaration*,const AiStartupCommand&,std::map<std::string,OriginalConsoleBoolArgument>&);
}
