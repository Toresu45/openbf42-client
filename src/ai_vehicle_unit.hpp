// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_soldier_unit_runtime.hpp"
#include "vehicle_graph.hpp"

namespace bf {
struct AiVehicleUnitServices {
    // Original IWeapon query on a registered weapon of this specific PCO.
    std::function<AiUnitWeapon*(size_t)> weapon;
    std::function<const std::vector<AiUnitWeapon*>&(uint32_t)> armamentWeapons;
    // Resolve the Physical plug-in actually installed at Information+0x24.
    // A secondary can receive this plug-in through its primary.
    std::function<float(const AiLiveInformation&)> physicalHealth;
};

class AiVehicleUnit {
    struct Impl;
    std::shared_ptr<Impl> impl_;
public:
    AiVehicleUnit(VehicleCollisionGraph&,size_t controlOwner,std::shared_ptr<AiUnitTemplateState>,AiVehicleUnitServices);
    AiLiveObjectPlugin livePlugin(AiLiveInformationWorld&,std::function<double()> aiTime);
    void updateObject();
    void preliminary(uint32_t handle);
    void setTime(uint32_t handle,double time);
    const AiUnitRuntime& runtime()const;
    AiUnitRuntime& armamentUnit();
    const AiInformationUnitState& information(uint32_t handle)const;
    const AiUnitProperty& objectProperty()const;
    const AiUnitProperty& property(uint32_t handle)const;
    bool hasInformation(const AiLiveInformation&)const;
    uint32_t templateAmmunition(uint32_t handle)const;
};
}
