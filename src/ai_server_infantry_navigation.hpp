// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_server_spawned_bot.hpp"
#include "ai_plane_control.hpp"
namespace bf {
class AiBotCapacitySettings;
struct Terrain;
class AiStrategicAreaRegistry;
struct AiServerInfantryNavigationWorld {
    const AiBotCapacitySettings& capacity;
    const AiStrategicAreaRegistry& areas;
    const AiPathfindingSetup& pathfinding;
    std::function<float()> sharedUniform;
};
AiPlaneMotionServices originalAiServerPlaneMotion(AiBotMainOwner&,AiServerSoldierWorld&,
    AiServerVehiclePositions&,const Terrain&,std::function<double()> timeIncrease={});
std::shared_ptr<AiDecisionBehavior> originalAiServerInfantryNavigationRow(
    const AiBehaviorDeclaration&,AiRegisteredBot&,AiServerSoldierWorld&,
    const AiServerVehicleResolver&,const std::optional<AiServerInfantryNavigationWorld>&,AiServerVehiclePositions* currentVehicle=nullptr,const Terrain* terrain=nullptr);
}
