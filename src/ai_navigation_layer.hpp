// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_navigation.hpp"
namespace bf {
// Optional diagnostics only; enabling a trace does not alter the original
// queue/predicate order. Visited positions are world MapPos coordinates.
struct AiStrategicLayerTrace {
    bool flooded=false;
    size_t minimumMapQueries=0,enqueued=0,popped=0;
    std::vector<AiMapPosition> visited;
};
// StrategicMap::getStrategicCellInfoNo0x6556fc. The caller supplies this
// Vehicle's getMinLevelMap, not its current/max-level map. MapPos.layer is
// ignored. Returns authored Info0..3, or -1 for a blocked position or failed
// special layer3 connection. This never substitutes the nearest waypoint.
int originalAiStrategicLayer(const AiStrategicMap&,const AiCellMap& minimumMap,
    AiMapPosition,AiStrategicLayerTrace* trace=nullptr);
}
