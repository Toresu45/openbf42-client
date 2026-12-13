// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_bot_decisions.hpp"
#include "ai_information_grid.hpp"
#include "ai_potential_obstacles.hpp"
#include "ai_pathfinding_setup.hpp"
#include "ai_plan_conditions.hpp"
#include "ai_known_information.hpp"
namespace bf {
// BBAvoid::collisionPredicted. The original dimension argument is unused.
// Overlap writes only time=0; misses can retain both caller outputs, or write
// a geometric time outside the look-ahead interval without changing contact.
float originalAiCollisionPredicted(V3 relativePosition,V3 relativeVelocity,int dimension,
    float lookAhead,float radius,V3& contact,float& time);
struct AiAvoidPhysical {
    std::function<V3()> sphereLocalOffset;
    std::function<float()> smallestRadius,mass;
    std::function<float()> boundingBoxRadius;
    // IPIPhysical virtual+0x28: template radius around the object origin.
    std::function<float()> radius;
};
struct AiAvoidMobile {
    std::function<V3()> speed;
    std::function<float()> lookAhead,maximumSpeed;
    std::function<float()> speedMagnitude;
};
// Actual generation plus the original AIObject and plugin interfaces. Absent
// optional plugins mean absent original plugins, not an unfinished factory.
struct AiAvoidInformation {
    const AiLiveInformation* information=nullptr;
    // Exactly one carrier. Known candidates retain observed position/transform;
    // their original Known Physical/Mobile providers are still required.
    const AiKnownInformation* known=nullptr;uint32_t knownHandle=UINT32_MAX;
    std::optional<AiAvoidPhysical> physical;
    std::optional<AiAvoidMobile> mobile;
    std::function<bool()> isPrimary,spawnerHolding;
    std::function<const AiAvoidInformation*()> primaryObject,spawner;
    std::function<uint32_t(int)> sideInformation;
    std::function<ObjectNode*()> object;
    std::function<void()> observeObjectType;
    // Allows the actual spawner's AIObject handle to be obtained directly before
    // an observer-side Information (which can allocate on first use) exists.
    std::function<uint32_t(int)> spawnerInformation={};
};
struct AiInfantryAvoidState {
    bool initiated=false,changed=true;
    float urgency=0;
    uint32_t target=UINT32_MAX;
    std::array<float,2> contact{};
    V3 relativeVelocity{};
    float collisionTime=0;
};
struct AiAvoidUrgencyServices {
    std::function<const AiAvoidInformation*()> current;
    std::function<const AiAvoidInformation*(uint32_t)> resolve;
    std::function<int()> side;
    std::function<uint32_t()> changeTarget;
    std::function<AiInformationGrid&(int,bool)> grid;
    std::function<const AiAvoidInformation&(void*)> gridInformation;
    std::function<float()> maximumObstacleSpeed;
    // Real BotMain::addPotentialObstacle, preserving caller order.
    std::function<void(uint32_t)> addPotentialObstacle;
    std::function<bool(uint8_t)> isOrderedBehavior;
    std::function<bool()> isTakingOrders;
    std::function<float()> orderedMemoryFactor;
};
float originalAiInfantryAvoidUrgency(AiInfantryAvoidState&,uint8_t behavior,
    bool reevaluate,float weight,const AiAvoidUrgencyServices&);
bool originalAiAvoidGridPredicate(const AiAvoidInformation&);
void originalAiAddSlowMovingObstacle(uint32_t,const AiAvoidUrgencyServices&);
// LocalBoundingBox +0x1c, centered radius; separate from originRadius().
float originalAiAvoidBoundingRadius(const GeometryBounds&);
struct AiAvoidBox {AiMapPoint low{},high{},center{};bool valid=false;};
// Pure output projection of 0x72c4d8/0x64bdd8 using the loaded, unit-scale
// original maps. Does not pretend to mutate the retail box-search scratch pool.
AiAvoidBox originalAiAvoidNavigationBox(const AiPathfindingSetup&,int searchType,AiMapPoint);
struct AiMoveToDirectArguments {
    V3 target{};float property44=0,property48=0;uint64_t controls=0;int behavior=0;
    AiPlanCondition breakCondition;
    bool emergency=false; // BAPAMoveToDirect+0x6c
};
class AiMoveToDirectPlan final:public AiPlanStatement {
    AiMoveToDirectArguments arguments_;AiMoveToServices services_;
    AiMoveToSoldierPose pose_;std::function<bool()> reachedEndOfPath_;unsigned status_=0;AiBoatSpeedHistory boatSpeed_;
public:
    AiMoveToDirectPlan(AiMoveToDirectArguments,AiMoveToServices,
        std::function<bool()> reachedEndOfPath,const std::function<float()>& sharedUniform);
    unsigned id()const override{return 7;}
    uint64_t controls()const override{return arguments_.controls;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    bool infantryEntry(AiPlanContext&,AiPlanFlow&);
    bool mediumEntry(AiPlanContext&,AiPlanFlow&);
    bool fullVehicleEntry(AiPlanContext&,AiPlanFlow&,bool tracked,bool wheeled=false);
    bool fullBoatEntry(AiPlanContext& c,AiPlanFlow& f){return fullVehicleEntry(c,f,false);}
    bool mediumBoatEntry(AiPlanContext&,AiPlanFlow&,bool groundVehicle=false);
    bool emergencyMove()const{return arguments_.emergency;}
    V3 target()const{return arguments_.target;}
    float property44()const{return arguments_.property44;}
    float property48()const{return arguments_.property48;}
    unsigned status()const{return status_;}
};
// Composed actual EntryInfanteryMoveTo: both recovered Finding and Direct.
bool originalAiInfantryDirectOrFindingEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
// BAPConObjectSpeed retains its Information generation, not current equipment.
AiPlanCondition originalAiAvoidObjectSpeedCondition(uint32_t,float,
    std::function<const AiAvoidInformation*(uint32_t)>);
struct AiInfantryAvoidPlanServices {
    std::function<const AiAvoidInformation*()> current;
    std::function<const AiAvoidInformation*(uint32_t)> resolve;
    std::function<int(const AiAvoidInformation&)> searchType;
    std::function<AiAvoidBox(int,AiMapPoint)> navigationBox;
    std::function<uint32_t(int)> minimumLevel;
    std::function<const AiControlProperty&(const AiAvoidInformation&)> controlProperty;
    std::function<void()> clearContext,clearDebugger;
    AiWaypointPoseServices pose;
    std::function<bool()> reachedEndOfPath;
    std::function<float()> sharedUniform;
    // BotMain::getWaypoints()->getGoalPoint. Empty lists return false without
    // writing the point. Callers must not fabricate a current-position goal.
    std::function<bool(V3&)> waypointGoal;
    std::function<uint32_t()> currentHandle;
};
// Original in-box and defined-input fallback branches. Retail's crossing-angle
// out-of-box path consumes unwritten callee-save registers, and its outermost
// fallback with an empty waypoint list consumes an unwritten stack point;
// those two paths reject instead of inventing the missing values.
std::shared_ptr<AiPlanStatement> originalAiInfantryAvoidPlan(AiInfantryAvoidState&,int behavior,
    std::shared_ptr<AiPlanStatement>& current,const AiInfantryAvoidPlanServices&);
std::shared_ptr<AiDecisionBehavior> originalAiInfantryAvoidBehavior(const AiBehaviorDeclaration&,
    AiAvoidUrgencyServices,AiInfantryAvoidPlanServices);
std::shared_ptr<AiPlanStatement> originalAiVehicleAvoidPlan(AiInfantryAvoidState&,int behavior,
    std::shared_ptr<AiPlanStatement>& current,const AiInfantryAvoidPlanServices&);
std::shared_ptr<AiDecisionBehavior> originalAiVehicleAvoidBehavior(const AiBehaviorDeclaration&,
    AiAvoidUrgencyServices,AiInfantryAvoidPlanServices);
}
