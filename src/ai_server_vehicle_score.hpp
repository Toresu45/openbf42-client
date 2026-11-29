// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_server_spawned_bot.hpp"
#include "ai_infantry_change.hpp"
#include "ai_vehicle_urgency.hpp"

namespace bf {
class AiMainConstruction;
class AiStrategicAreaRegistry;
class AiServerPlacedSpawnWorld;
class ServerSoldierActors;
std::function<std::optional<AiMoveToObjectTarget>(uint32_t)> originalAiServerMovementTargets(
    AiServerSoldierWorld&,AiChangeObjects,AiServerVehicleResolver,int side);
AiChangeObjects originalAiServerStationInformation(AiServerSoldierWorld&,const ServerSoldierActors&,
    const AiServerPlacedSpawnWorld&,AiServerVehicleResolver);
// BFEnvironment::getEnemyObjects and its primary-grid occupation predicate.
std::vector<uint32_t> originalAiServerEnemyObjects(AiServerSoldierWorld&,int side,
    const std::array<float,3>& position,uint32_t currentTypes,float radius,const AiChangeObjects&);
// The caller supplies the observer's generation-aware Change views and the
// actual enemy arrays obtained by this evaluation before visiting candidates.
AiVehicleUrgencyServices originalAiServerVehicleUrgency(AiRegisteredBot&,AiServerSoldierWorld&,
    const AiServerVehicleResolver&,const AiServerPlacedSpawnWorld&,AiMainConstruction&,
    const AiStrategicAreaRegistry&,AiChangeObjects,const std::array<float,6>& strengths,
    const std::array<float,6>& types);
}
