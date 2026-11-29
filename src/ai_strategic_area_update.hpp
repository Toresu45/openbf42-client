// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_strategic_runtime.hpp"

namespace bf {
class AiStrategicSide;
struct AiStrategicAreaUpdateSources {
    std::function<const std::vector<AiStrategicAreaRuntime*>*()> strategicAreas;
    std::function<AiStrategicAreaServices()> observation;
    // Reached by the changed-ownership tail only. The published Main and its
    // current SAI must be resolved at each area's release call.
    std::function<int()> vehicleGroupCount;
    std::function<AiStrategicSide*(int)> publishedSide;
};
void originalAiFreeAvailableStrategicBots(AiStrategicSide&,std::set<int>& available);
int originalAiReleaseAssignedResources(const AiStrategicAreaRuntime&,int side,const AiStrategicAreaUpdateSources&);
}
