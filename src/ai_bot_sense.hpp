// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_sense_candidates.hpp"
#include "ai_sense_target.hpp"
#include "ai_sense_directions.hpp"
namespace bf {
struct AiSenseObserver {
    const AiVisionInformation* sight=nullptr;
    ObjectNode* object=nullptr;
    std::function<uint32_t()> types;
    std::function<const V3&()> position;
};
struct AiSenseResolvedTarget {
    const AiVisionInformation* sight=nullptr;
    const AiSenseTargetInformation* target=nullptr;
};
struct AiBotSenseState {
    unsigned phase=0,range=0,nextCandidate=0;
    bool obstructed=false;
    double lastScanTime=-1000000.;
    std::vector<AiSenseCandidate> candidates;
    AiVisionFrustum visionFrustum,rangeFrustum;
    std::optional<V3> rangeForward;
    AiSenseDirectionsState directions;
};
struct AiBotSenseServices {
    std::function<double()> cpuTime,aiTime;
    std::function<const AiSenseObserver*()> currentInformation;
    std::function<const M4&()> camera;
    std::function<float()> viewDistance;
    std::function<int()> botSide;
    // BFEnvironment+50 preserves original culler order and predicate timing.
    std::function<void(const AiVisionFrustum&,int,V3,float,std::vector<const AiSenseObject*>&)> queryObjects;
    std::function<std::optional<AiSenseResolvedTarget>(uint32_t)> resolveTarget;
    AiSenseTargetServices target;
    // Same observer-primary hierarchy as revisits, but first sightings notify
    // every present bot, including the observer; events own Information writes.
    AiVisionRevisitServices propagation;
};
struct AiBotSenseResult {size_t considered=0,remembered=0,invalid=0,visible=0;};
// Startup7064a4 fills these thresholds from six original double cosine inputs.
float originalAiSenseRotationThreshold(bool obstructed,unsigned range);
// The distinct sense propagation path0x6fc760..0x6fc9cc; no direct setTime and
// no self-notification skip. A secondary parent provider must preserve the
// original two parent-object getter calls before its side/generation lookup.
void originalAiPropagateFirstSighting(const AiVisionInformation& observer,
    const AiVisionInformation& target,V3 local,uint32_t index,const AiVisionRevisitServices&);
// Concrete BotMain::sense stage/range/candidate/budget caller. Outer manager
// scheduling, world-query ownership and registered recipients remain required.
AiBotSenseResult originalAiSense(AiBotSenseState&,const double& budget,
    AiBotVisionMemory&,AiSenseCandidateSortState&,const AiBotSenseServices&);
}
