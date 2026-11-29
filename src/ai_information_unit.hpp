// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_unit_runtime.hpp"
namespace bf {
struct AiInformationUnitState {
    float factor=0,ammoFraction=0,lastAmmoTime=0;
    std::array<float,6> battle{};
    std::array<float,2> strategic{};
};
struct AiInformationUnitProviders {
    // The original IPIArmament may be absent. When present, this is its ordered
    // weapon vector, not a flattened set of weapons in the whole vehicle.
    bool hasArmament=false;
    std::function<const std::vector<AiUnitWeapon*>&()> weapons;
    std::function<uint32_t()> templateAmmunition;
    std::function<float()> physicalHealth; // original IPIPhysical virtual+14
    std::function<const AiUnitRuntime&()> unit;
};
float originalAiInformationUnitFactor(float cachedAmmo,float health);
float originalAiInformationAmmo(AiInformationUnitState&,float time,const AiInformationUnitProviders&);
void originalAiUpdateInformationUnit(AiInformationUnitState&,float time,const AiInformationUnitProviders&);
void originalAiInitializeInformationUnit(AiInformationUnitState&,const std::function<float()>& currentTime,
    const AiInformationUnitProviders&);
// Original float virtuals receive IAITimer's double in f1; comparisons occur
// before stfs narrowing. Existing float entry points retain their caller ABI.
float originalAiInformationAmmoAt(AiInformationUnitState&,double,const AiInformationUnitProviders&);
void originalAiUpdateInformationUnitAt(AiInformationUnitState&,double,const AiInformationUnitProviders&);
void originalAiInitializeInformationUnitAt(AiInformationUnitState&,const std::function<double()>&,
    const AiInformationUnitProviders&);

}
