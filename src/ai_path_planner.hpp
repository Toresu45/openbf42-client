// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_path_progress.hpp"
#include "ai_pathfinding_setup.hpp"
namespace bf {
struct AiPathPlannerProviders {
    // Actual Mobile template vehicleNumber. The original re-reads it at each
    // indicated virtual call; don't capture a stale controlled-object type.
    std::function<size_t()> searchType;
    std::function<double()> clock;
    std::function<float()> uniform; // same ref2::Rand stream used by AStar
    // Required original updatePotentialObstacles consumer. No default no-op:
    // obstacle identity/retention/expiry production remains separate recovery.
    std::function<void()> updatePotentialObstacles;
    AiLocalTerrain terrain;
};
struct AiPathPlanningResult {
    bool accepted=false,pending=false,busy=false;
};
// BotMain0x6ffdb0/0x6ffef8/0x700148: original shared-resource phase owner.
// Requires a Path initialized by the original caller; this is not the full
// goal/start resolver, cache validation, smoothing, or autonomous activation.
class AiPathPlanner {
    AiPathProgress& progress_;AiPathfindingSetup& setup_;AiAStarPool& pool_;
    AiPathPlannerProviders providers_;
    std::vector<AiLocalRestriction> ownedRestrictions_;
    bool ownedObstaclesChanged_=false;
    AiPathPlanningResult strategic();
    AiPathPlanningResult local();
    size_t searchType()const;
public:
    // BotMain+1b0 restriction vector, +1a8 new-point flag, +1d4 obstacle flag.
    // The actual obstacle producer updates these shared state inputs.
    std::vector<AiLocalRestriction>& restrictions;
    bool newIntermediatePoint=false;
    bool& obstaclesChanged;
    AiPathPlanner(AiPathProgress&,AiPathfindingSetup&,AiAStarPool&,AiPathPlannerProviders,std::vector<AiLocalRestriction>* borrowedRestrictions=nullptr,bool* borrowedObstacleFlag=nullptr);
    AiPathPlanningResult update(double budget);
};
}
