// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_waypoints.hpp"
namespace bf {
struct AiBotPlanState;
struct AiMoveToDirectArguments;
// One original BBMoveTo/BBPGotoWaypointSoldier per-bot array entry. This is
// generator state, not a statement completion flag or soldier admission test.
struct AiGotoWaypointState {bool initiated=false,changed=false;float urgency=0;};
struct AiGotoWaypointUrgencyServices {
    std::function<float(unsigned)> radioStrength;
    std::function<const AiLiveInformation*()> information;
    std::function<bool(uint8_t)> isOrderedBehavior;
    std::function<bool()> isTakingOrders;
    std::function<float()> orderedMemoryFactor; // BotMemory+8, only when ordered
    std::function<void(float)> addToMoveInclination;
    AiWaypointServices waypoints;
};
float originalAiGotoWaypointUrgency(AiGotoWaypointState&,AiWaypointList&,
    uint8_t behavior,bool reevaluate,float weight,const AiGotoWaypointUrgencyServices&);
// BBMoveToFixed contributes to movement inclination; its behavior urgency stays zero.
void originalAiFixedSeatMoveInclination(float& retained,bool& changed,AiBotWaypoints&,
    uint8_t behavior,bool reevaluate,float weight,const AiGotoWaypointUrgencyServices&,
    const std::function<bool()>& outsideOrderedArea);
// AITemplateControlInfo::getDriveControls returns a PPC 32-bit slw/or word;
// the factory then sign-extends that word to its statement's 64-bit mask.
int32_t originalAiWaypointDriveControls(const AiControlProperty&);
// AIObject::getSoldierPose admits BFSoldierTemplate through isType, then maps
// original BFSoldier body poses0/1/2 to AI poses1/2/3. Other objects/poses return0.
unsigned originalAiObjectSoldierPose(bool isSoldierTemplate,int bodyPose);
class AiSerialPlan final:public AiPlanStatement {
    std::vector<std::shared_ptr<AiPlanStatement>> children_;size_t cursor_=0;
public:
    explicit AiSerialPlan(int behavior):AiPlanStatement(behavior){}
    unsigned id()const override{return 1;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    uint64_t controls()const override;
    void append(std::shared_ptr<AiPlanStatement>);
    bool waitForChild=true;
    size_t cursor()const{return cursor_;}
    const auto& children()const{return children_;}
};
class AiWaypointInfoPlan final:public AiPlanStatement {
public:
    AiWaypointInfoPlan(V3,std::shared_ptr<AiPlanStatement>,int behavior);
    unsigned id()const override{return 14;}
    unsigned infoType()const override{return 1;}
    uint64_t controls()const override;
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    const V3 target;
    const std::shared_ptr<AiPlanStatement> child;
};
struct AiWaypointPoseServices {
    AiMoveToServices movement;
    // Information owner's AIObjectReal::getSoldierPose, not render animation.
    std::function<int(const AiLiveInformation&)> currentPose;
};
class AiWaypointPosePlan final:public AiPlanStatement {
    AiMoveToSoldierPose pose_;AiWaypointPoseServices services_;
    bool finishWhenReached_=true;
public:
    AiWaypointPosePlan(int behavior,AiWaypointPoseServices,const std::function<float()>& sharedUniform);
    // Same original SoldierPose action, with the explicit desired pose and
    // completion condition used by Fire (True run / False completion).
    AiWaypointPosePlan(int behavior,unsigned desired,bool finishWhenReached,
        AiWaypointPoseServices,const std::function<float()>& sharedUniform);
    // Same original SoldierPose statement with an already constructed component
    // (Scout has distinct normal/attacked/unsafe poses and two RNG consumers).
    AiWaypointPosePlan(int behavior,AiMoveToSoldierPose,AiWaypointPoseServices,
        bool finishWhenReached);
    unsigned id()const override{return 22;}
    uint64_t controls()const override{return 0x30000000u;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    bool infantryEntry(AiPlanFlow&);
    const AiMoveToSoldierPose& poseState()const{return pose_;}
};
bool originalAiWaypointPoseEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
struct AiGotoWaypointPlanServices {
    std::function<const AiLiveInformation*()> information;
    std::function<const AiControlProperty&(const AiLiveInformation&)> controlProperty;
    std::function<float(const AiLiveInformation&)> physicalRadius,mobileMaximumSpeed;
    std::function<void()> clearContext,clearDebugger;
    // Must construct the actual recovered navigation-backed movement plan.
    // Required only after the original reuse/error/goal gates admit replacement.
    std::function<std::shared_ptr<AiMoveToFindingPlan>(AiMoveToFindingArguments)> createMovement;
    std::function<std::shared_ptr<AiPlanStatement>(uint64_t controls,int behavior)> createBoatLookAhead;
    // BeachLanding inside the selected zone creates Direct with its final ctor flag false.
    std::function<std::shared_ptr<AiPlanStatement>(AiMoveToDirectArguments)> createBoatDirect;
    std::function<std::shared_ptr<AiPlanStatement>(V3,float,float,int)> createPlanePoint; // target, clearance, arrival radius, behavior
    AiWaypointPoseServices pose;
    std::function<float()> sharedUniform;
};
std::shared_ptr<AiPlanStatement> originalAiGotoWaypoint2dPlan(AiGotoWaypointState&,AiWaypointList&,int behavior,
    AiBotPlanState&,const AiGotoWaypointPlanServices&);
std::shared_ptr<AiPlanStatement> originalAiGotoWaypointBoatPlan(AiGotoWaypointState&,AiWaypointList&,int behavior,
    AiBotPlanState&,const AiGotoWaypointPlanServices&);
// Admitted WPMoveTo (ID1) path only. Caller owns the current plan assignment,
// exactly as BotMain does after generatePlan. Cancellation clears that same
// shared owner; reuse returns the same object and retains its execution cursor.
std::shared_ptr<AiPlanStatement> originalAiGotoWaypointSoldierPlan(
    AiGotoWaypointState&,AiMoveToWaypoints&,int behavior,bool hasPlan,
    std::shared_ptr<AiPlanStatement>& current,const AiGotoWaypointPlanServices&);
}
