// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_soldier_vision.hpp"
namespace bf {
struct AiSenseTargetUnit;
// An already generation-resolved original Information/AIObject pair. A
// missing candidate Information is handled by the enclosing sense scheduler.
// ObjectNode is only the native bridge identity; it is not inferred to be an
// AIObject or a Unit from its world hierarchy.
struct AiSenseTargetInformation {
    ObjectNode* object=nullptr;
    std::function<uint32_t()> types;
    std::function<float()> boundingRadius;
    std::function<V3()> position;
    // Null means the actual Unit plugin is established absent. Unresolved
    // plugin/association data must throw, not return a fabricated absence.
    std::function<const AiSenseTargetUnit*()> unit;
};
struct AiSenseTargetUnit {
    std::function<bool()> hasExposedSoldier;
    // Actual IPIUnit relations and side-specific Information generation
    // resolution. Null means an absent/invalid resolved relation.
    std::function<const AiSenseTargetInformation*(int)> occupiedObject,occupier;
};
struct AiSenseTargetExclusions {
    std::array<ObjectNode*,3> objects{};
    size_t count=3;
};
// Construct once when entering stage2, retain across its candidate loop, and
// discard at stage2 exit. The original vector can shrink to two entries;
// writing its retained third storage slot does not grow it again.
struct AiSenseTargetContext {
    AiSenseTargetExclusions exclusions;
    // These are the references acquired by sense, not new per-target getter
    // calls. Observer Information position is distinct from camera position.
    const V3* observerPosition=nullptr;
    const M4* camera=nullptr;
    const AiVisionFrustum* frustum=nullptr;
    // World scratch survives attempts/candidates; unlike local scratch, it
    // has no initial zero write. Reject an unwritten sample instead of aiming
    // a ray at a guessed origin.
    std::optional<V3> retainedWorldPoint;
};
struct AiSenseTargetServices {
    std::function<std::optional<int>(const AiSenseTargetInformation&)> targetLod;
    std::function<int()> botSide;
    // Environment+60: false leaves all point outputs unchanged. A concrete
    // infantry binding reuses originalAiRandomSoldierSensePoint and its
    // actual retained collision skeleton/shared Rand producer.
    std::function<bool(const AiSenseTargetInformation&,AiSoldierSensePoint&)> soldierSample;
    // Environment+5c: required original mesh-surface sampler, including its
    // own established center fallback. It writes local/world, not bone index.
    std::function<void(const AiSenseTargetInformation&,V3,AiSoldierSensePoint&)> objectSample;
    std::function<bool(V3,V3,const AiSenseTargetExclusions&,bool,float,bool)> collideLine;
    // Original debug flag is queried after each ray, before deciding whether
    // to try another sample. Rendering is required only when the flag is true.
    std::function<bool()> debugEnabled;
    std::function<void(V3,V3,uint32_t,float)> debugLine;
};
struct AiSenseTargetResult {
    bool insideFrustum=false,visible=false;
    bool coarse=false;
    unsigned attemptLimit=0,attempts=0;
    AiSoldierSensePoint point;
};
// BotMain::sense stage2 target kernel0x6fc044..0x6fc75c/0x6fc9fc.
// Candidate enumeration, already-spotted lookup, generation resolution,
// first-sighting propagation and outer stage/budget clocks belong to caller.
AiSenseTargetResult originalAiSenseTarget(const AiSenseTargetInformation&,
    AiSenseTargetContext&,const AiSenseTargetServices&);
}
