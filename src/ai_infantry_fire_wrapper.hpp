// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_infantry_fire_internal.hpp"
#include "ai_known_information_world.hpp"
#include "ai_bot_object_map.hpp"
namespace bf {
class AiServerVehiclePositions;
struct AiInfantryFireWrapperServices {
    AiLiveInformationWorld* information=nullptr;
    AiKnownInformationWorld* known=nullptr;
    AiBotObjectMap* botMap=nullptr;
    AiBotRuntime* manager=nullptr;
    std::function<std::optional<const void*>(ObjectNode&)> objectAi;
    std::function<uint32_t()> currentEquipment;
    std::function<AiSoldierArmament&(const AiLiveInformation&)> armament;
    AiServerVehiclePositions* station=nullptr;
    std::function<bool()> deferVirtualShot;
    std::function<bool(const AiLiveInformation&,uint32_t,AiBotRuntimeEntry&,unsigned,const AiFireWeapon&)> virtualShot;
};
// EntryInfoWrapper0x63a904, Fire subtype0. The target is resolved before
// the child; actual current Armament/weapon is read afterward. Absent target
// ends the plan without executing its child. Full-target/nonvirtual branches
// clear actual FireArms fakefire. The Medium/Light path sets actual fake fire and checks the active
// weapon input and readiness. Virtual damage remains guarded; shooter's LOD alone never establishes target LOD.
bool originalAiInfantryFireWrapperEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&,
    const AiInfantryFireWrapperServices&);
}
