// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_infantry_scout.hpp"
#include "ai_fire_conditions.hpp"
#include "ai_pathfinding_setup.hpp"
#include "ai_object_sight_sample.hpp"
namespace bf {
class AiCoverObject;
// One original BBPTakeCover array entry. Uninitialization changes only the
// initiated bit; retained target/cover data are not reset by BBPPattern.
struct AiInfantryTakeCoverGeneratorState {
    bool initiated=false,dangerIsObject=false;
    uint32_t cover=UINT32_MAX,danger=UINT32_MAX;
    // The selector leaves these words unwritten without a winner. The
    // terrain branch copies but never consumes them; selected geometry does.
    std::optional<V3> coverPosition;
    V3 dangerPosition{};
};
using AiTakeCoverResolve=std::function<const AiFireTargetInformation*(uint32_t)>;
void originalAiInfantryTakeCoverInitialize(AiInfantryTakeCoverGeneratorState&,
    V3 danger,std::optional<V3> coverPosition,uint32_t cover);
void originalAiInfantryTakeCoverInitialize(AiInfantryTakeCoverGeneratorState&,
    uint32_t danger,std::optional<V3> coverPosition,uint32_t cover,const AiTakeCoverResolve&);
class AiTakeCoverInfoPlan final:public AiPlanStatement {
public:
    AiTakeCoverInfoPlan(V3,std::shared_ptr<AiPlanStatement>,int behavior);
    AiTakeCoverInfoPlan(uint32_t,const AiTakeCoverResolve&,
        std::shared_ptr<AiPlanStatement>,int behavior);
    const bool dangerIsObject;
    const uint32_t danger;
    // The object constructor leaves these words unwritten if lookup fails.
    // Native code represents that state explicitly and never invents a point.
    const std::optional<V3> dangerPosition;
    const std::shared_ptr<AiPlanStatement> child;
    unsigned id()const override{return 14;}
    unsigned infoType()const override{return 6;}
    uint64_t controls()const override{return child->controls();}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
};
struct AiTakeCoverSearchRectangle {int32_t lowX=0,lowZ=0,highX=0,highZ=0;};
// Original integer rectangle BEFORE world-size clipping. Preserve the retail
// negative-Z branch which extends highX (not highZ) by100 at0x6b457c.
AiTakeCoverSearchRectangle originalAiTakeCoverSearchRectangle(V3 own,V3 danger);
// Genuine loaded walk map and original PatchTerrain height provider. Scans Z
// outside X, both in steps4, retaining the first strictly lower valid sample.
V3 originalAiTakeCoverTerrainDestination(V3 own,V3 danger,int searchType,
    const AiPathfindingSetup&,const AiWorldMapSettings&,
    const std::function<float(float,float)>& terrainHeight);
// Nonempty selected Cover. A failed first projection leaves the retail zero destination.
// On success, use the authored side of the chosen portal if the retail post-loop
// cursor is outside the template allocation.
AiMapPoint originalAiTakeCoverPortalDestination(const AiCoverObject&,const M4& transform,V3 danger,
    const AiPathfindingSetup&,int searchType);
struct AiTakeCoverObjectAdmission {bool physical=false,cover=false;const AiCoverObject* runtime=nullptr;};
struct AiInfantryTakeCoverPlanServices {
    AiFireConditionServices conditions;
    AiLookDirectionServices look;
    const AiPathfindingSetup* navigation=nullptr;
    const AiWorldMapSettings* worldMapSettings=nullptr;
    // An absent optional means an actual missing/stale generation. A present
    // object reports its original Physical/Cover Information plugins. Missing
    // callback means unimplemented resolution and must reject, not mean empty.
    std::function<std::optional<AiTakeCoverObjectAdmission>(uint32_t)> resolveCover;
    std::function<float(float,float)> terrainHeight;
    std::function<void()> clearContext,clearDebugger;
    std::function<std::shared_ptr<AiMoveToFindingPlan>(AiMoveToFindingArguments)> createMovement;
    AiWaypointPoseServices pose;
    std::function<float()> sharedUniform;
    // Selected Cover uses the actual AIObject geometry sampler, whose object
    // getters are distinct from observed Information position/transform.
    std::function<AiObjectSightSampleTarget(uint32_t)> coverSampleTarget;
    CollisionTraversalContext* sampleTraversal=nullptr;
    const AiObjectSightSampleBindings* sampleBindings=nullptr;
    AiObjectSightSampleWorkspace* sampleWorkspace=nullptr;
    const AiPathProgress* pathProgress=nullptr;
};
// Both terrain and selected-Cover movement, including portal projection.
std::shared_ptr<AiPlanStatement> originalAiInfantryTakeCoverPlan(
    AiInfantryTakeCoverGeneratorState&,int behavior,AiBotPlanState&,
    const AiInfantryTakeCoverPlanServices&);
}
