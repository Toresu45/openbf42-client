// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_path_planner.hpp"
#include "ai_live_information.hpp"
namespace bf {
struct AiPathInitializationProviders {
    // Resolve the actual current Information generation each time. Null is
    // an ordinary cache-validation failure, never an invented actor position.
    std::function<const AiLiveInformation*()> information;
    // nullopt means this Information has no Mobile. A present value is the
    // actual Mobile template vehicleNumber, not the soldier's requested kit.
    std::function<std::optional<int>()> searchType;
    std::function<bool(V3&)> mobileValidPosition;
    // 0x701578 held-subvehicle admission: side is read before the spawner's
    // own-side Information is obtained; UINT32_MAX/nullopt means no obstacle.
    std::function<bool()> objectSpawnerHolding;
    std::function<int()> side;
    std::function<std::optional<uint32_t>(int)> spawnerInformation;
    std::function<void(uint32_t)> addPotentialObstacle;
    std::function<size_t()> retainedObstacleCount;
    // Required only for authored Information types&0x400000 (ITSoldier) with retained obstacles. Receives the
    // original vector already containing Information.position(). This is the
    // remaining specialized 0x70087c..0x7013ec consumer, not a default no-op.
    std::function<bool(std::vector<V3>&)> resolveAvoidance;
};
// Original 0x7014f4/1578/1720/1c14. All positions use AIMain's recovered
// unit MapPos scale. No goal selection, physics or successful AI stubs.
class AiPathInitialization {
    AiPathProgress& progress_;AiPathfindingSetup& setup_;AiAStarPool& pool_;
    AiPathPlanner& planner_;uint32_t& firstSmoothingCounter_;
    AiPathInitializationProviders providers_;
    std::vector<V3> starts_;
    int searchType()const;
    bool valid(int,AiMapPosition)const;
    bool encode(int,AiMapPosition,AiMapPosition&)const;
public:
    AiPathInitialization(AiPathProgress&,AiPathfindingSetup&,AiAStarPool&,
        AiPathPlanner&,uint32_t& firstSmoothingCounter,AiPathInitializationProviders);
    bool validateCachedPath(AiBotPath&,AiMapPosition encodedGoal);
    // Explicit original internal overload; the start vector must come from
    // the real start resolver. Invalid final start may be replaced in-place
    // by Mobile's retained valid position before cache/goal state mutation.
    bool initializeResolved(AiBotPath&,std::vector<V3>& starts,V3 goal,int cache,float tolerance);
    // Public overload admits caches0/1/2/3, with3 mapped to2. It includes the
    // held-spawner obstacle producer and ordinary start resolver branch.
    bool initialize(V3 goal,int cache,float tolerance);
    const std::vector<V3>& resolvedStarts()const{return starts_;}
};
}
