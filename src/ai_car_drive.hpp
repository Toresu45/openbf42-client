// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_tracked_drive.hpp"
namespace bf {
// CarControl::controlTowardsDirection, PPC 0x62d024. Bindings and bumpiness
// response come from the occupied station's original ControlInfo.
void originalAiCarSteering(const M4&,V3 velocity,V3 angular,float minimumX,float maximumX,
    const AiControlProperty&,float maxSpeed,AiBoatActionDecision,
    const std::function<V3(float,float)>& terrainNormal,const std::function<V3()>& stoppedNormal,AiPlayerInput&);
bool originalAiFullCarCommand(const AiLiveInformation&,const AiObjectMobile&,const AiObjectPhysical&,
    const AiVehicleControl&,const AiPathfindingSetup&,const AiBoatObstacles&,std::array<float,2> direction,
    unsigned& status,AiPlayerInput&,const std::function<V3(float,float)>& terrainNormal,
    const std::function<V3()>& stoppedNormal);
}
