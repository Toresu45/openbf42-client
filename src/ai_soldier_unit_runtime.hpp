// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_live_information.hpp"
#include "ai_information_unit.hpp"
#include "ai_spawn_selection.hpp"
#include "ai_soldier_binding.hpp"
namespace bf {
class SoldierPlayerOwner;
class SoldierPreview;
class HandWeaponState;
class AiSoldierPhysical;
// The original AITemplateUnit cache is shared by all instances of a declaration.
// Its first actual PCO initializes ammunition; changing Kit does not rebuild it.
struct AiUnitTemplateState {
    std::shared_ptr<const AiTemplatePlugin> declaration;
    AiUnitProperty values;
    explicit AiUnitTemplateState(std::shared_ptr<const AiTemplatePlugin>);
};
struct AiSoldierUnitServices {
    // Actual IWeapon component query + initialized WeaponTemplate strengths.
    // nullopt means the queried actual item has no AI IWeapon component.
    // The complete WeaponTemplate/object factory is still a required producer;
    // omitting this callback must not turn an unknown inventory into an empty one.
    std::function<std::optional<std::array<int,6>>(const HandWeaponState&)> weaponBattleStrength;
    // IPIArmament::getWeapons in its original order, including null slots.
    // Required only after the Information actually publishes Armament type4.
    std::function<const std::vector<AiUnitWeapon*>&(uint32_t)> armamentWeapons;
};
// Actual soldier generation, held Kit and weapon-ammo binding for object Unit3
// and IPIUnit3. Physical0 must already exist at the Information factory call.
// Actor, association providers, Kit registry and Physical outlive records.
// Other object plugins/grid/Armament remain explicit admission requirements.
class AiSoldierUnit {
    struct Impl;
    std::shared_ptr<Impl> impl;
public:
    AiSoldierUnit(AiSoldierBinding,std::shared_ptr<AiUnitTemplateState>,const AiKitRegistry&,AiSoldierUnitServices);
    AiSoldierUnit(SoldierPlayerOwner&,std::shared_ptr<AiUnitTemplateState>,const AiKitRegistry&,AiSoldierUnitServices);
    AiLiveObjectPlugin livePlugin(AiLiveInformationWorld&,AiSoldierPhysical&,std::function<double()> aiTime);
    // AIObjectUnit::update invokes init again; missing/dropped Kit preserves the
    // previous instance strategy. A replacement life never lends its new Kit.
    void updateObject();
    // InformationReal::setTime preliminary branch: cached ammo + live health,
    // writing only factor. No ammo refresh, timer read or strength-array update.
    void preliminary(uint32_t handle);
    void setTime(uint32_t handle,double aiTime);
    bool initialized()const;
    const AiUnitRuntime& runtime()const;
    // The actual AIObjectArmament consumer writes this same Unit instance.
    AiUnitRuntime& armamentUnit();
    const AiInformationUnitState& information(uint32_t handle)const;
    const AiUnitProperty& property(uint32_t handle)const;
    bool hasInformation(uint32_t handle)const;
    bool hasInformation(const AiLiveInformation&)const;
    uint32_t templateAmmunition(uint32_t handle)const;
    size_t informationCount()const;
};
}
