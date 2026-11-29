// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_navigation.hpp"
namespace bf {
// AIPathfinding virtual +0x6c: same authored strategic cell, active area bit,
// and equal encoded layers. This does not trace a local line between points.
bool originalAiSameStrategicArea(const AiStrategicMap&,AiMapPosition, AiMapPosition);
// Virtual +0x98: decode the cell's authored anchor for the encoded layer.
// Inactive area bits are intentionally not checked by this original getter.
AiMapPosition originalAiStrategicPosition(const AiStrategicMap&,AiMapPosition encoded);
// Virtual +0x90: actual original arbitrary-position layer selection. Failure
// preserves output; success preserves input x/z and replaces only its layer.
bool originalAiEncodeMapPosition(const AiStrategicMap&,const AiCellMap& minimumMap,
                                AiMapPosition input,AiMapPosition& output);
using AiMapPoint=std::array<float,2>; // original horizontal Pos2 (x,z)
struct AiMapLineTrace {std::vector<AiMapPoint> queried;};
// Original AIMain initializes MapPos scale to1. These loaded-map adapters use
// that recovered unit-scale contract and the caller-selected local map level.
// Normal trace returns false at the first blocked sample, preserving the last
// valid integer point (or the original float start when initially invalid).
bool originalAiMapTrace(const AiCellMap&,AiMapPoint start,AiMapPoint goal,
                       AiMapPoint* lastValid=nullptr,AiMapLineTrace* trace=nullptr);
// The inverted trace returns the first valid sample. If none is found, output
// remains unchanged; an already valid start is returned without truncation.
bool originalAiMapTraceValidPoint(const AiCellMap&,AiMapPoint start,AiMapPoint goal,
                                 AiMapPoint& output,AiMapLineTrace* trace=nullptr);
}
