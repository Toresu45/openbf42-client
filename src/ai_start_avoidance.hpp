// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_potential_obstacles.hpp"
#include "ai_path_geometry.hpp"
namespace bf {
struct AiNearStrategicTrace {
    unsigned rings=0,boundaryMask=0;std::vector<AiMapPosition> candidates;
};
// Original0x72e19c: valid-point identity, local authored layer/anchor, or
// expanding strategic-cell perimeter followed by shared-random cell choice.
// Returns no point only when the original finds no populated candidate cell.
std::optional<AiMapPosition> originalAiNearStrategicPosition(const AiPathfindingSetup&,
    int searchType,AiMapPosition,const std::function<float()>& uniform,
    AiNearStrategicTrace* trace=nullptr);
struct AiStartAvoidanceProviders {
    std::function<const AiLiveInformation*()> information;
    AiPathPhysicalProviders physical;
    std::function<int()> searchType; // actual current equipment Mobile template
    std::function<const AiObstacleInformation*(uint32_t)> resolve;
    std::function<V3(const AiObstacleInformation&)> facing;
    // AIPathfinding virtual+9c, getNearStrategicPosition0x72e19c. The original
    // caller ignores its bool then reads output; absence of a produced point
    // is an explicit native guard, never an invented nearest-point fallback.
    std::function<std::optional<AiMapPosition>(int,AiMapPosition)> nearStrategicPosition;
};
class AiStartAvoidance {
    const AiPathfindingSetup& setup_;
    const std::map<uint32_t,AiPotentialObstacle>& obstacles_;
    AiStartAvoidanceProviders providers_;
    int searchType()const;
    bool valid(AiMapPoint)const;
    bool trace(AiMapPoint,AiMapPoint)const;
    bool traceValid(AiMapPoint,AiMapPoint,AiMapPoint&)const;
public:
    AiStartAvoidance(const AiPathfindingSetup&,
        const std::map<uint32_t,AiPotentialObstacle>&,AiStartAvoidanceProviders);
    // Full original0x7007ac: clear output, resolve current equipment, append
    // actual position, then gate on authored ITSoldier and retained obstacles.
    // False preserves partial points, matching the original caller contract.
    bool resolve(std::vector<V3>&)const;
    // Exact0x70087c continuation. Existing initialization already performed
    // the clear/position/type/count prefix; bind here without duplicating it.
    bool specialized(const AiLiveInformation&,std::vector<V3>&)const;
};
}
