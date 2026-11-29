// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_move_to.hpp"
#include "ai_plan_conditions.hpp"
namespace bf {
struct AiMoveToObjectFindingArguments {
    uint32_t target=UINT32_MAX;
    float range=0,property44=0,property48=0;
    AiPlanCondition breakCondition;
    uint64_t controls=0;int behavior=0;bool cacheTwo=false;
    AiPlanCondition reinitializeCondition;
    float minimumDistance=0;
};
// Observed Information getters, not live hidden enemy state. Missing Mobile
// and Physical are represented by absent callbacks, not fabricated zero values.
struct AiMoveToObjectTarget {
    std::function<V3()> position;
    std::function<float()> radius;
    std::function<bool(V3&)> mobileValidPosition;
    std::function<bool()> isPrimary;
    // Only consulted for a nonprimary target with no own Mobile. Resolves its
    // primary's Information on the bot's actual side; empty means absent Mobile.
    std::function<std::function<bool(V3&)>()> primaryMobile;
};
struct AiMoveToObjectServices {
    AiMoveToServices movement;
    std::function<std::optional<AiMoveToObjectTarget>(uint32_t)> target;
    std::function<int()> searchType;
    std::function<bool(V3&)> ownValidPosition;
};
class AiMoveToObjectFindingPlan final:public AiPlanStatement {
    AiPathInitialization& initialization_;AiPathProgress& progress_;
    AiPathSmoothing& smoothing_;const AiPathfindingSetup& navigation_;
    AiPathPhysicalProviders physical_;AiMoveToObjectServices services_;
    std::function<float()> random_;
    AiMoveToSoldierPose pose_;AiMoveToObjectFindingArguments arguments_;
    V3 goal_{};std::array<float,2> second_{};
    float minimumDistance_=0;bool valid_=false,reached_=false,reinitializeWasTrue_=true;
    unsigned status_=0;AiBoatSpeedHistory speedHistory_;
    void initialize();void nextPoint();
public:
    AiMoveToObjectFindingPlan(AiMoveToObjectFindingArguments,AiPathInitialization&,
        AiPathProgress&,AiPathSmoothing&,const AiPathfindingSetup&,
        AiPathPhysicalProviders,AiMoveToObjectServices,const std::function<float()>& sharedUniform);
    unsigned id()const override{return 9;}
    uint64_t controls()const override{return arguments_.controls;}
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    bool update(AiPlanContext&);
    bool mediumEntry(AiPlanContext&,AiPlanFlow&);
    bool fullEntry(AiPlanContext&,AiPlanFlow&,bool tracked,bool wheeled=false);
    bool fullBoatEntry(AiPlanContext&,AiPlanFlow&);
    bool mediumVehicleEntry(AiPlanContext&,AiPlanFlow&,bool boat);
    bool valid()const{return valid_;}
    bool reached()const{return reached_;}
    V3 goal()const{return goal_;}
    std::array<float,2> secondPoint()const{return second_;}
    unsigned status()const{return status_;}
    float minimumDistance()const{return minimumDistance_;}
    const AiMoveToSoldierPose& poseState()const{return pose_;}
};
bool originalAiBoatMoveToObjectEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
bool originalAiMediumBoatObjectEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
bool originalAiCarMoveToObjectEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
bool originalAiTrackedMoveToObjectEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
bool originalAiMediumGroundObjectEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
bool originalAiInfantryMoveToObjectEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
}
