// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_goto_waypoint.hpp"
#include "ai_move_to_object.hpp"
#include "ai_path_smoothing.hpp"
#include "ai_start_avoidance.hpp"
#include "ai_terrain.hpp"

namespace bf {
class AiRegisteredBot;
class AiServerSoldierWorld;
class AiServerVehiclePositions;
class AiObjectMobile;
class AiBotMainOwner;
class AiMainConstruction;
class AiStrategicAreaRegistry;
struct AiPlayerCameraServices;
struct AiInfantryAvoidPlanServices;
// One registered bot's view of its four persistent Path records. All component
// reads resolve its current equipment. The level owns the maps and resource pool.
class AiServerBotMovement {
    AiBotMainOwner& bot_;
    AiServerSoldierWorld& world_;
    std::function<AiServerVehiclePositions*(ObjectNode&)> vehicles_;
    AiPathProgress progress_;
    AiPathPlanner planner_;
    AiPathPhysicalProviders physical_;
    AiStartAvoidance avoidance_;
    AiPathInitialization initialize_;
    AiPathSmoothing smooth_;
    AiWaypointPoseServices pose_;
    std::function<float()> random_;
    M4 cameraMatrix_;
    const AiLiveInformation& equipment()const;
    AiServerVehiclePositions* vehicle(const AiLiveInformation&)const;
    AiObjectMobile& mobile(const AiLiveInformation&)const;
    template<class F> decltype(auto) withPhysical(const AiLiveInformation&,F)const;
public:
    AiServerBotMovement(AiRegisteredBot&,AiServerSoldierWorld&,AiMainConstruction&,
        const Terrain&,const AiStrategicAreaRegistry&,AiPlayerCameraServices,std::function<float()>,
        std::function<AiServerVehiclePositions*(ObjectNode&)>);
    AiPathPlanningResult tick(double budget){return planner_.update(budget);}
    const AiPathProgress& progress()const{return progress_;}
    float maximumRemovalDistance(){return progress_.removalDistance(physical_);}
    std::shared_ptr<AiMoveToFindingPlan> moveToPoint(AiMoveToFindingArguments);
    std::shared_ptr<AiMoveToObjectFindingPlan> moveToObject(AiMoveToObjectFindingArguments,
        const AiPathfindingSetup&,decltype(AiMoveToObjectServices::target));
    void bind(AiGotoWaypointPlanServices&,AiServerVehiclePositions*);
    void bindAvoid(AiInfantryAvoidPlanServices&,const AiPathfindingSetup&);
};
}
