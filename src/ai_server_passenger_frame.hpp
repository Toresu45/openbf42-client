// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <functional>
#include <optional>
#include <cstdint>
namespace bf {
class AiServerPlacedSpawnWorld;
class PlayerManager;
class PlayerConstruction;
class VehicleCollisionGraph;
class VehicleDynamics;
struct VehiclePosition;
struct VehicleTurretInput;
void updateServerVehicleControlNode(VehicleDynamics&,size_t node,bool driver,const VehicleTurretInput&);
// Checks the controlled PCO's own subtree, independently of the root ship.
const char* missingServerStationUpdate(const AiServerPlacedSpawnWorld&,VehicleCollisionGraph&,const VehiclePosition&);
void validateServerUnarmedPassenger(const VehicleCollisionGraph&,const VehiclePosition&);
using AiServerSeatSwitch=std::function<void(PlayerConstruction&,const VehiclePosition&)>;
bool originalServerPassengerInputAndNormal(PlayerConstruction&,PlayerManager&,AiServerPlacedSpawnWorld&,float dt,double gameTime,
    const AiServerSeatSwitch& switchSeat={},const std::function<bool(PlayerConstruction&)>& useVehicle={},
    const std::function<bool()>& continueOnFoot={},std::optional<uint32_t> actionIndex={});
// Continue checkPlayerTriggers after on-foot Use selected a PCO on this same
// action. Its numbered controls and subtree receive the already-decoded input.
bool originalServerNewStationInputAndNormal(PlayerConstruction&,PlayerManager&,AiServerPlacedSpawnWorld&,float dt,
    double gameTime,const AiServerSeatSwitch&,std::optional<uint32_t> actionIndex={});
// Explicit player phases. Other occupied PCOs can require real physics and collision callbacks.
void originalServerPassengerPhysics(PlayerConstruction&,PlayerManager&,AiServerPlacedSpawnWorld&);
void originalServerPassengerCollisions(PlayerConstruction&,PlayerManager&,AiServerPlacedSpawnWorld&,
    const std::function<void(VehicleDynamics&)>& beginVehicle={});
}
