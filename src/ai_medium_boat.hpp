// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_plan.hpp"
#include "scene.hpp"
namespace bf {
struct AiLiveInformation;
struct AiMoveToServices;
struct AiMediumBoatServices {
    std::function<void(const AiLiveInformation&)> releaseFromSpawner;
    std::function<float(float,float,V3&)> groundHeightAndNormal;
    std::function<float(const AiLiveInformation&)> physicalHeight;
    std::function<bool(int,std::array<float,2>)> validPosition;
};
bool originalAiMediumBoatMovePoint(AiPlanContext&,AiPlanFlow&,const AiMoveToServices&,unsigned& status,
    bool usesPathfinding,const std::function<bool()>& shouldBreak,
    const std::function<std::array<float,2>(bool&)>& updateAndReadPoint,
    const std::function<float()>& removalDistance,const std::function<bool()>& reachedEnd,bool groundVehicle=false);
bool originalAiMediumGroundVehiclePointEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
bool originalAiMediumBoatPointEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
}
