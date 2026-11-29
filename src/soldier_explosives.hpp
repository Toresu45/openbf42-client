// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "vehicle_weapons.hpp"
namespace bf {
// FireArms::initProjectilePool0xe589c. The name is the original template's
// case-preserved getName(), not the canonical key used by the native catalog.
// These two literal comparisons are present in retail, not new content rules.
size_t originalProjectilePoolSize(const VehicleWeaponDefinition&,
    const VehicleProjectileDefinition&,const std::string& authoredName);
}
