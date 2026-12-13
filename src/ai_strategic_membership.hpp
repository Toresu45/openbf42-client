// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_strategic_roster.hpp"
#include <set>
namespace bf {
class AiStrategicSide;
class AiStrategicAreaRegistry;
// The masks must come from the admitted strategic-object declarations. This
// carrier deliberately does not substitute permissive loader defaults.
struct AiStrategicMembershipObject {
    int objectId,objectType;
    uint32_t allowedVehicleGroups,expelledEquipment,landingZoneUsers;
    std::function<float(AiSpawnWorldPosition,int)> gravity;
    std::array<std::set<int>,2> presentUnits;
    std::array<std::set<int>,2>* livePresentUnits=nullptr;
};
AiStrategicMembershipObject* originalAiClosestEligibleStrategicObject(
    const std::vector<AiStrategicMembershipObject*>&,AiSpawnWorldPosition,
    int equipmentType,int mobileVehicleNumber,int side,
    const std::function<int(int)>& vehicleGroup);
struct AiStrategicAliveInformation {
    bool unitType=false,hasMobile=false;
    std::function<AiSpawnWorldPosition()> position;
    // IPIUnit -> AIObjectUnit -> AITemplateUnit.equipmentType; the optional
    // IPI Mobile path supplies AITemplateMobile.vehicleNumber, not that type.
    std::function<int()> equipmentType,mobileVehicleNumber;
};
// SAI::handleChangingBot performs any release before looking up the new equipment.
void originalAiChangeStrategicEquipment(AiStrategicSide&,int slot,const AiStrategicAreaRegistry&,
    const std::function<const AiStrategicAliveInformation*(AiStrategicBot&)>&,
    const std::function<int(int)>& vehicleGroup);
struct AiStrategicAliveProviders {
    std::function<const AiStrategicAliveInformation*(AiStrategicBot&)> information;
    std::function<int(int)> vehicleGroup;
    const std::vector<AiStrategicMembershipObject*>& objects;
    std::set<int>& activeUnits; // SAI+48; area assignment owns later removals.
};
// SAI::setBotIsAlive + BotInfo::respawn. Does not create a BFPlayer/soldier or
// override its state. The original caller already completed its server spawn.
void originalAiSetStrategicBotAlive(AiStrategicRoster&,int index,int side,
    const AiStrategicAliveProviders&);
}
