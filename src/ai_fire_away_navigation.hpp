// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_path_geometry.hpp"
#include "ai_pathfinding_setup.hpp"
#include <simd/simd.h>
namespace bf {
// Diagnostics only: all acceptance comes from the actual decoded CellMap.
struct AiFireAwayAttempt {
    float angle=0,distanceSquared=0;
    AiMapPoint goal{},result{};
    bool clear=false,selected=false;
    AiMapLineTrace map;
};
struct AiFireAwayTrace {
    AiMapPoint direction{};
    float thresholdSquared=0;
    std::vector<AiFireAwayAttempt> attempts;
};
// TraceUtils::tracePointOnCircle0x60aac4. The map overload receives the
// search type's actual minimum-level map; it never supplies a raycast or a
// successful callback in place of the original navigation predicate.
bool originalAiTracePointOnCircle(const AiCellMap&,AiMapPoint direction,
    AiMapPoint target,AiMapPoint start,float angle,float range,AiMapPoint& output,
    AiFireAwayAttempt* = nullptr);
// BBPFireInfantery::calculateAwayPosition0x69f024. The result deliberately
// has y=0, including the all-traces-failed fallback, as vec2ToVec3XZ0x60accc
// writes. Ground height/layer encoding belongs to the later movement consumer.
simd::float3 originalAiInfantryAwayPosition(const AiCellMap&,simd::float3 own,
    simd::float3 target,float range,AiFireAwayTrace* = nullptr);
// Concrete IAIPathfinding virtual+4c/minimum-level adapter. searchType must
// come from the matching own Information's actual Mobile plugin. Unlike
// isVehicleUsed/isValidPosition, this trace overload has no -1 success path.
simd::float3 originalAiInfantryAwayPosition(const AiPathfindingSetup&,int searchType,
    simd::float3 own,simd::float3 target,float range,AiFireAwayTrace* = nullptr);
}
