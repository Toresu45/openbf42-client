// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_full_boat.hpp"
#include "ai_template_registry.hpp"
#include "vehicle_physics.hpp"

namespace bf {
bool originalAiFullTrackedCommand(const AiLiveInformation&,const AiObjectMobile&,const AiObjectPhysical&,
    const AiVehicleControl&,const AiPathfindingSetup&,const AiBoatObstacles&,std::array<float,2> direction,
    unsigned& status,AiBoatSpeedHistory&,AiPlayerInput&,bool emergency,
    const std::function<V3(float,float)>& normal,const std::function<V3()>& stoppedNormal);
// TankControl::controlTowardsDirection operates on the actual Physical box,
// world-space velocities, Control input bindings and the level's terrain.
void originalAiTrackedSteering(const M4&,V3 velocity,V3 angular,float minimumX,float maximumX,
    const AiControlProperty&,float maxSpeed,AiBoatActionDecision,bool emergency,
    const std::function<V3(float,float)>& terrainNormal,const std::function<V3()>& stoppedNormal,AiPlayerInput&);
}
