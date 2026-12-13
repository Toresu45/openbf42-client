// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "object_grid.hpp"
#include <simd/simd.h>
#include <cstdint>
#include <functional>
#include <vector>
namespace bf {
struct AiSenseCandidate {float distanceSquared=0;uint32_t information=UINT32_MAX;};
struct AiSenseObject;
struct AiSenseObjectUnit {
    // Actual AIObjectUnit template+0x16 and concrete PCO occupancy relation.
    std::function<bool()> hasExposedSoldier,isOccupied;
    std::function<const AiSenseObject*()> occupier;
};
// Actual IAIObject operations, not guessed from an IObject hierarchy/name.
// Absent Unit is admissible only when pluginFlags has no bit8; a set bit
// requires a resolved concrete plugin. Child cursor follows original order.
struct AiSenseObject {
    const void* identity=nullptr;
    std::function<int()> side;
    std::function<const simd::float3&()> position;
    std::function<uint32_t(int)> information;
    std::function<uint32_t()> pluginFlags;
    std::function<const AiSenseObjectUnit*()> unit;
    std::function<const AiSenseObject*(uint32_t&)> firstChild,nextChild;
};
struct AiSenseCandidateExpansionServices {
    std::function<int()> botSide;
    std::function<const simd::float3&()> observerPosition;
};
// BotMain stage0 predicate0x706324: side first, Unit-bit only for neutral,
// then strict distance<viewDistanceSquared. No radius expansion.
bool originalAiAcceptSenseObject(const AiSenseObject&,int observerSide,
    simd::float3 observerPosition,float viewDistanceSquared);
struct AiSenseWorldQueryServices {
    // Actual ObjectTemplate::getName read is performed before raw AI lookup,
    // despite its result being discarded by the original AIPredWrapper.
    std::function<void(GridObject&)> readTemplateName;
    std::function<const AiSenseObject*(GridObject&)> aiObject;
    // ObjectManager virtual+30, copied before its live radius getter. It is
    // supplied separately from the Quad all-visible world-matrix getter.
    std::function<simd::float3(GridObject&)> absolutePosition;
};
// BFEnvironment671f98 -> ObjectManager1a3f40 root/predicate branch. The caller
// supplies original full and flattened frustums. Appends to AI output as retail
// does; manager scratch queues are local and cleared. No cross-grid dedup.
void originalAiWorldFrustumObjects(const BinSphereNode*,QuadSphereGrid&,
    const GridFrustumPlanes&,const GridQuadFrustum&,int observerSide,
    simd::float3 observerPosition,float viewDistanceSquared,
    const AiSenseWorldQueryServices&,std::vector<const AiSenseObject*>&);
// After the actual ordered world-frustum query, clear retained candidates and
// append each root, its exposed occupier, then exposed occupiers of children.
// Information, observer position, target position are queried in that order
// for every append. Invalid handles and duplicate identities are preserved.
void originalAiExpandSenseCandidates(const std::vector<const AiSenseObject*>&,
    std::vector<AiSenseCandidate>&,const AiSenseCandidateExpansionServices&);
// Original template-static shuffle state is shared across all bot sorts and
// retained across calls. A bot-local fresh state is not an equivalent producer.
struct AiSenseCandidateSortState {int32_t shuffle=-4;};
void originalAiSortSenseCandidates(std::vector<AiSenseCandidate>&,AiSenseCandidateSortState&);
}
