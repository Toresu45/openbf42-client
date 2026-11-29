// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_medium_soldier.hpp"
#include "ai_medium_boat.hpp"
#include "ai_full_boat.hpp"
#include "ai_path_initialization.hpp"
#include "ai_path_smoothing.hpp"
#include "ai_steering.hpp"
namespace bf {
// BAPAComponentSoldierPose. Enum values are the retail SoldierPose values,
// not SoldierPreview posture indices. The caller owns the request/apply phase.
class AiMoveToSoldierPose {
    unsigned normal_=1,attacked_=3,unsafe_=2,current_=1;
    float attackerThreshold_=0,controlThreshold_=0,period_=10,lastTime_=-__FLT_MAX__;
public:
    explicit AiMoveToSoldierPose(const std::function<float()>& sharedUniform);
    AiMoveToSoldierPose(unsigned normal,unsigned attacked,float attackerThreshold,
        unsigned unsafe,float controlThreshold,float period,const std::function<float()>& sharedUniform);
    unsigned compute(float attackers,float control,double time,V3 position,
        const std::function<float(float,float)>& waterLevel,
        const std::function<float(float,float)>& terrainHeight);
    float attackerThreshold()const{return attackerThreshold_;}
    float lastTime()const{return lastTime_;}
};
struct AiMoveToServices {
    std::function<const AiLiveInformation*()> information;
    std::function<bool(const AiLiveInformation&)> hasMobile,physicsEnabled;
    std::function<void(const AiLiveInformation&)> enablePhysics;
    // Constructor's Mobile Information owner getProperty(2), before position/init.
    std::function<void(const AiLiveInformation&)> observeMobileTemplate;
    std::function<float(const AiLiveInformation&)> mobileMaximumSpeed;
    std::function<const M4&()> cameraWorld;
    std::function<AiInfantryControl(const AiLiveInformation&)> controlTemplate;
    std::function<float(const AiLiveInformation&)> cameraRelativeYaw;
    std::function<double()> time;
    std::function<float()> controlLevel,attackerStrength;
    std::function<float(float,float)> waterLevel,terrainHeight;
    std::function<void(unsigned)> requestSoldierPose;
    AiMediumSoldierServices medium;
    AiMediumBoatServices mediumBoat;
    std::function<bool(const AiLiveInformation&,std::array<float,2>,unsigned&,AiPlayerInput&)> fullCarDrive;
    std::function<bool(const AiLiveInformation&,std::array<float,2>,unsigned&,AiBoatSpeedHistory&,AiPlayerInput&)> fullBoatDrive;
    std::function<bool(const AiLiveInformation&,std::array<float,2>,unsigned&,AiBoatSpeedHistory&,AiPlayerInput&,bool)> fullTrackedDrive;
};
struct AiMoveToFindingArguments {
    V3 target{};float property44=0,property48=0,tolerance=0;
    uint64_t controls=0;int behavior=0;bool cacheZero=false;
    // Real BAPCondition execution; no default always-false condition.
    std::function<bool()> breakCondition;
};
// Original BAPAMoveToFinding and EntryInfanteryMoveTo, composed with the
// existing native BotMain path consumers. Goal choice, scheduler and services
// remain explicit; constructing this plan does not activate an actor.
class AiMoveToFindingPlan final:public AiPlanStatement {
    AiPathInitialization& initialization_;AiPathProgress& progress_;
    AiPathSmoothing& smoothing_;AiPathPhysicalProviders physical_;
    AiMoveToServices services_;AiMoveToSoldierPose pose_;
    AiMoveToFindingArguments arguments_;std::array<float,2> second_{};
    float absoluteTolerance_=0;bool valid_=true,reached_=false;
    unsigned status_=0;AiBoatSpeedHistory boatSpeed_;
    const AiLiveInformation& requiredInformation()const;
    void nextPoint(bool fractionalGoal);
public:
    AiMoveToFindingPlan(AiMoveToFindingArguments,AiPathInitialization&,AiPathProgress&,
        AiPathSmoothing&,AiPathPhysicalProviders,AiMoveToServices,
        const std::function<float()>& sharedUniform);
    unsigned id()const override;
    bool executeDefault(AiPlanContext&,AiPlanFlow&)override;
    bool update();
    bool infantryEntry(AiPlayerInput&,AiPlanFlow&);
    bool mediumEntry(AiPlanContext&,AiPlanFlow&);
    bool fullVehicleEntry(AiPlanContext&,AiPlanFlow&,bool tracked,bool wheeled=false);
    bool fullBoatEntry(AiPlanContext& c,AiPlanFlow& f){return fullVehicleEntry(c,f,false);}
    bool mediumBoatEntry(AiPlanContext&,AiPlanFlow&,bool groundVehicle=false);
    bool valid()const{return valid_;}
    bool reached()const{return reached_;}
    unsigned status()const{return status_;}
    uint64_t controls()const override{return arguments_.controls;}
    std::array<float,2> secondPoint()const{return second_;}
    const AiMoveToSoldierPose& poseState()const{return pose_;}
};
bool originalAiInfantryMoveToEntry(AiPlanStatement&,AiPlanContext&,AiPlanFlow&);
}
