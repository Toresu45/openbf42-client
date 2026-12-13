// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_template_registry.hpp"
#include <functional>
namespace bf {
// Per-instance Unit plugin data; original ctor initializes both arrays to zero.
struct AiUnitRuntime {
    std::array<int,6> battleStrength{};
    std::array<int,2> strategicStrength{};
    float teamLock=0;
};
// An original IWeapon provider, retained by the caller across this update.
// getAmmo is the current weapon's original virtual+0x28 value; -1 is infinite.
// The template data must come from the admitted WeaponTemplate/init path.
struct AiUnitWeapon {
    bool supportsAiWeapon=true;
    unsigned activationInput=55,fireInput=8;
    std::function<int()> getAmmo;
    std::function<void()> update;
    std::array<int,6> battleStrength{};
    bool healing=false;
};
struct AiUnitObject {
    bool supportsObject=true,playerControlObject=false,soldier=false;
    bool kitObjectWithSimpleTemplate=false;
    std::optional<std::array<int,2>> kitStrategicStrength;
    // The exact PCO getWeapons vector, including disabled weapons. Do not sort
    // by item slot or flatten descendant weapon lists into this vector.
    std::vector<AiUnitWeapon*> weapons;
    // Query each live registered object's IWeapon as it is reached. The first
    // lookup runs after AITemplateUnit publishes the shared initialized flag.
    using WeaponVisitor=std::function<void(AiUnitWeapon*)>;
    std::function<void(const WeaponVisitor&)> visitRegisteredWeapons;
    void forEachWeapon(const WeaponVisitor& visit)const{
        if(visitRegisteredWeapons)visitRegisteredWeapons(visit);
        else for(auto* weapon:weapons)visit(weapon);
    }
};
// AITemplateUnit::initFromObject + traverseObjects. This method itself clears
// fields on every invocation; AIObjectUnit::init supplies the one-time flag gate.
void originalAiInitializeUnitTemplate(AiUnitProperty&,const AiUnitObject&);
// AIObjectUnit::init; later update invokes the same function. A missing soldier
// kit leaves prior per-instance strategic values untouched, as in the original.
void originalAiInitializeUnit(AiUnitRuntime&,AiUnitProperty&,const AiUnitObject&);
// getWeaponIdFromActivationId: 14..21 -> 0..7, 55 maps fire8 to0/other to1.
// Returns -1 for all other activation values.
int originalAiWeaponSlot(unsigned activationInput,unsigned fireInput);
using AiArmamentSlots=std::array<AiUnitWeapon*,8>;
// AIObjectArmament::traverseObject: update in original PCO order, then install
// by activation/fire slot; later duplicates replace earlier entries. Does not
// initialize projectile-derived WeaponTemplate data or traverse child PCOs.
AiArmamentSlots originalAiArmamentSlots(const AiUnitObject&);
// The final AIObjectArmament::init branch, after template initialization.
// Caller supplies the Unit plugin iff the AI object has information type ITUnit.
void originalAiArmamentBattleStrength(AiUnitRuntime*,const AiArmamentSlots&);
}
