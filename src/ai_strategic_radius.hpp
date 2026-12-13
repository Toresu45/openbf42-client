// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_pathfinding_setup.hpp"
namespace bf {
// AIPathfinding0x72e0f8 / StrategicMap0x655e30,0x655f48. Appends connected
// strategic anchors in original depth-first order. The first fringe anchor is
// appended before its radius check, so this is NOT a geometric radius filter.
// Returns false only for an out-of-world center; missing layers append nothing.
// Native maps must have clean temporary visitation bits at query entry.
bool originalAiStrategicPositionsWithinRadius(const AiStrategicMap&,
    const AiCellMap& minimum,AiMapPosition center,float radius,
    std::vector<AiMapPosition>& output);
bool originalAiStrategicPositionsWithinRadius(const AiPathfindingSetup&,int searchType,
    AiMapPosition center,float radius,std::vector<AiMapPosition>& output);
}
