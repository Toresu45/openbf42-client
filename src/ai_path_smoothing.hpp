// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_path_planner.hpp"
#include "ai_path_geometry.hpp"
namespace bf {
// BotMain owns the two words behind +208. Fresh path initialization clears
// word0 only; resetPathfinding clears both. These are not elapsed seconds.
struct AiPathSmoothingState {
    std::array<uint32_t,2> failureCounters{};
    std::array<int32_t,2> lastPosition{-1000000,-1000000}; // +1bc/+1c0
    uint32_t bypassState=0; // raw +10, tested against zero
};
struct AiPathSmoothingProviders {
    std::function<size_t()> searchType; // current equipment Mobile template
    AiPathPhysicalProviders physical; // live Information and Physical getters
    std::function<V3()> rotationalSpeed; // current equipment IPIMobile
    std::function<float()> speedMagnitude;
    // Actual retained obstacle-list count (+1c8), not circle vector size.
    std::function<size_t()> avoidanceCount;
    // Required only for a changed nonempty avoidance list. nullopt is the
    // original resolver's false result; no fabricated start is substituted.
    std::function<std::optional<std::vector<V3>>()> resolveAvoidStartingPoint;
};
// The exact strict corridor test used after a successful map trace. It is
// not a swept-circle collision or a general path simplification algorithm.
bool originalAiSmoothingCorridorBlocked(AiMapPoint center,AiMapPoint goal,
                                        const std::vector<AiLocalRestriction>&);
// BotMain::getNewIntermediatePathPos0x701f38. This selects an existing local
// point and preserves original continuation/counter/resource transitions.
// The caller owns fresh initialization and supplies live object/obstacle
// providers; this does not initialize or activate autonomous bots.
class AiPathSmoothing {
    AiPathProgress& progress_;AiPathPlanner& planner_;
    const AiPathfindingSetup& setup_;AiAStarPool& pool_;
    AiPathSmoothingState& state_;AiPathSmoothingProviders providers_;
public:
    AiPathSmoothing(AiPathProgress&,AiPathPlanner&,const AiPathfindingSetup&,
                    AiAStarPool&,AiPathSmoothingState&,AiPathSmoothingProviders);
    // reachedEnd is cleared immediately. Failed paths leave output alone;
    // exhaustion can return false after writing the selected output point.
    bool next(bool& reachedEnd,AiMapPosition& output);
};
}
