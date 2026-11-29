// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_sensing.hpp"
#include "scene.hpp"
namespace bf {
class SoldierPreview;
// Original Frustum plane order and arithmetic, shared by sight and memory.
// The camera and view distance must be AIPlayer's actual values. This is not
// the display FOV and does not include the separate ranged candidate frustum.
struct AiVisionFrustum {
    std::array<simd::float4,6> planes{};
    // Original Frustum retains local planes and its last transform, needed by
    // QuadTreeCuller's flattened copy. Handcrafted target-only test planes may
    // omit this; a world-frustum query must use an established transformation.
    std::array<simd::float4,6> localPlanes{};
    std::optional<M4> transformation;
    bool containsSphere(V3 position,float radius)const;
};
struct AiGridFrustum {
    AiVisionFrustum frustum;
    std::array<float,2> low,high;
};
// BBChange::runwayClear asks for an orthographic volume scaled by the
// observed aircraft's local Physical extents, with its forward Y removed.
AiGridFrustum originalAiRunwayFrustum(M4 aircraft,V3 extents);
AiVisionFrustum originalAiVisionFrustum(uint32_t ownInformationTypes,
    float viewDistance,const M4& actualCamera);
// sense stage0 uses three progressively narrower distance bands. Both
// frustums use aspect1 and the original authored-in-executable angle table.
AiVisionFrustum originalAiRangedVisionFrustum(uint32_t ownInformationTypes,
    unsigned range,float viewDistance,const M4& actualCamera);
AiVisionFrustum originalAiFlattenedVisionFrustum(const AiVisionFrustum&);
float originalAiSenseVisionAngle(uint32_t types,unsigned range);
struct AiSoldierSensePoint {V3 local{},world{};uint32_t index=UINT32_MAX;};
// Actual retained collision skeleton (+284), not the visible skin (+280).
// False leaves every output unchanged, as the original functions do.
bool originalAiSoldierSensePoint(SoldierPreview&,uint32_t informationTypes,
    uint32_t index,AiSoldierSensePoint&);
bool originalAiRandomSoldierSensePoint(SoldierPreview&,uint32_t informationTypes,
    const std::function<float()>& sharedUniform,AiSoldierSensePoint&);
struct AiSoldierVisionServices {
    std::function<float()> sharedUniform;
    // BFEnvironment+54. True means blocked. Required original parameters:
    // own/target/exposed-transport exclusions, coarse-target flag, .75, true.
    // This boundary is deliberately not replaced with a renderer depth test.
    std::function<bool(V3,V3,const std::array<ObjectNode*,3>&,bool,float,bool)> collideLine;
};
struct AiSoldierVisionResult {
    bool insideFrustum=false,visible=false;
    AiSoldierSensePoint point;
    // Reports the retained index write performed before the random sample's
    // ray, even if that ray fails. Other successful paths retain the index.
    bool writePointIndex=false;
};
// Concrete soldier branch of updateMemory0x6fde68..0x6fe4f4. The actual
// BotManager target-LOD and Unit exposed-transport query remain required
// inputs, not inferred from SoldierPreview's ownership. The function
// receives the third ignore slot after the original conditional overwrite;
// the queue caller must retain it across targets (retail does not reset it).
// This checks sight and commits the random-point index before its ray. Target
// observation, hierarchy notification, requeue and budget traversal must follow
// in their original order before scheduler admission.
AiSoldierVisionResult originalAiRecheckSoldierVision(SoldierPreview& target,
    uint32_t targetInformationTypes,AiSpottedObject& remembered,
    const AiVisionFrustum&,V3 cameraPosition,ObjectNode& observer,
    const std::function<std::optional<int>()>& originalTargetLod,
    const std::function<ObjectNode*()>& exposedTransport,
    const AiSoldierVisionServices&);
}
